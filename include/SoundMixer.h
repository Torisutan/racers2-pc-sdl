#ifndef LR2_SOUNDMIXER_H
#define LR2_SOUNDMIXER_H

// Mixes the sounds of the game, in place of DirectSound. Port only. It calculates with whole numbers, so every system gets the same
// result, and knows nothing of a sound card: whoever plays the sound fetches it with Mix.

#include <stddef.h>
#include <stdint.h>

struct cPlatformLock;
class cMusicPlayer;
class cSoundMixer;

// Sound data, 16 bits, the channels one after the other in each frame. Several voices may share them.
struct cSoundSamples {
    int    frequency;           // frames in a second
    int    channels;            // 1 or 2
    int    frames;
    int    users;               // for the mixer
    short *data;                // right behind this structure
};
// 0 if the numbers make no sense or there is no memory. All samples are 0 at first.
cSoundSamples *CreateSoundSamples(int frequency, int channels, int frames);
void FreeSoundSamples(cSoundSamples *samples);      // only for those that no mixer got. 0 is allowed
// An AIFF or WAVE file in memory with 8 or 16 bits, not packed. 0 if it is something else or damaged.
cSoundSamples *ReadSoundFile(const void *file, size_t size);

int32_t SoundVolumeToGain(int volume);              // hundredths of a decibel; 65536 = unchanged, 0 from cSoundVoice::SILENCE on

// One sound that can be heard, like a buffer of DirectSound. All functions may be used while another thread mixes.
class cSoundVoice {
public:
    enum { SILENCE = -10000, FULL_VOLUME = 0, MIN_FREQUENCY = 100, MAX_FREQUENCY = 100000 };
    enum { RAMP_FRAMES = 256 };         // a new volume is reached after so many frames, or there would be a click

    void Play(bool loop);               // goes on where it was stopped
    void Stop();
    bool IsPlaying() const;
    void SetPosition(int frame);        // behind the end: 0
    int  GetPosition() const;           // 0 after the end was reached
    void SetFrequency(int frequency);   // of the samples, so it changes the pitch
    void SetVolume(int volume);         // hundredths of a decibel, SILENCE..FULL_VOLUME
    // What the place of a sound adds to all this: a volume (not above 0), a pan as in SetPan and a factor for the pitch, 65536 = none.
    void SetSpace(int volume, int pan, int pitch);
    void SetPan(int pan);               // the same for the left side (positive) or the right one (negative), -10000..10000

private:
    friend class cSoundMixer;

    void SetGains();
    void SetStep();
    void MixInto(int32_t *out, int count);

    cSoundMixer   *m_mixer;
    cSoundVoice   *m_next;
    cSoundSamples *m_samples;
    uint64_t       m_position;          // in frames of the samples, 32 bits behind the point
    uint64_t       m_step;
    int            m_volume, m_pan, m_frequency;
    int            m_spaceVolume, m_pitch;
    int32_t        m_gain[2];           // left and right, 65536 = unchanged
    int32_t        m_newGain[2];
    int            m_ramp;              // frames until m_gain has reached m_newGain
    bool           m_playing, m_loop;
};

class cSoundMixer {
public:
    enum { FREQUENCY = 44100, CHANNELS = 2 };

    cSoundMixer();
    ~cSoundMixer();                                         // releases all voices
    cSoundMixer(const cSoundMixer &) = delete;
    cSoundMixer &operator=(const cSoundMixer &) = delete;

    // The samples belong to the mixer from then on, in case of failure (0) too. 0 is allowed.
    cSoundVoice *CreateVoice(cSoundSamples *samples);
    cSoundVoice *CopyVoice(const cSoundVoice *voice);       // the same samples and settings, stopped at the start
    void ReleaseVoice(cSoundVoice *voice);                  // 0 is allowed
    void SetMusic(cMusicPlayer *music);                     // is mixed in as well and has to live longer. 0 = none

    void Mix(short *out, int frames);                       // the next `frames` frames; asks for no memory

private:
    friend class cSoundVoice;
    enum { LOUDER = 3 };                // of 65536 for each frame: half a second from silence to unchanged
    void ReleaseSamples(cSoundSamples *samples);
    void TurnDown(const int32_t *frame);

    cPlatformLock *m_lock;
    cSoundVoice   *m_voices;
    cMusicPlayer  *m_music;
    int32_t        m_total;             // 65536 = unchanged, less for a moment after all together were too loud
};

#endif // LR2_SOUNDMIXER_H
