// SoundMixer.cpp -- see SoundMixer.h. Port only.
//
// The memory comes from malloc and not from the game's own memory system, which other threads must not use.
#include "SoundMixer.h"
#include "Music.h"
#include "PlatformThread.h"
#include "PortableMaths.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

struct cMixerGuard {
    cPlatformLock *lock;
    explicit cMixerGuard(cPlatformLock *which) : lock(which) { PlatformLock(lock); }
    ~cMixerGuard() { PlatformUnlock(lock); }
    cMixerGuard(const cMixerGuard &) = delete;
    cMixerGuard &operator=(const cMixerGuard &) = delete;
};

static int Limit(int value, int low, int high)
{
    return value < low ? low : value > high ? high : value;
}

cSoundSamples *CreateSoundSamples(int frequency, int channels, int frames)
{
    if (frequency < 1 || channels < 1 || channels > cSoundMixer::CHANNELS || frames < 1 || frames > INT32_MAX / 8)
        return 0;
    const size_t bytes = (size_t)frames * (size_t)channels * sizeof(short);
    void *memory = malloc(sizeof(cSoundSamples) + bytes);
    if (memory == 0)
        return 0;
    cSoundSamples *samples = (cSoundSamples *)memory;
    samples->frequency = frequency;
    samples->channels = channels;
    samples->frames = frames;
    samples->users = 0;
    samples->data = (short *)(void *)(samples + 1);
    memset(samples->data, 0, bytes);
    return samples;
}

void FreeSoundSamples(cSoundSamples *samples)
{
    free(samples);
}

void cSoundVoice::Play(bool loop)
{
    cMixerGuard guard(m_mixer->m_lock);
    if (!m_playing) {               // begins at once with its volume
        m_gain[0] = m_newGain[0];
        m_gain[1] = m_newGain[1];
        m_ramp = 0;
    }
    m_loop = loop;
    m_playing = true;
}

void cSoundVoice::Stop()
{
    cMixerGuard guard(m_mixer->m_lock);
    m_playing = false;
}

bool cSoundVoice::IsPlaying() const
{
    cMixerGuard guard(m_mixer->m_lock);
    return m_playing;
}

void cSoundVoice::SetPosition(int frame)
{
    cMixerGuard guard(m_mixer->m_lock);
    m_position = frame > 0 && frame < m_samples->frames ? (uint64_t)frame << 32 : 0;
}

int cSoundVoice::GetPosition() const
{
    cMixerGuard guard(m_mixer->m_lock);
    return (int)(m_position >> 32);
}

void cSoundVoice::SetFrequency(int frequency)
{
    cMixerGuard guard(m_mixer->m_lock);
    m_frequency = Limit(frequency, MIN_FREQUENCY, MAX_FREQUENCY);
    SetStep();
}

void cSoundVoice::SetStep()
{
    m_step = (((uint64_t)m_frequency << 32) / cSoundMixer::FREQUENCY * (uint64_t)m_pitch) >> 16;
}

void cSoundVoice::SetSpace(int volume, int pan, int pitch)
{
    cMixerGuard guard(m_mixer->m_lock);
    volume = Limit(volume, SILENCE, FULL_VOLUME);
    pan = Limit(pan, SILENCE, -SILENCE);
    if (volume != m_spaceVolume || pan != m_pan) {
        m_spaceVolume = volume;
        m_pan = pan;
        SetGains();
    }
    m_pitch = Limit(pitch, 65536 / 16, 65536 * 16);
    SetStep();
}

void cSoundVoice::SetVolume(int volume)
{
    cMixerGuard guard(m_mixer->m_lock);
    volume = Limit(volume, SILENCE, FULL_VOLUME);
    if (volume != m_volume) {
        m_volume = volume;
        SetGains();
    }
}

void cSoundVoice::SetPan(int pan)
{
    cMixerGuard guard(m_mixer->m_lock);
    pan = Limit(pan, SILENCE, -SILENCE);
    if (pan != m_pan) {
        m_pan = pan;
        SetGains();
    }
}

int32_t SoundVolumeToGain(int volume)
{
    if (volume > cSoundVoice::FULL_VOLUME)
        volume = cSoundVoice::FULL_VOLUME;
    return volume <= cSoundVoice::SILENCE ? 0 : (int32_t)(Exp10(volume / 2000.0) * 65536.0 + 0.5);
}

void cSoundVoice::SetGains()
{
    const int volume = m_volume + m_spaceVolume;
    m_newGain[0] = SoundVolumeToGain(m_pan > 0 ? volume - m_pan : volume);
    m_newGain[1] = SoundVolumeToGain(m_pan < 0 ? volume + m_pan : volume);
    m_ramp = RAMP_FRAMES;
}

