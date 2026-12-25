// StreamingMusic.cpp [inferred file name] -- the player that streams one MS-ADPCM .wav file (PC only). Its .obj is
// 0x004f1300..0x004f20e2, between its own start-up code and that of the commentary player at 0x004f20f0.
#include "SoundEngine.h"
#include "DustPuffs.h"          // Fatal
#include <mmreg.h>            // WAVE_FORMAT_ADPCM
#include <dsound.h>
#include <stdlib.h>
#include <string.h>
#include "CommentaryStream.h"
#include "FileData.h"
#include "PlatformFile.h"
#include "PlatformThread.h"
#include "PlatformTime.h"
#include "MathsConstants.h"     // TWOPI: this compiland's copy is 0x006e4808

// Refills the buffer each time DirectSound signals, until the music is deleted. (OG 0x004f1320, 0x004f1340)
void cStreamingMusic::WorkerThread(void *data)
{
    cStreamingMusic *music = (cStreamingMusic *)data;
    for (;;) {
        WaitForSingleObject(music->m_workerEvent, INFINITE);
        if (music->m_workerQuit)
            return;
        if (music->m_playing == 1)
            music->FillBuffer(2);
    }
}

// OG 0x004f13e0
cStreamingMusic::cStreamingMusic(const char *path, int loop, IDirectSound8 *device)
{
    m_file = 0;
    m_extraFile = 0;
    m_ring = 0;
    m_extraFormatSize = 0;
    m_extraFormat = 0;
    m_device = 0;
    m_buffer = 0;
    m_workerEvent = 0;
    m_workerThread = 0;
    m_workerState = 1;   // the worker stays out until OpenWaveFile has finished
    m_workerEvent = CreateEvent(0, FALSE, FALSE, 0);
    m_workerQuit = 0;
    m_workerThread = PlatformStartThread(WorkerThread, this, "Music", PRIORITY_HIGH);
    OpenWaveFile(path, loop, device);
}

// Closes the file, then asks the worker to quit and waits for it. (OG 0x004f1470)
cStreamingMusic::~cStreamingMusic()
{
    CloseWaveFile();
    if (m_workerThread) {
        m_workerQuit = 1;
        SetEvent(m_workerEvent);
        PlatformJoinThread(m_workerThread);
        m_workerThread = 0;
    }
    if (m_workerEvent) {
        CloseHandle(m_workerEvent);
        m_workerEvent = 0;
    }
}

// Reads the headers of an MS-ADPCM .wav file and sets up the block buffer and the DirectSound buffer. (OG 0x004f14e0)
int cStreamingMusic::OpenWaveFile(const char *path, int loop, IDirectSound8 *device)
{
    const int FORMAT_SIZE = 0x34;   // the ADPCM format: m_format up to m_bufferFormat
    int found = 0;                  // 1 = format, 2 = data
    DWORD chunkId;
    DWORD riffSize;
    DWORD chunkSize;

    m_file = PlatformOpenFile(path, FILE_MODE_READ);
    if (m_file == 0)
        return 0;
    m_filePosition = 0;
    Read(&chunkId, sizeof(chunkId));
    if (chunkId != mmioFOURCC('R', 'I', 'F', 'F'))
        return 0;
    Read(&riffSize, sizeof(riffSize));
    Read(&chunkId, sizeof(chunkId));
    if (chunkId != mmioFOURCC('W', 'A', 'V', 'E'))
        return 0;

    while (Read(&chunkId, sizeof(chunkId))) {
        switch (chunkId) {
        case mmioFOURCC('f', 'a', 'c', 't'):
            Read(&chunkSize, sizeof(chunkSize));
            if (chunkSize == sizeof(m_factSampleCount))
                Read(&m_factSampleCount, chunkSize);
            else
                Skip((int)chunkSize);
            break;
        case mmioFOURCC('d', 'a', 't', 'a'):
            Read(&m_dataSize, sizeof(m_dataSize));
            if (m_format.wFormatTag == WAVE_FORMAT_ADPCM && m_dataSize % 2 != 0)
                m_dataSize++;
            m_dataOffset = m_filePosition;
            found |= 2;
            if (found != 3)
                Skip(m_dataSize);
            break;
        case mmioFOURCC('f', 'm', 't', ' '):
            Read(&chunkSize, sizeof(chunkSize));
            if (chunkSize > sizeof(WAVEFORMAT)) {
                ClearBlock(&m_format, FORMAT_SIZE);
                if (chunkSize < FORMAT_SIZE) {
                    Read(&m_format, chunkSize);
                    m_extraFormatSize = 0;
                } else {
                    Read(&m_format, FORMAT_SIZE);
                    m_extraFormatSize = (int)(chunkSize - FORMAT_SIZE);
                }
                if (m_extraFormatSize > 0) {
                    m_extraFormat = GlobalAlloc(GMEM_FIXED, (SIZE_T)m_extraFormatSize);
                    if (m_extraFormat == 0) {
                        m_extraFormatSize = 0;
                        Skip(m_extraFormatSize);
                    } else {
                        Read(m_extraFormat, (unsigned int)m_extraFormatSize);
                    }
                }
                if (m_format.wBitsPerSample != 4 || m_format.nChannels < 1 || m_format.nChannels > 2)
                    return 0;
                if (m_numCoefficients > 7)
                    m_numCoefficients = 7;
            } else if (chunkSize == sizeof(WAVEFORMAT)) {
                Read(&m_format, sizeof(WAVEFORMAT));
                m_extraFormatSize = 0;
                m_format.wBitsPerSample = 0;
                m_format.cbSize = 0;
            } else {
                Skip((int)chunkSize);
            }
            found |= 1;
            break;
        }
        if (found == 3)
            break;
    }

    m_samplesPerBlockTwice = m_samplesPerBlock * 2;
    m_blockHeaderSize = m_format.nBlockAlign - m_samplesPerBlock;
    int size = (int)((size_t)(m_format.nBlockAlign + m_samplesPerBlockTwice * 2) + sizeof(sStreamingMusicRing));
    m_ring = (sStreamingMusicRing *)GlobalAlloc(GMEM_FIXED, (SIZE_T)size);
    if (m_ring == 0)
        return 0;
    ClearBlock(m_ring, size);
    Rewind();
    m_ring->m_block = m_ring->m_data;
    m_ring->m_samples = (short *)&m_ring->m_data[m_format.nBlockAlign];
    m_numBlocks = m_dataSize / m_format.nBlockAlign;
    if (m_dataSize % m_format.nBlockAlign != 0)
        m_numBlocks++;
    m_numSamples = (m_dataSize - m_numBlocks * m_blockHeaderSize) * 2;
    m_wasPlaying = 0;
    m_playing = 0;
    CreatePlaybackBuffer(device, 22050, 1);
    m_loop = loop;
    m_workerState = 0;
    m_pendingChunks = 0;
    return 1;
}

