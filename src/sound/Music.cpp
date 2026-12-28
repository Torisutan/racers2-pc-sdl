// Music.cpp -- see Music.h. Port only. The decoder follows cStreamingMusic::DecodeBlock (0x004f1d70).
//
// The memory is part of the objects: threads must not use the game's own memory system.
#include "Music.h"
#include "FileData.h"
#include "PlatformFile.h"
#include "PlatformThread.h"
#include "SoundMixer.h"
#include <stdio.h>

// ---- the file ----

cMusicFile::cMusicFile() : m_file(0), m_frequency(0), m_channels(0), m_blockSize(0), m_frames(0), m_start(0), m_size(0), m_done(0)
{
}

cMusicFile::~cMusicFile()
{
    Close();
}

void cMusicFile::Close()
{
    if (m_file)
        PlatformCloseFile(m_file);
    m_file = 0;
}

bool cMusicFile::Open(const char *path)
{
    Close();
    m_file = PlatformOpenFile(path, FILE_MODE_READ);
    if (m_file == 0)
        return false;
    if (!ReadHeader()) {
        Close();
        return false;
    }
    return true;
}

// Two frames are in the header of a block, 7 bytes for each channel; then every half byte is one sample.
int cMusicFile::BlockFrames(int bytes) const
{
    const int rest = bytes - 7 * m_channels;
    return rest < 0 ? 0 : 2 + rest * 2 / m_channels;
}

bool cMusicFile::ReadHeader()
{
    const int fileSize = PlatformFileSize(m_file);
    unsigned char bytes[16];
    if (PlatformReadFile(m_file, bytes, 12) != 12 || memcmp(bytes, "RIFF", 4) != 0 || memcmp(bytes + 8, "WAVE", 4) != 0)
        return false;

    m_channels = 0;
    for (int place = 12; place <= fileSize - 8;) {
        if (PlatformSeekFile(m_file, place, SEEK_FROM_START) != place || PlatformReadFile(m_file, bytes, 8) != 8)
            return false;
        cFileReader number(bytes + 4, 4);
        const uint32_t size = number.Unsigned();
        place += 8;
        const int left = fileSize - place;
        if (memcmp(bytes, "fmt ", 4) == 0) {
            if (size < 16 || PlatformReadFile(m_file, bytes, 16) != 16)
                return false;
            cFileReader format(bytes, 16);
            const int packing = format.Word();
            m_channels = format.Word();
            m_frequency = format.Int();
            format.Skip(4);                         // bytes in a second
            m_blockSize = format.Word();
            const int bits = format.Word();
            if (packing != 2 || bits != 4 || m_channels < 1 || m_channels > 2 || m_frequency < cSoundVoice::MIN_FREQUENCY
                || m_frequency > cSoundVoice::MAX_FREQUENCY || m_blockSize < 7 * m_channels || m_blockSize > MAX_BLOCK)
                return false;
        } else if (memcmp(bytes, "data", 4) == 0) {
            if (m_channels == 0)
                return false;
            m_start = place;
            m_size = size < (uint32_t)left ? (int)size : left;
            m_done = 0;
            m_frames = m_size / m_blockSize * BlockFrames(m_blockSize) + BlockFrames(m_size % m_blockSize);
            return m_frames > 0 && PlatformSeekFile(m_file, m_start, SEEK_FROM_START) == m_start;
        }
        if (size >= (uint32_t)left)
            return false;
        place += (int)(size + size % 2);            // chunks begin at even places
    }
    return false;
}

struct cAdpcmChannel {
    int first, second;          // the factors for the last sample and the one before
    int step;
    int last, before;

    int Next(int half)
    {
        static const int growth[16] = { 230, 230, 230, 230, 307, 409, 512, 614, 768, 614, 512, 409, 307, 230, 230, 230 };
        const int value = ((last * first + before * second) >> 8) + step * (half < 8 ? half : half - 16);
        step = step * growth[half] >> 8;
        if (step < 16)
            step = 16;
        else if (step > 0x200000)       // only in damaged files; keeps the numbers above within 32 bits
            step = 0x200000;
        before = last;
        last = value > 32767 ? 32767 : value < -32768 ? -32768 : value;
        return last;
    }
};

