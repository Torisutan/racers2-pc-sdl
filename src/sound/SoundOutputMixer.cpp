// SoundOutputMixer.cpp -- the outputs "basic", "stereo" and "3D" on the port's own mixer. Port only. Volumes and places are calculated as
// the original does for DirectSound (basic 0x004f0720, stereo 0x004f0170, 3D 0x004ef910).
#include "SoundEngine.h"
#include "Log.h"
#include "CmdLine.h"
#include "DustPuffs.h"          // Fatal
#include "FileData.h"
#include "MobilePhysics.h"      // PhysicsFPS
#include "PlatformSound.h"
#include "PlatformWindow.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

// "/soundfile FILE": no sound card. Each step of a race makes as much sound as belongs to it, whatever the clock says, so every
// system writes the same file. Menus and loading write nothing.
static FILE *GetSoundFile()
{
    static FILE *file = 0;
    static bool  looked = false;
    if (!looked) {
        looked = true;
        char name[260];
        if (CmdLine_HasArg("/soundfile") && CmdLine_GetArgValue("/soundfile", name, sizeof(name))) {
            file = fopen(name, "wb");
            if (file == 0)
                Fatal("Cannot write %s", name);
        }
    }
    return file;
}

// The start of a WAVE file, with its size so far: "/steps" ends the game without warning.
static void WriteSoundHeader(FILE *file, uint32_t samplesSize)
{
    enum { FRAME = cSoundMixer::CHANNELS * 2 };
    unsigned char bytes[44];
    memcpy(bytes, "RIFF    WAVEfmt                     data    ", sizeof(bytes));
    cFileWriter riff(bytes + 4), format(bytes + 16), data(bytes + 40);
    riff.Int(samplesSize + 36);
    format.Int(16);
    format.Short(1);
    format.Short(cSoundMixer::CHANNELS);
    format.Int((int32_t)cSoundMixer::FREQUENCY);
    format.Int((int32_t)cSoundMixer::FREQUENCY * FRAME);
    format.Short(FRAME);
    format.Short(16);
    data.Int(samplesSize);
    fseek(file, 0, SEEK_SET);
    fwrite(bytes, 1, sizeof(bytes), file);
    fseek(file, 0, SEEK_END);
}

void cSoundOutputMixer::Record(int step)
{
    static int      last = 0, rest = 0;
    static uint32_t size = 0;
    FILE           *file = GetSoundFile();
    if (file == 0 || step < 0)
        return;
    if (step < last)                        // another race
        last = 0;
    rest += (step - last) * cSoundMixer::FREQUENCY;
    last = step;
    int frames = rest / cAtomPhysics::PhysicsFPS;
    rest %= cAtomPhysics::PhysicsFPS;
    while (frames > 0) {
        short         samples[1024 * cSoundMixer::CHANNELS];
        unsigned char bytes[sizeof(samples)];
        const int     count = frames < 1024 ? frames : 1024;
        gMusicPlayer.Fill();                // its thread may be late
        m_mixer.Mix(samples, count);
        cFileWriter writer(bytes);
        for (int i = 0; i < count * cSoundMixer::CHANNELS; i++)
            writer.Short((uint16_t)samples[i]);
        if (size == 0)
            WriteSoundHeader(file, 0);
        fwrite(bytes, 1, writer.pos, file);
        size += (uint32_t)writer.pos;
        frames -= count;
    }
    if (size != 0)
        WriteSoundHeader(file, size);
    fflush(file);
}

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
    m_mixer.SetMusic(&gMusicPlayer);
    Initialise();
}

cSoundOutputMixer::~cSoundOutputMixer()
{
    Release();
}

void cSoundOutputMixer::Initialise()
{
    cSoundOutputMixer::UpdateListener();
    m_status = GetSoundFile() != 0 || PlatformStartSound(FillOutput, this, cSoundMixer::FREQUENCY, cSoundMixer::CHANNELS);
    Log("Sound: %s", m_status ? "on" : PlatformLastError());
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
    effect->m_placed = 0;
}

static void GetVelocity(void *object, Vector *velocity)
{
    velocity->x = velocity->y = velocity->z = 0.0f;
    if (cSoundInterface::ObjectHasPhysics(object))
        cSoundInterface::ObjectGetVelocityVector(object, velocity);
}