// OG 0x004f1800
int cStreamingMusic::CloseWaveFile()
{
    ReleasePlaybackBuffer();
    if (m_ring) {
        GlobalFree(m_ring);
        m_ring = 0;
    }
    if (m_extraFormat) {
        GlobalFree(m_extraFormat);
        m_extraFormat = 0;
    }
    if (m_extraFile) {
        PlatformCloseFile(m_extraFile);
        m_extraFile = 0;
    }
    if (m_file) {
        PlatformCloseFile(m_file);
        m_file = 0;
    }
    return 1;
}

// OG 0x004f1860
int cStreamingMusic::Play(int /*from*/, int /*volume*/)
{
    if (m_buffer && m_playing == 0) {
        FillBuffer(1);
        m_wasPlaying = 1;
        m_playing = 1;
        m_buffer->SetCurrentPosition(0);
        m_buffer->Play(0, 0, DSBPLAY_LOOPING);
    }
    return 1;
}

// OG 0x004f18c0
int cStreamingMusic::StopBuffer()
{
    if (m_playing == 1) {
        if (m_buffer)
            m_buffer->Stop();
        m_wasPlaying = 0;
        m_playing = 0;
    }
    return 1;
}

// OG 0x004f1900
int cStreamingMusic::Pause(int pause)
{
    if (pause == 1) {
        m_wasPlaying = m_playing;
        if (m_playing == 1) {
            if (m_buffer)
                m_buffer->Stop();
            m_playing = 0;
        }
    } else if (m_wasPlaying == 1) {
        Play(0, -1);
    }
    return 1;
}

// Back to the first sample. (OG 0x004f1970)
int cStreamingMusic::Rewind()
{
    if (m_ring) {
        m_ring->m_unk00 = 0;
        m_ring->m_readPosition = 0;
        m_ring->m_samplesRead = 0;
        if (m_filePosition != m_dataOffset)
            PlatformSeekFile(m_file, (int)m_dataOffset, SEEK_FROM_START);
        return 1;
    }
    return 0;
}

// OG 0x004f19b0
int cStreamingMusic::Stop()
{
    StopBuffer();
    Rewind();
    return 1;
}