int cMusicFile::ReadBlock(short *out)
{
    static const short factors[7][2] = { { 256, 0 }, { 512, -256 }, { 0, 0 }, { 192, 64 }, { 240, 0 }, { 460, -208 }, { 392, -232 } };
    unsigned char bytes[MAX_BLOCK];

    if (m_file == 0)
        return 0;
    if (BlockFrames(m_size - m_done) == 0) {        // the end, or a rest that is no block
        if (PlatformSeekFile(m_file, m_start, SEEK_FROM_START) != m_start)
            return 0;
        m_done = 0;
    }
    const int size = m_size - m_done < m_blockSize ? m_size - m_done : m_blockSize;
    if (PlatformReadFile(m_file, bytes, size) != size)
        return 0;
    m_done += size;

    cFileReader   block(bytes, (size_t)size);
    cAdpcmChannel channels[2];
    int           c;
    for (c = 0; c < m_channels; c++) {
        const int kind = block.Byte();
        channels[c].first = factors[kind < 7 ? kind : 0][0];
        channels[c].second = factors[kind < 7 ? kind : 0][1];
    }
    for (c = 0; c < m_channels; c++)
        channels[c].step = block.Short();
    for (c = 0; c < m_channels; c++)
        channels[c].last = block.Short();
    for (c = 0; c < m_channels; c++)
        channels[c].before = block.Short();

    const int frames = BlockFrames(size);
    const int right = m_channels - 1;
    out[0] = (short)channels[0].before;
    out[1] = (short)channels[right].before;
    out[2] = (short)channels[0].last;
    out[3] = (short)channels[right].last;
    int pair = 0;
    for (int i = 0; i < (frames - 2) * m_channels; i++) {
        if (i % 2 == 0)
            pair = block.Byte();
        const short value = (short)channels[i % m_channels].Next(i % 2 == 0 ? pair >> 4 : pair & 15);
        short *frame = out + (2 + i / m_channels) * 2;
        if (m_channels == 1)
            frame[0] = frame[1] = value;
        else
            frame[i % 2] = value;
    }
    return frames;
}

// ---- the player ----

struct cMusicGuard {
    cPlatformLock *lock;
    explicit cMusicGuard(cPlatformLock *which) : lock(which) { PlatformLock(lock); }
    ~cMusicGuard() { PlatformUnlock(lock); }
    cMusicGuard(const cMusicGuard &) = delete;
    cMusicGuard &operator=(const cMusicGuard &) = delete;
};

cMusicPlayer::cMusicPlayer()
    : m_fileLock(PlatformCreateLock()), m_lock(PlatformCreateLock()), m_signal(PlatformCreateSignal()), m_thread(0), m_next(), m_block(), m_ring(),
      m_first(0), m_count(0), m_part(0), m_step(0), m_gain(65536), m_newGain(65536), m_ramp(0), m_playing(false), m_paused(false),
      m_signalled(false), m_quit(false), m_missed(0)
{
}

cMusicPlayer::~cMusicPlayer()
{
    Shutdown();
    PlatformDestroySignal(m_signal);
    PlatformDestroyLock(m_lock);
    PlatformDestroyLock(m_fileLock);
}

void cMusicPlayer::Shutdown()
{
    Stop();
    if (m_thread) {
        m_quit = true;
        PlatformSignal(m_signal);
        PlatformJoinThread(m_thread);
        m_thread = 0;
        m_quit = false;
    }
}

void cMusicPlayer::RunThread(void *data)
{
    cMusicPlayer *music = (cMusicPlayer *)data;
    for (;;) {
        PlatformWait(music->m_signal);
        if (music->m_quit)
            return;
        music->m_signalled = false;
        music->Fill();
    }
}

void cMusicPlayer::Fill()
{
    while (FillBlock()) {
    }
}