// Adds the next `count` frames. Between two samples lies a straight line.
void cSoundVoice::MixInto(int32_t *out, int count)
{
    const short *data = m_samples->data;
    const int channels = m_samples->channels;
    const uint64_t end = (uint64_t)m_samples->frames << 32;

    for (int i = 0; i < count; i++) {
        if (m_ramp > 0) {
            m_gain[0] += (m_newGain[0] - m_gain[0]) / m_ramp;
            m_gain[1] += (m_newGain[1] - m_gain[1]) / m_ramp;
            m_ramp--;
        }
        const int frame = (int)(m_position >> 32);
        const int part = (int)((m_position & 0xffffffffu) >> 17);      // 15 bits
        const int next = frame + 1 < m_samples->frames ? frame + 1 : m_loop ? 0 : frame;
        for (int side = 0; side < cSoundMixer::CHANNELS; side++) {
            const int channel = side < channels ? side : 0;
            const int from = data[frame * channels + channel];
            const int to = data[next * channels + channel];
            const int value = from + (to - from) * part / 32768;
            out[i * cSoundMixer::CHANNELS + side] += value * m_gain[side] / 65536;
        }
        m_position += m_step;
        if (m_position >= end) {
            m_position = m_loop ? m_position % end : 0;
            if (!m_loop) {
                m_playing = false;
                return;
            }
        }
    }
}

cSoundMixer::cSoundMixer() : m_lock(PlatformCreateLock()), m_voices(0), m_music(0), m_total(65536)
{
}

cSoundMixer::~cSoundMixer()
{
    while (m_voices)
        ReleaseVoice(m_voices);
    PlatformDestroyLock(m_lock);
}

cSoundVoice *cSoundMixer::CreateVoice(cSoundSamples *samples)
{
    if (samples == 0)
        return 0;
    cSoundVoice *voice = (cSoundVoice *)malloc(sizeof(cSoundVoice));
    if (voice == 0) {
        FreeSoundSamples(samples);
        return 0;
    }
    samples->users = 1;
    voice->m_mixer = this;
    voice->m_samples = samples;
    voice->m_position = 0;
    voice->m_volume = cSoundVoice::FULL_VOLUME;
    voice->m_pan = voice->m_spaceVolume = 0;
    voice->m_pitch = 65536;
    voice->m_playing = voice->m_loop = false;
    voice->SetGains();
    voice->m_gain[0] = voice->m_newGain[0];
    voice->m_gain[1] = voice->m_newGain[1];
    voice->SetFrequency(samples->frequency);

    cMixerGuard guard(m_lock);
    voice->m_next = m_voices;
    m_voices = voice;
    return voice;
}

cSoundVoice *cSoundMixer::CopyVoice(const cSoundVoice *voice)
{
    if (voice == 0)
        return 0;
    cSoundVoice *copy = (cSoundVoice *)malloc(sizeof(cSoundVoice));
    if (copy == 0)
        return 0;
    cMixerGuard guard(m_lock);
    *copy = *voice;
    copy->m_samples->users++;
    copy->m_position = 0;
    copy->m_playing = false;
    copy->m_next = m_voices;
    m_voices = copy;
    return copy;
}

void cSoundMixer::ReleaseSamples(cSoundSamples *samples)
{
    if (--samples->users == 0)
        FreeSoundSamples(samples);
}

void cSoundMixer::ReleaseVoice(cSoundVoice *voice)
{
    if (voice == 0)
        return;
    {
        cMixerGuard guard(m_lock);
        cSoundVoice **link = &m_voices;
        while (*link != voice)
            link = &(*link)->m_next;
        *link = voice->m_next;
        ReleaseSamples(voice->m_samples);
    }
    free(voice);
}

void cSoundMixer::SetMusic(cMusicPlayer *music)
{
    cMixerGuard guard(m_lock);
    m_music = music;
}

// Too loud for 16 bits: both sides get quieter just enough, and slowly louder again. Cutting off would do so to every wave of a loud
// moment, which is heard as a rattle.
void cSoundMixer::TurnDown(const int32_t *frame)
{
    m_total = m_total < 65536 - LOUDER ? m_total + LOUDER : 65536;
    for (int side = 0; side < CHANNELS; side++) {
        const int64_t most = (frame[side] < 0 ? -(int64_t)INT16_MIN : INT16_MAX) * (int64_t)65536;
        const int64_t size = frame[side] < 0 ? -(int64_t)frame[side] : frame[side];
        if (size * m_total > most)
            m_total = (int32_t)(most / size);
    }
}

void cSoundMixer::Mix(short *out, int frames)
{
    enum { PART = 256 };
    int32_t sum[PART * CHANNELS];

    cMixerGuard guard(m_lock);
    while (frames > 0) {
        const int count = frames < PART ? frames : (int)PART;
        memset(sum, 0, sizeof(sum));
        for (cSoundVoice *voice = m_voices; voice; voice = voice->m_next)
            if (voice->m_playing)
                voice->MixInto(sum, count);
        if (m_music)
            m_music->MixInto(sum, count);
        for (int i = 0; i < count; i++) {
            TurnDown(&sum[i * CHANNELS]);
            for (int side = 0; side < CHANNELS; side++)
                *out++ = (short)((int64_t)sum[i * CHANNELS + side] * m_total / 65536);
        }
        frames -= count;
    }
}