// All new places take effect together, seen from the first listener.
void cSoundOutputMixer::UpdateListener()
{
    m_audible = PlatformWindowInFront() != 0;
    cPS2SoundInterface *sound = (cPS2SoundInterface *)g_soundSystem;
    if (m_quality != cSoundInterface::SOUND_QUALITY_3D || sound == 0 || !sound->HasListeners())
        return;
    void *object = sound->m_listeners[0].m_object;
    if (!cSoundInterface::ObjectHasPhysics(object))
        return;
    sSoundListener3D listener;
    Vector           right;
    cSoundInterface::ObjectGetPositionVector(object, &listener.position);
    GetVelocity(object, &listener.velocity);
    cSoundInterface::ObjectGetOrientMat(object, &right, &listener.up, &listener.front);
    for (cPS2SoundEffect &effect : sound->m_effects) {
        if (effect.m_buffer && effect.m_placed) {
            const sHeardSound heard = HearSound(effect.m_place, listener, effect.m_fullDistance, effect.m_farDistance);
            effect.m_buffer->SetSpace(heard.volume, heard.pan, heard.pitch);
        }
    }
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

// 0 from the distance `range` on, 1 where it is `width` less.
static float GetNearness(float distance, float range, float width)
{
    float nearness = (range - distance) / width;
    return nearness > 1.0f ? 1.0f : nearness < 0.0f ? 0.0f : nearness;
}

void cSoundOutputMixer::UpdateEffect(cPS2SoundEffect *effect)
{
    cSoundBuffer *buffer = effect->m_buffer;
    if (buffer == 0)
        return;
    if (m_quality == cSoundInterface::SOUND_QUALITY_3D) {
        UpdateEffect3D(effect);
        return;
    }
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
    SetBufferVolume(buffer, sound->m_masterVolRight * effect->m_fadeLevel * effect->m_volRight * GetNearness(distance, range, range));
}

void cSoundOutputMixer::UpdateEffect3D(cPS2SoundEffect *effect)
{
    cPS2SoundInterface *sound = (cPS2SoundInterface *)g_soundSystem;
    if (!effect->m_placed) {
        if (effect->m_owner == 0)
            return;
        effect->m_fullDistance = effect->m_minDistance;     // as DirectSound, which never hears of a later change
        effect->m_farDistance = effect->m_maxDistance;
        effect->m_place.position.x = effect->m_place.position.y = effect->m_place.position.z = 0.0f;
        effect->m_place.velocity = effect->m_place.position;
        effect->m_placed = 1;
    }

    cSoundListener &first = sound->m_listeners[0];
    if (effect->m_flags & 0x80) {
        sSoundVector position;
        GetEffectPosition(effect, &position);
        cSoundListener *listener = 0;
        sound->GetNearestListener(&position, &listener);
        if (listener) {
            sSoundVector listenerPosition, way;
            cSoundInterface::ObjectGetPositionVector(listener->m_object, &listenerPosition);
            way = position;
            way -= listenerPosition;
            const float distance = way.GetLength();
            if (listener->m_index == 0) {
                effect->m_place.position = position;
                effect->m_fadeLevel *= GetNearness(distance, effect->m_maxDistance + 50.0f, 50.0f);
            } else {
                // Everything is heard from the first listener: the sound moves by the distance between the two.
                cSoundInterface::ObjectGetPositionVector(first.m_object, &listenerPosition);
                position = way;
                position += listenerPosition;
                effect->m_place.position = position;
                const float range = effect->m_minDistance + effect->m_maxDistance;
                effect->m_fadeLevel *= GetNearness(distance, range, range);
            }

            if (effect->m_hasOwner == 0)
                effect->m_place.velocity = effect->m_velocity;
            else if (cSoundInterface::ObjectHasPhysics(effect->m_owner)) {
                if (effect->m_flags & 0x40)
                    GetVelocity(effect->m_owner, &effect->m_place.velocity);
                else if (first.m_inUse)
                    GetVelocity(first.m_object, &effect->m_place.velocity);
            }
        }
    } else if (first.m_inUse) {
        cSoundInterface::ObjectGetPositionVector(first.m_object, &effect->m_place.position);
        GetVelocity(first.m_object, &effect->m_place.velocity);
    }

    const float volume = sound->m_masterVolRight * effect->m_fadeLevel * effect->m_volRight;
    effect->m_buffer->SetVolume((int)((VolumeToPower(volume) * 10.0f - 10.0f) * 1000.0f));
}
