// SoundOutputMixer.cpp -- the outputs "basic" and "stereo" on the port's own mixer, for builds without DirectSound. Port only.
// The volumes are calculated as in SoundOutputBasic.cpp and SoundOutputStereo.cpp.
#include "SoundEngine.h"
#include "PlatformSound.h"
#include "PlatformWindow.h"
#include <math.h>
#include <string.h>

// The sound card's thread fetches the samples here. While another window is in front nothing is heard, as with DirectSound, but
// the sounds go on.
void cSoundOutputMixer::FillOutput(void *data, short *out, int frames)
{
    cSoundOutputMixer *output = (cSoundOutputMixer *)data;
    output->m_mixer.Mix(out, frames);
    if (!output->m_audible)
        memset(out, 0, (size_t)frames * cSoundMixer::CHANNELS * sizeof(short));
}

cSoundOutputMixer::cSoundOutputMixer(cSoundInterface::SoundQuality quality) : m_quality(quality), m_audible(false)
{
    m_status = 0;
    Initialise(0);
}

cSoundOutputMixer::~cSoundOutputMixer()
{
    Release();
}

void cSoundOutputMixer::Initialise(cSoundWindow /*window*/)
{
    cSoundOutputMixer::UpdateListener();
    m_status = PlatformStartSound(FillOutput, this, cSoundMixer::FREQUENCY, cSoundMixer::CHANNELS);
}

void cSoundOutputMixer::Release()
{
    if (m_status)
        PlatformStopSound();        // the thread is done with the mixer after this
    m_status = 0;
}

cSoundBuffer *cSoundOutputMixer::CreateBuffer(const void *file, unsigned int size)
{
    return file ? m_mixer.CreateVoice(ReadSoundFile(file, size)) : 0;
}

void cSoundOutputMixer::ReleaseBuffer(cSoundBuffer **buffer)
{
    m_mixer.ReleaseVoice(*buffer);
    *buffer = 0;
}

cSoundBuffer *cSoundOutputMixer::DuplicateBuffer(cSoundBuffer *buffer)
{
    return buffer ? m_mixer.CopyVoice(buffer) : 0;
}

void cSoundOutputMixer::ReleaseEffect(cPS2SoundEffect *effect)
{
    ReleaseBuffer(&effect->m_buffer);
}

void cSoundOutputMixer::UpdateListener()
{
    m_audible = PlatformWindowInFront() != 0;
}

unsigned int cSoundOutputMixer::GetSampleRate(const void *file, unsigned int size)
{
    cSoundSamples *samples = file ? ReadSoundFile(file, size) : 0;
    unsigned int frequency = samples ? (unsigned int)samples->frequency : 0;
    FreeSoundSamples(samples);
    return frequency;
}

int cSoundOutputMixer::Play(cSoundBuffer *buffer, unsigned int loop)
{
    if (buffer == 0)
        return 0;
    if (!buffer->IsPlaying())
        buffer->Play(loop != 0);
    return 1;
}

int cSoundOutputMixer::Stop(cSoundBuffer *buffer)
{
    if (buffer == 0)
        return 0;
    buffer->Stop();
    return 1;
}

int cSoundOutputMixer::IsPlaying(cSoundBuffer *buffer)
{
    return buffer != 0 && buffer->IsPlaying();
}

int cSoundOutputMixer::SetFrequency(cSoundBuffer *buffer, int frequency)
{
    if (buffer == 0)
        return 0;
    buffer->SetFrequency(frequency);        // keeps to the limits itself
    return 1;
}

int cSoundOutputMixer::Rewind(cSoundBuffer *buffer)
{
    if (buffer == 0)
        return 0;
    buffer->SetPosition(0);
    return 1;
}

static void SetBufferVolume(cSoundBuffer *buffer, float volume)
{
    buffer->SetVolume((int)((VolumeToPower(volume) * 4.0f - 4.0f) * 1000.0f));
}

// The share of `distance` on the way from full volume to silence.
static float GetNearness(float distance, float range)
{
    float nearness = (range - distance) / range;
    return nearness > 1.0f ? 1.0f : nearness < 0.0f ? 0.0f : nearness;
}

void cSoundOutputMixer::UpdateEffect(cPS2SoundEffect *effect)
{
    cSoundBuffer *buffer = effect->m_buffer;
    if (buffer == 0)
        return;
    if (effect->m_silent == 1) {
        buffer->SetVolume(-8000);
        return;
    }
    cPS2SoundInterface *sound = (cPS2SoundInterface *)g_soundSystem;
    if ((effect->m_flags & 0x80) == 0) {
        SetBufferVolume(buffer, sound->m_masterVolRight * effect->m_volRight);
        return;
    }

    sSoundVector position, listenerPosition;
    GetEffectPosition(effect, &position);
    listenerPosition.Clear();
    cSoundListener *listener = 0;
    sound->GetNearestListener(&position, &listener);
    if (listener)
        cSoundInterface::ObjectGetPositionVector(listener->m_object, &listenerPosition);
    else if (m_quality != cSoundInterface::SOUND_QUALITY_BASIC)
        return;
    position -= listenerPosition;
    float distance = position.GetLength();

    float range = 200.0f;
    if (m_quality != cSoundInterface::SOUND_QUALITY_BASIC) {
        range = effect->m_minDistance + effect->m_maxDistance;
        sSoundVector right, up, front;
        right.Clear();
        cSoundInterface::ObjectGetOrientMat(listener->m_object, &right, &up, &front);
        float pan = position.x * right.x + position.y * right.y + position.z * right.z;
        if (distance != 0.0f)
            pan /= distance;
        buffer->SetPan((int)(fabsf(pan) * pan * 10000.0f));
    }
    SetBufferVolume(buffer, sound->m_masterVolRight * effect->m_fadeLevel * effect->m_volRight * GetNearness(distance, range));
}