// Fills the part of the buffer that has been played: all of it (`mode` 1), up to the play cursor (0) or the chunks
// DirectSound has signalled (2). A stopped player only takes mode 1. (OG 0x004f19d0)
int cStreamingMusic::FillBuffer(int mode)
{
    DWORD playCursor;
    void *block1;
    DWORD size1;
    void *block2;
    DWORD size2;
    if (m_workerState.exchange(1) == 0) {
        if (m_buffer && (m_playing == 1 || mode == 1)) {
            int size = 0;
            if (mode == 1) {
                size = (int)m_bufferSize;
                m_playCursor = 0;
                m_pendingChunks = 0;
            } else if (mode == 0) {
                if (m_buffer->GetCurrentPosition(&playCursor, 0) == DS_OK) {
                    if (playCursor > m_playCursor)
                        size = (int)(playCursor - m_playCursor);
                    else
                        size = (int)(m_bufferSize - m_playCursor + playCursor);
                }
            } else if (mode == 2) {
                int chunks = (m_pendingChunks + 1) % 8;
                size = (int)(m_chunkSize * (unsigned int)chunks);
                for (int i = 0; i < chunks - 1; i++)
                    m_pendingChunks--;
            }
            if (size > 0) {
                if (m_buffer->Lock(m_playCursor, (unsigned int)size, &block1, &size1, &block2, &size2, 0) == DS_OK) {
                    if (block1)
                        ReadSamples((short *)block1, (int)(size1 / 2));
                    if (block2)
                        ReadSamples((short *)block2, (int)(size2 / 2));
                    m_buffer->Unlock(block1, size1, block2, size2);
                    if (mode == 0) {
                        m_playCursor = playCursor;
                    } else if (mode == 2) {
                        m_playCursor += (unsigned int)size;
                        if (m_playCursor >= m_bufferSize)
                            m_playCursor -= m_bufferSize;
                    }
                }
            }
        }
        m_workerState = 0;
        return 1;
    }
    if (mode == 2)
        m_pendingChunks++;
    return 0;
}

// OG 0x004f1bc0
void cStreamingMusic::ReleasePlaybackBuffer()
{
    Stop();
    // Without a buffer there is nothing to wait for: a file that did not open leaves the state at 1 for ever.
    while (m_buffer && m_workerState == 1)
        PlatformSleep(0);
    if (m_buffer) {
        m_buffer->Release();
        m_buffer = 0;
    }
}

// A looping buffer of half a second, with an event at the end of every eighth. (OG 0x004f1c00)
void cStreamingMusic::CreatePlaybackBuffer(IDirectSound8 *device, int /*frequency*/, int /*channels*/)
{
    IDirectSoundNotify *notify = 0;
    DSBUFFERDESC desc;
    DSBPOSITIONNOTIFY positions[8];

    m_device = device;
    ClearBlock(&m_bufferFormat, sizeof(m_bufferFormat));
    m_bufferFormat.wFormatTag = WAVE_FORMAT_PCM;
    m_bufferFormat.nChannels = m_format.nChannels;
    m_bufferFormat.nSamplesPerSec = m_format.nSamplesPerSec;
    m_bufferFormat.nBlockAlign = (unsigned short)(m_format.nChannels * 2);
    m_bufferFormat.nAvgBytesPerSec = m_bufferFormat.nBlockAlign * m_format.nSamplesPerSec;
    m_bufferFormat.wBitsPerSample = 16;
    m_bufferFormat.cbSize = 0;
    m_chunkSize = m_format.nChannels * (m_format.nSamplesPerSec >> 4) * 2;
    m_bufferSize = m_chunkSize * 8;

    ClearBlock(&desc, sizeof(desc));
    desc.dwSize = sizeof(desc);
    desc.dwFlags = DSBCAPS_GETCURRENTPOSITION2 | DSBCAPS_CTRLPOSITIONNOTIFY | DSBCAPS_CTRLVOLUME;
    desc.dwBufferBytes = m_bufferSize;
    desc.lpwfxFormat = &m_bufferFormat;
    m_device->CreateSoundBuffer(&desc, &m_buffer, 0);
    m_buffer->QueryInterface(IID_IDirectSoundNotify, (void **)&notify);
    for (int i = 0; i < 8; i++) {
        positions[i].dwOffset = m_chunkSize * ((unsigned int)(i + 1)) - 1;
        positions[i].hEventNotify = m_workerEvent;
    }
    notify->SetNotificationPositions(8, positions);
    notify->Release();
}

// OG 0x004f1d40
void cStreamingMusic::SetVolume(float volume)
{
    if (m_buffer)
        m_buffer->SetVolume((long)((volume * 4.0f - 4.0f) * 1000.0f));
}

// Microsoft ADPCM: how the step grows with each nibble, and the seven pairs of predictor coefficients. [inferred names]
static const int adaptation[16] = {                       // 0x0054b6b0
    230, 230, 230, 230, 307, 409, 512, 614, 768, 614, 512, 409, 307, 230, 230, 230
};
static const int coefficients1[7] = { 256, 512, 0, 192, 240, 460, 392 };       // 0x0054b6f0
static const int coefficients2[7] = { 0, -256, 0, 64, 0, -208, -232 };         // 0x0054b70c

