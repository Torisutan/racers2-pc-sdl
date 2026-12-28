#ifndef LR2_MUSIC_H
#define LR2_MUSIC_H

// The music of the game: WAVE files packed as Microsoft ADPCM, played by SoundMixer.h. Port only.
#include <atomic>
#include <stdint.h>

struct cPlatformFile;
struct cPlatformLock;
struct cPlatformSignal;
struct cPlatformThread;

// Unpacks such a file block by block, again from the start after the end. Gives the same samples as the original.
class cMusicFile {
public:
    enum { MAX_BLOCK = 4096, MAX_FRAMES = MAX_BLOCK * 2 };

    cMusicFile();
    ~cMusicFile();
    cMusicFile(const cMusicFile &) = delete;
    cMusicFile &operator=(const cMusicFile &) = delete;

    bool Open(const char *path);        // false: not there, damaged or of another kind
    void Close();
    bool IsOpen() const { return m_file != 0; }
    int  Frequency() const { return m_frequency; }
    bool IsAtEnd() const { return BlockFrames(m_size - m_done) == 0; }      // the next block is the first one again
    int  Frames() const { return m_frames; }        // until it starts again
    // The next block, left and right after each other. Returns the number of frames, at most MAX_FRAMES; 0 = cannot be read any more.
    int  ReadBlock(short *out);

private:
    bool ReadHeader();
    int  BlockFrames(int bytes) const;

    cPlatformFile *m_file;
    int            m_frequency, m_channels, m_blockSize, m_frames;
    int            m_start, m_size, m_done;         // of the samples in the file, in bytes
};

// Plays one piece of music endlessly. A thread of its own unpacks it in advance.
class cMusicPlayer {
public:
    cMusicPlayer();
    ~cMusicPlayer();
    cMusicPlayer(const cMusicPlayer &) = delete;
    cMusicPlayer &operator=(const cMusicPlayer &) = delete;

    bool Play(const char *path);        // from the start, in place of what is playing
    void SetNext(const char *path);     // instead of repeating this one; if it has another frequency, nothing changes
    void Stop();
    void Pause(bool pause);             // goes on where it was
    void SetVolume(int volume);         // hundredths of a decibel, as cSoundVoice::SetVolume
    void Shutdown();                    // ends the thread; Play starts it again
    void Fill();                        // unpacks in the caller's thread as much as there is room for

    void MixInto(int32_t *out, int frames);         // for the mixer: adds the next frames
    int  Missed() const { return m_missed; }        // frames that were not there in time

private:
    enum { ROOM = 16384 };              // frames, three quarters of a second; a power of 2
    static void RunThread(void *data);
    bool FillBlock();
    void Clear();

    cPlatformLock   *m_fileLock;        // for m_file and m_block; taken before m_lock
    cPlatformLock   *m_lock;            // for everything below up to m_paused, held only for a moment
    cPlatformSignal *m_signal;          // there is room again, or m_quit
    cPlatformThread *m_thread;
    cMusicFile       m_file;
    char             m_next[1024];      // also guarded by m_fileLock; "" = none
    short            m_block[cMusicFile::MAX_FRAMES * 2];

    short            m_ring[ROOM * 2];
    unsigned int     m_first, m_count;  // frames in m_ring
    uint32_t         m_part;            // how far the mixer is from the first frame to the next one, of 2^32
    uint64_t         m_step;
    int32_t          m_gain, m_newGain; // 65536 = unchanged
    int              m_ramp;
    bool             m_playing, m_paused;

    std::atomic<bool> m_signalled, m_quit;
    std::atomic<int>  m_missed;
};

#endif // LR2_MUSIC_H
