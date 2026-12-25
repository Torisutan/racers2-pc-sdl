// CommentaryStream.cpp [inferred file name] -- the race commentary player and its asynchronous file reads. Its own
// .obj: 0x004f20f0 (the start-up 2*PI) to 0x004f2fab, up to the 2*PI 0x004f2fc0 of the next one. PC-only.
// No PS2 twin: every name here is [inferred], except those of libogg and libvorbis. OpenDecoder and CloseDecoder follow
// the start and the end of libvorbis' own decoder_example.c, Decode its middle. A failed check stops in the debugger (DebugBreak.h).
#include "MathsConstants.h"      // TWOPI: this compiland's copy is 0x006e4e10
#include <windows.h>
#include <mmsystem.h>
#include <dsound.h>
#include <stdlib.h>
#include <string.h>
#include <vorbis/os.h>           // vorbis_ftoi (libvorbis 1.0rc1, lib/os.h)
#include "CommentaryStream.h"
#include "SoundEngine.h"         // CopyBlock
#include "DebugBreak.h"

const int COMMENTARY_BUFFER_SIZE = 22050;     // bytes of the looping DirectSound buffer
const int COMMENTARY_READ_SIZE = 4096;        // bytes read from the file at a time

sAsyncRead gAsyncReads[MAX_ASYNC_READS];
static DWORD gWritePosition = 4096;           // 0x0054b728 where Update writes next in the buffer

// OG 0x004f2110
cCommentaryStream::cCommentaryStream(const char *path, IDirectSound8 *device, int frequency, int channels)
{
    m_decoding = 0;
    m_startOffset = 0;
    m_clipSize = 0;
    m_decoderOpen = 0;
    m_buffer = 0;
    m_finished = 0;
    m_playing = 0;
    m_convSize = 4096;
    m_file = CreateFile(path, GENERIC_READ, 0, 0, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_SEQUENTIAL_SCAN, 0);
    if (m_file == INVALID_HANDLE_VALUE) {
        DebugBreakpoint();
        return;
    }
    m_filePosition = 0;

    WAVEFORMATEX format;
    memset(&format, 0, sizeof(format));
    format.wFormatTag = WAVE_FORMAT_PCM;
    format.cbSize = 0;
    format.nChannels = channels;
    format.nSamplesPerSec = frequency;
    format.wBitsPerSample = 16;
    format.nBlockAlign = channels * 2;
    format.nAvgBytesPerSec = format.nBlockAlign * format.nSamplesPerSec;

    DSBUFFERDESC desc;
    memset(&desc, 0, sizeof(desc));
    desc.dwSize = sizeof(desc);
    desc.dwFlags = DSBCAPS_GETCURRENTPOSITION2 | DSBCAPS_CTRLVOLUME;
    desc.dwBufferBytes = COMMENTARY_BUFFER_SIZE;
    desc.lpwfxFormat = &format;
    if (device->CreateSoundBuffer(&desc, &m_buffer, 0) != DS_OK)
        DebugBreakpoint();

    void *data = 0;
    DWORD size = 0;
    if (m_buffer->Lock(0, 0, &data, &size, 0, 0, DSBLOCK_ENTIREBUFFER) == DS_OK) {
        memset(data, 0, size);
        m_buffer->Unlock(data, size, 0, 0);
    }
}

// OG 0x004f2250
cCommentaryStream::~cCommentaryStream()
{
    Stop();
    m_buffer->Release();
    CloseHandle(m_file);
}