// False if there is no room or nothing to unpack.
bool cMusicPlayer::FillBlock()
{
    const cMusicGuard file(m_fileLock);
    {
        const cMusicGuard guard(m_lock);
        if (ROOM - m_count < (unsigned int)cMusicFile::MAX_FRAMES)
            return false;
    }
    if (m_next[0] != 0 && m_file.IsOpen() && m_file.IsAtEnd()) {
        const int  frequency = m_file.Frequency();
        cMusicFile next;
        if (next.Open(m_next) && next.Frequency() == frequency)
            m_file.Open(m_next);
        m_next[0] = 0;
    }
    const int frames = m_file.ReadBlock(m_block);
    if (frames == 0) {
        m_file.Close();
        return false;
    }
    const cMusicGuard guard(m_lock);            // the mixer can only have made more room in the meantime
    for (int i = 0; i < frames; i++) {
        const unsigned int to = (m_first + m_count++) % ROOM;
        m_ring[to * 2] = m_block[i * 2];
        m_ring[to * 2 + 1] = m_block[i * 2 + 1];
    }
    return true;
}

void cMusicPlayer::Clear()
{
    m_first = m_count = 0;
    m_part = 0;
    m_playing = m_paused = false;
}

bool cMusicPlayer::Play(const char *path)
{
    {
        const cMusicGuard file(m_fileLock);
        m_next[0] = 0;
        const bool opened = m_file.Open(path);
        const cMusicGuard guard(m_lock);
        Clear();
        if (!opened)
            return false;
        m_step = ((uint64_t)m_file.Frequency() << 32) / cSoundMixer::FREQUENCY;
        m_gain = m_newGain;
        m_ramp = 0;
        m_playing = true;
    }
    if (m_thread == 0)
        m_thread = PlatformStartThread(RunThread, this, "Music", PRIORITY_HIGH);
    if (!m_signalled.exchange(true))
        PlatformSignal(m_signal);
    return true;
}

void cMusicPlayer::SetNext(const char *path)
{
    const cMusicGuard file(m_fileLock);
    snprintf(m_next, sizeof(m_next), "%s", path);
}

void cMusicPlayer::Stop()
{
    const cMusicGuard file(m_fileLock);
    m_next[0] = 0;
    m_file.Close();
    const cMusicGuard guard(m_lock);
    Clear();
}

void cMusicPlayer::Pause(bool pause)
{
    const cMusicGuard guard(m_lock);
    m_paused = pause;
}

void cMusicPlayer::SetVolume(int volume)
{
    const cMusicGuard guard(m_lock);
    m_newGain = SoundVolumeToGain(volume);
    m_ramp = cSoundVoice::RAMP_FRAMES;
}

void cMusicPlayer::MixInto(int32_t *out, int frames)
{
    const cMusicGuard guard(m_lock);
    if (!m_playing || m_paused)
        return;
    for (int i = 0; i < frames; i++) {
        if (m_count < 2) {                      // the thread is late: silence, nothing gets lost
            m_missed += frames - i;
            break;
        }
        if (m_ramp > 0) {
            m_gain += (m_newGain - m_gain) / m_ramp;
            m_ramp--;
        }
        const short *from = &m_ring[m_first * 2], *to = &m_ring[(m_first + 1) % ROOM * 2];
        const int part = (int)(m_part >> 17);   // 15 bits
        for (int side = 0; side < 2; side++)
            out[i * 2 + side] += (from[side] + (to[side] - from[side]) * part / 32768) * m_gain / 65536;
        const uint64_t place = m_part + m_step;
        m_part = (uint32_t)place;
        unsigned int steps = (unsigned int)(place >> 32);
        if (steps > m_count)
            steps = m_count;
        m_first = (m_first + steps) % ROOM;
        m_count -= steps;
    }
    if (ROOM - m_count >= (unsigned int)cMusicFile::MAX_FRAMES && !m_signalled.exchange(true))
        PlatformSignal(m_signal);
}