// Reads the next block of the file and decodes it into the ring's samples. (OG 0x004f1d70)
int cStreamingMusic::DecodeBlock()
{
    int predictor[2];
    int delta[2];
    int header;
    int mask = m_format.nChannels - 1;
    int count = m_samplesPerBlockTwice < m_numSamples - m_ring->m_samplesRead ? m_samplesPerBlockTwice : m_numSamples - m_ring->m_samplesRead;
    int previous = -m_format.nChannels;          // the last two samples of the same channel, seen from the next one
    int beforePrevious = previous * 2;
    int bytes = count / m_format.nChannels + m_blockHeaderSize;

    Read(m_ring->m_block, (unsigned int)bytes);
    // The block's header: the numbers have the low byte first and lie at odd places.
    cFileReader start(m_ring->m_block, m_format.nChannels == 1 ? 7 : 14);
    if (m_format.nChannels == 1) {
        predictor[0] = start.Byte();
        delta[0] = start.Short();
        delta[1] = 0;
        m_ring->m_samples[1] = start.Short();
        m_ring->m_samples[0] = start.Short();
        header = 7;
    } else {
        predictor[0] = start.Byte();
        predictor[1] = start.Byte();
        delta[0] = start.Short();
        delta[1] = start.Short();
        m_ring->m_samples[2] = start.Short();
        m_ring->m_samples[3] = start.Short();
        m_ring->m_samples[0] = start.Short();
        m_ring->m_samples[1] = start.Short();
        header = 14;
    }
    if (delta[0] & 0x8000)
        delta[0] -= 0x10000;
    if (delta[1] & 0x8000)
        delta[1] -= 0x10000;

    bytes -= header;
    unsigned char *block = m_ring->m_block + header;
    short *sample = m_ring->m_samples + m_format.nChannels * 2;

    // Splits every byte into its two nibbles, one per sample. Inline assembly (this loop only): retail reloads the three
    // locals it has just stored, and VC6 has neither the `movzx` from memory nor the `sub edi, 4` for a C++ loop.
    __asm {
        mov   ebx, block
        mov   edi, sample
        mov   ecx, bytes
        sub   edi, 4
    next:
        movzx eax, byte ptr [ebx]
        inc   ebx
        add   edi, 4
        mov   edx, eax
        shr   eax, 4
        and   edx, 0Fh
        shl   edx, 16
        or    eax, edx
        dec   ecx
        mov   [edi], eax
        jnz   next
    }

    for (int i = m_format.nChannels * 2; i < count; i++) {
        int channel = i & mask;
        int nibble = *sample;
        int step = delta[channel];
        delta[channel] = adaptation[nibble] * step >> 8;
        if (delta[channel] < 16)
            delta[channel] = 16;
        if (nibble & 8)
            nibble -= 16;
        int value = ((sample[previous] * coefficients1[predictor[channel]]
                    + sample[beforePrevious] * coefficients2[predictor[channel]]) >> 8) + step * nibble;
        if (value > 32767)
            value = 32767;
        else if (value < -32768)
            value = -32768;
        *sample++ = (short)value;
    }

    m_ring->m_unk00++;
    m_ring->m_samplesRead += count;
    m_ring->m_numSamples = count;
    return count;
}

// Copies up to `count` samples to `dest`, decoding blocks as needed; past the end of the file the rest is silence
// unless the music loops. (OG 0x004f1fa0)
int cStreamingMusic::ReadSamples(short *dest, int count)
{
    int done = 0;
    while (done < count) {
        if (m_ring->m_samplesRead >= m_numSamples) {
            if (m_loop == 0) {
                ClearBlock(dest + done, (count - done) * 2);
                break;
            }
            Rewind();
        }
        if (m_ring->m_readPosition == 0)
            DecodeBlock();
        int size = count - done;
        int left = m_ring->m_numSamples - m_ring->m_readPosition;
        if (size >= left)
            size = left;
        CopyBlock(dest + done, m_ring->m_samples + m_ring->m_readPosition, size * 2);
        done += size;
        m_ring->m_readPosition += size;
        if (m_ring->m_readPosition >= m_ring->m_numSamples)
            m_ring->m_readPosition -= m_ring->m_numSamples;
    }
    return done;
}

// OG 0x004f2070
int cStreamingMusic::Read(void *dest, unsigned int size)
{
    if (PlatformReadFile(m_file, dest, (int)size) != (int)size)
        return 0;
    m_filePosition += size;
    return 1;
}

// OG 0x004f20c0
void cStreamingMusic::Skip(int size)
{
    PlatformSeekFile(m_file, size, SEEK_FROM_HERE);
    m_filePosition += (unsigned int)size;
}

// Switches to another file with the same loop flag and device. (OG 0x004f1d10)
void cStreamingMusic::ChangeFile(const char *path)
{
    CloseWaveFile();
    OpenWaveFile(path, m_loop, m_device);
}