// Decodes the next piece into the buffer as soon as the play cursor has left it; silence after the end. (OG 0x004f2270)
// The names of the Lock results are those of the DirectSound documentation's example [inferred]; retail's stack slots,
// which VC6 orders by name, agree with them.
void cCommentaryStream::Update()
{
    if (!m_decoderOpen)
        return;

    DWORD writeCursor = 0;
    DWORD playCursor = 0;
    m_buffer->GetCurrentPosition(&playCursor, &writeCursor);
    DWORD end = gWritePosition + sizeof(m_samples);
    if (gWritePosition < playCursor && end > playCursor)
        return;
    if (gWritePosition > playCursor && end > COMMENTARY_BUFFER_SIZE && end - COMMENTARY_BUFFER_SIZE > playCursor)
        return;

    int bytes = Decode(m_samples, sizeof(m_samples));
    if (bytes > 0 && m_decoding) {
        DWORD dwBytes1;
        DWORD dwBytes2;
        void *lpvPtr1;
        void *lpvPtr2;
        if (m_buffer->Lock(gWritePosition, bytes, &lpvPtr1, &dwBytes1, &lpvPtr2, &dwBytes2, 0) == DS_OK) {
            CopyBlock(lpvPtr1, m_samples, dwBytes1);
            gWritePosition += dwBytes1;
            if (dwBytes2 != 0) {
                CopyBlock(lpvPtr2, m_samples + dwBytes1, dwBytes2);
                gWritePosition = dwBytes2;
            }
            m_buffer->Unlock(lpvPtr1, dwBytes1, lpvPtr2, dwBytes2);
        } else {
            DebugBreakpoint();
        }
        if (gWritePosition >= COMMENTARY_BUFFER_SIZE)
            gWritePosition = 0;
    } else {
        memset(m_samples, 0, sizeof(m_samples));
        m_finished = 1;
        DWORD dwBytes1;
        DWORD dwBytes2;
        void *lpvPtr1;
        void *lpvPtr2;
        if (m_buffer->Lock(gWritePosition, sizeof(m_samples), &lpvPtr1, &dwBytes1, &lpvPtr2, &dwBytes2, 0) == DS_OK) {
            CopyBlock(lpvPtr1, m_samples, dwBytes1);
            gWritePosition += dwBytes1;
            if (dwBytes2 != 0) {
                CopyBlock(lpvPtr2, m_samples + dwBytes1, dwBytes2);
                gWritePosition = dwBytes2;
            }
            m_buffer->Unlock(lpvPtr1, dwBytes1, lpvPtr2, dwBytes2);
        }
        if (gWritePosition >= COMMENTARY_BUFFER_SIZE)
            gWritePosition = 0;
        m_decoding = 0;
    }
}

// Starts the clip at `offset` of the file; a size of -1 means the whole file. (OG 0x004f2450)
void cCommentaryStream::Play(int offset, int size)
{
    if (size == -1) {
        size = GetFileSize(m_file, 0);
        if (size == -1)
            DebugBreakpoint();
    }
    m_decoding = 1;
    m_finished = 0;
    m_startOffset = offset;
    m_clipSize = size;
    SetFilePointer(m_file, offset, 0, FILE_BEGIN);
    m_filePosition = offset;
    if (m_decoderOpen)
        CloseDecoder();
    if (!m_decoderOpen)
        OpenDecoder();
    Update();
    if (m_buffer->Play(0, 0, DSBPLAY_LOOPING) != DS_OK)
        DebugBreakpoint();
    m_playing = 1;
}

// Stops the buffer and fills it with silence. (OG 0x004f24e0)
void cCommentaryStream::Stop()
{
    m_playing = 0;
    m_buffer->Stop();
    void *data = 0;
    DWORD size = 0;
    if (m_buffer->Lock(0, 0, &data, &size, 0, 0, DSBLOCK_ENTIREBUFFER) == DS_OK) {
        memset(data, 0, size);
        m_buffer->Unlock(data, size, 0, 0);
    }
}

// OG 0x004f2560
void cCommentaryStream::SetVolume(float volume)
{
    m_buffer->SetVolume((long)((volume * 4.0f - 4.0f) * 1000.0f));
}

// OG 0x004f2590
int cCommentaryStream::IsDecoding()
{
    return m_decoding;
}

// OG 0x004f25a0
int StartAsyncRead(HANDLE file, int offset, void *dest, DWORD size)
{
    for (int i = 0; i < MAX_ASYNC_READS; i++) {
        if (gAsyncReads[i].m_active == 0) {
            sAsyncRead *read = &gAsyncReads[i];
            read->m_file = file;
            read->m_size = size;
            read->m_dest = dest;
            read->m_overlapped = 0;
            if (dest == 0)
                read->m_dest = read->m_buffer;
            read->m_active = 1;
            if (!ReadFile(file, read->m_buffer, size, &read->m_bytesRead, 0))
                return -1;
            return i;
        }
    }
    return -1;
}

// OG 0x004f2610
int WaitForAsyncRead(int index, DWORD *bytesRead)
{
    *bytesRead = 0;
    if (index < 0)
        return 0;
    sAsyncRead *read = &gAsyncReads[index];
    if (read->m_overlapped == 1) {
        if (!GetOverlappedResult(read->m_file, &read->m_overlap, &read->m_bytesRead, TRUE)) {
            read->m_active = 0;
            return 0;
        }
    }
    if (read->m_dest != read->m_buffer)
        CopyBlock(read->m_dest, read->m_buffer, read->m_bytesRead);
    *bytesRead = read->m_bytesRead;
    read->m_active = 0;
    return 1;
}

// OG 0x004f2690
int GetNumAsyncReads()
{
    int count = 0;
    for (int i = 0; i < MAX_ASYNC_READS; i++) {
        if (gAsyncReads[i].m_active == 1)
            count++;
    }
    return count;
}

// Looks for a read that is over, from *index on; it ends there even if it failed. (OG 0x004f26b0)
int FindFinishedAsyncRead(int *index)
{
    for (int i = *index; i < MAX_ASYNC_READS; i++) {
        sAsyncRead *read = &gAsyncReads[i];
        if (read->m_active == 1) {
            if (read->m_overlapped == 1) {
                if (!GetOverlappedResult(read->m_file, &read->m_overlap, &read->m_bytesRead, FALSE)) {
                    if (GetLastError() == ERROR_IO_PENDING)
                        continue;
                    read->m_bytesRead = 0;
                }
            }
            read->m_active = 0;
            *index = i;
            return 1;
        }
    }
    return 0;
}

// OG 0x004f2730
sAsyncRead *GetAsyncRead(int index)
{
    return &gAsyncReads[index];
}

// Reads the three Vorbis headers and sets the decoder up. (OG 0x004f2740)
void cCommentaryStream::OpenDecoder()
{
    DWORD bytes;
    ogg_sync_init(&m_syncState);
    m_readBuffer = ogg_sync_buffer(&m_syncState, COMMENTARY_READ_SIZE);
    if (!WaitForAsyncRead(StartAsyncRead(m_file, m_filePosition, m_readBuffer, COMMENTARY_READ_SIZE), &bytes))
        return;
    m_filePosition += bytes;
    ogg_sync_wrote(&m_syncState, bytes);

    if (ogg_sync_pageout(&m_syncState, &m_page) != 1) {
        if (bytes < COMMENTARY_READ_SIZE)
            return;
        exit(1);
    }
    ogg_stream_init(&m_streamState, ogg_page_serialno(&m_page));
    vorbis_info_init(&m_info);
    vorbis_comment_init(&m_comment);
    if (ogg_stream_pagein(&m_streamState, &m_page) < 0)
        exit(1);
    if (ogg_stream_packetout(&m_streamState, &m_packet) != 1)
        exit(1);
    if (vorbis_synthesis_headerin(&m_info, &m_comment, &m_packet) < 0)
        exit(1);

    int i = 0;
    while (i < 2) {
        while (i < 2) {
            int result = ogg_sync_pageout(&m_syncState, &m_page);
            if (result == 0)
                break;
            if (result == 1) {
                ogg_stream_pagein(&m_streamState, &m_page);
                while (i < 2) {
                    result = ogg_stream_packetout(&m_streamState, &m_packet);
                    if (result == 0)
                        break;
                    if (result < 0)
                        exit(1);
                    vorbis_synthesis_headerin(&m_info, &m_comment, &m_packet);
                    i++;
                }
            }
        }
        m_readBuffer = ogg_sync_buffer(&m_syncState, COMMENTARY_READ_SIZE);
        if (!WaitForAsyncRead(StartAsyncRead(m_file, m_filePosition, m_readBuffer, COMMENTARY_READ_SIZE), &bytes)) {
            DebugBreakpoint();
            return;
        }
        m_filePosition += bytes;
        if (bytes == 0 && i < 2)
            exit(1);
        ogg_sync_wrote(&m_syncState, bytes);
    }

    m_convSize = 4096 / m_info.channels;
    vorbis_synthesis_init(&m_dspState, &m_info);
    vorbis_block_init(&m_dspState, &m_block);
    m_decoderOpen = 1;
}

// OG 0x004f2990
void cCommentaryStream::CloseDecoder()
{
    m_decoderOpen = 0;
    ogg_stream_clear(&m_streamState);
    vorbis_block_clear(&m_block);
    vorbis_dsp_clear(&m_dspState);
    vorbis_comment_clear(&m_comment);
    vorbis_info_clear(&m_info);
    ogg_sync_clear(&m_syncState);
}

// Decodes until the next packet does not fit into dest any more, first what libogg still holds, then from the file. The
// loops follow libvorbis' own decoder_example.c. (OG 0x004f29f0)
int cCommentaryStream::Decode(char *dest, int size)
{
    int eos = 0;
    int written = 0;
    bool full = false;
    float **pcm;               // that this one and i belong to the whole function is known only from the bytes
    int samples;               // (owner OK 24.12.2026)
    int i;

    while (ogg_stream_packetpeek(&m_streamState, 0) == 1) {
        int result = ogg_stream_packetout(&m_streamState, &m_packet);
        if (result == 0)
            break;
        if (result < 0) {
            // missing or corrupt data at this page position
        } else {
            if (vorbis_synthesis(&m_block, &m_packet) == 0)
                vorbis_synthesis_blockin(&m_dspState, &m_block);

            // The caller's buffer is full when this packet does not fit any more.
            samples = vorbis_synthesis_pcmout(&m_dspState, 0);
            int bout = (samples < m_convSize ? samples : m_convSize);
            if (written + bout * m_info.channels * 2 > size)
                full = true;

            while ((samples = vorbis_synthesis_pcmout(&m_dspState, &pcm)) > 0 && !full) {
                int bout = (samples < m_convSize ? samples : m_convSize);

                // convert floats to 16 bit signed ints and interleave
                for (i = 0; i < m_info.channels; i++) {
                    ogg_int16_t *ptr = m_convBuffer + i;
                    float *mono = pcm[i];
                    for (int j = 0; j < bout; j++) {
                        int val = vorbis_ftoi(mono[j] * 32767.f);
                        if (val > 32767)
                            val = 32767;
                        if (val < -32768)
                            val = -32768;
                        *ptr = val;
                        ptr += m_info.channels;
                    }
                }
                CopyBlock(dest + written, m_convBuffer, bout * m_info.channels * 2);
                written += bout * m_info.channels * 2;
                vorbis_synthesis_read(&m_dspState, bout);
            }
            if (full)
                return written;
        }
    }

    while (!eos) {
        while (!eos) {
            int result = ogg_sync_pageout(&m_syncState, &m_page);
            if (result == 0)
                break;
            if (result < 0) {
                // missing or corrupt data at this page position
            } else {
                ogg_stream_pagein(&m_streamState, &m_page);
                while (1) {
                    result = ogg_stream_packetout(&m_streamState, &m_packet);
                    if (result == 0)
                        break;
                    if (result < 0) {
                        // missing or corrupt data at this page position
                    } else {
                        float **pcm;
                        int samples;

                        if (vorbis_synthesis(&m_block, &m_packet) == 0)
                            vorbis_synthesis_blockin(&m_dspState, &m_block);

                        // The caller's buffer is full when this packet does not fit any more.
                        samples = vorbis_synthesis_pcmout(&m_dspState, 0);
                        int bout = (samples < m_convSize ? samples : m_convSize);
                        if (written + bout * m_info.channels * 2 > size)
                            full = true;

                        while ((samples = vorbis_synthesis_pcmout(&m_dspState, &pcm)) > 0 && !full) {
                            int bout = (samples < m_convSize ? samples : m_convSize);

                            // convert floats to 16 bit signed ints and interleave
                            for (i = 0; i < m_info.channels; i++) {
                                ogg_int16_t *ptr = m_convBuffer + i;
                                float *mono = pcm[i];
                                for (int j = 0; j < bout; j++) {
                                    int val = vorbis_ftoi(mono[j] * 32767.f);
                                    if (val > 32767)
                                        val = 32767;
                                    if (val < -32768)
                                        val = -32768;
                                    *ptr = val;
                                    ptr += m_info.channels;
                                }
                            }
                            CopyBlock(dest + written, m_convBuffer, bout * m_info.channels * 2);
                            written += bout * m_info.channels * 2;
                            vorbis_synthesis_read(&m_dspState, bout);
                        }
                        if (full)
                            return written;
                    }
                }
                if (ogg_page_eos(&m_page))
                    eos = 1;
            }
        }
        if (!eos) {
            if (GetNumAsyncReads() < 1)
                StartAsyncRead(m_file, m_filePosition, 0, COMMENTARY_READ_SIZE);
            m_filePosition += COMMENTARY_READ_SIZE;
            int index = 0;
            while (FindFinishedAsyncRead(&index) == 1) {
                sAsyncRead *read = GetAsyncRead(index);
                int bytes = read->m_bytesRead;
                if (bytes == 0) {
                    eos = 1;
                } else {
                    m_readBuffer = ogg_sync_buffer(&m_syncState, COMMENTARY_READ_SIZE);
                    CopyBlock(m_readBuffer, read->m_buffer, read->m_bytesRead);
                    ogg_sync_wrote(&m_syncState, bytes);
                }
            }
        }
    }
    if (written == 0)
        return -1;
    else
        return written;
}

// OG 0x004f2ea0
void cCommentaryStream::ReleasePlaybackBuffer()
{
    Stop();
    m_buffer->Release();
    m_buffer = 0;
}

// Makes the looping buffer, clears it and plays the file from its start. (OG 0x004f2ec0)
void cCommentaryStream::CreatePlaybackBuffer(IDirectSound8 *device, int frequency, int channels)
{
    WAVEFORMATEX format;
    memset(&format, 0, sizeof(format));
    format.wFormatTag = WAVE_FORMAT_PCM;
    format.cbSize = 0;
    format.nChannels = channels;
    format.nSamplesPerSec = frequency;
    format.wBitsPerSample = 16;
    format.nBlockAlign = channels * 2;
    format.nAvgBytesPerSec = format.nBlockAlign * format.nSamplesPerSec;

    DSBUFFERDESC desc;
    memset(&desc, 0, sizeof(desc));
    desc.dwSize = sizeof(desc);
    desc.dwFlags = DSBCAPS_GETCURRENTPOSITION2 | DSBCAPS_CTRLVOLUME;
    desc.dwBufferBytes = COMMENTARY_BUFFER_SIZE;
    desc.lpwfxFormat = &format;
    if (device->CreateSoundBuffer(&desc, &m_buffer, 0) != DS_OK)
        DebugBreakpoint();

    void *data = 0;
    DWORD size = 0;
    if (m_buffer->Lock(0, 0, &data, &size, 0, 0, DSBLOCK_ENTIREBUFFER) == DS_OK) {
        memset(data, 0, size);
        m_buffer->Unlock(data, size, 0, 0);
    }
    Play(0, -1);
}
