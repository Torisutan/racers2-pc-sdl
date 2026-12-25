// SoundEngine.cpp -- cSoundInterface::GetSoundSystem(int), the sound-system singleton getter.
// PS2 twin: Sound Engine.cpp -> cSoundInterface::GetSoundSystem(int) @ PS2 0x002cdf70.
// PC OG: FUN_004af2f0 (0x6c bytes). Called from WinMain and AppMainLoop with quality=1. Lazy-inits the
// global sound system @0x0065312c on first call: cache a handle read by GetSoundWindow into 0x653128,
// allocate the 0x2a624-byte sound object (FUN_004a4190), construct it (FUN_004af380 with FUN_0043dcd0's
// arg), then register a one-shot atexit teardown (thunk 0x4af2e0). Backend base.

#include "TextCase.h"
#include "SoundInterface.h"   // cSoundInterface spine (this TU defines the static GetSoundSystem getter)
#include "SoundEngine.h"      // the concrete sound system and its streaming music player
#include "MemorySystem.h"
#include "Maths.h"              // Vector
#include "DustPuffs.h"          // Fatal
#ifdef LR2_DIRECTX
#include <dsound.h>
#include "CommentaryStream.h"
#endif
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "Application.h"        // cApplication::GetPhysicsFPS
#include "Object.h"             // a sound's owner is a cObject
#include "MobilePhysics.h"
#include "ReverbArea.h"         // cObject::GetcObject
#include "FloatToInt.h"
#include "File.h"               // cFile
#include "MathsConstants.h"
#include "InitSoundEffect.h"
#include "PortableMaths.h"

void *g_soundInit;   // 0x00653128
static int g_soundAtexitOnce = 1;   // 0x00549f50
cSoundInterface *g_soundSystem = 0;   // 0x0065312c


// OG 0x004af2b0
float sSoundVector::GetLength() const
{
    return (float)sqrt(x * x + y * y + z * z);
}

// The CRT calls this one at exit. (OG 0x004af2e0; name [inferred])
static void SoundSystemAtExit()
{
    ShutdownSoundSystem();
}

// cSoundInterface::GetSoundSystem(int)  (OG FUN_004af2f0) -- return the singleton, constructing it on the
// first call with quality==1.
cSoundInterface *cSoundInterface::GetSoundSystem(int quality)
{
    if (g_soundSystem == 0 && quality == 1) {
        g_soundInit = GetSoundWindow();
        g_soundSystem = new cPS2SoundInterface(GetReverbType());
        if (g_soundAtexitOnce != 0) {
            g_soundAtexitOnce = 0;
            atexit(SoundSystemAtExit);
        }
    }
    return g_soundSystem;
}

// OG 0x004af360
void ShutdownSoundSystem()
{
    if (g_soundSystem) {
        delete g_soundSystem;
        g_soundSystem = 0;
    }
}

#include "DebugHandling.h"

cSoundOutput *gpSoundOutput = 0;   // 0x00653124

// cPS2SoundInterface::~cPS2SoundInterface()  (PC 0x004af430). The output object lives on the CRT heap.
cPS2SoundInterface::~cPS2SoundInterface()
{
    ReleaseEffects();
    ReleaseSamples();
    StopMusic();

    cMemorySystem::GetMemorySys()->engineShutdown = 1;
    if (gpSoundOutput) {
        delete gpSoundOutput;
        gpSoundOutput = 0;
    }
    cMemorySystem::GetMemorySys()->engineShutdown = 0;
}

// 0x00503340. Loudness is felt on a logarithmic scale: 0.1 is silent, 1 is full.
float VolumeToPower(float volume)
{
    if (volume <= 0.1f)
        return 0.0f;
    if (volume >= 0.95f)
        return 1.0f;
    return (float)Log10((double)(volume * 10.0f));
}

// ---- the sound system ----

// The low bound is tested twice: VC6 joins the two tests, which leaves `value = low` behind other code (0x004affd0).
inline float Clamp(float value, float low, float high)   // [inferred]
{
    if (value < low || value > high) {
        if (value < low)
            value = low;
        else
            value = high;
    }
    return value;
}

// cPS2SoundInterface::cPS2SoundInterface(int)  (OG 0x004af380)
cPS2SoundInterface::cPS2SoundInterface(int /*reverbType*/)
{
    m_quality = SOUND_QUALITY_BASIC;    // port: retail leaves it as the memory is. The settings of the player come later
    Initialise();
}

// Port: the kinds of output differ from system to system.
static cSoundOutput *NewSoundOutput(cSoundInterface::SoundQuality quality)
{
#ifdef LR2_DIRECTX
    if (quality == cSoundInterface::SOUND_QUALITY_3D)
        return new cSoundOutput3D((HWND)g_soundInit);
    if (quality == cSoundInterface::SOUND_QUALITY_STEREO)
        return new cSoundOutputStereo((HWND)g_soundInit);
    return new cSoundOutputBasic((HWND)g_soundInit);
#else
    return new cSoundOutputMixer(quality);
#endif
}

// Makes the output for the wanted quality and falls back to a simpler one; the output object lives on the CRT heap.
void cPS2SoundInterface::CreateOutput()
{
    cMemorySystem::GetMemorySys()->engineShutdown = 1;
    switch (m_quality) {
    case SOUND_QUALITY_BASIC:
        gpSoundOutput = NewSoundOutput(SOUND_QUALITY_BASIC);
        if (gpSoundOutput->m_status == 0) {
            m_noOutput = 1;
            if (gpSoundOutput) {
                delete gpSoundOutput;
                gpSoundOutput = 0;
            }
        }
        break;
    case SOUND_QUALITY_STEREO:
        gpSoundOutput = NewSoundOutput(SOUND_QUALITY_STEREO);
        if (gpSoundOutput->m_status == 0)
            SetQuality(SOUND_QUALITY_BASIC);
        break;
    case SOUND_QUALITY_3D:
        gpSoundOutput = NewSoundOutput(SOUND_QUALITY_3D);
        if (gpSoundOutput->m_status == 0)
            SetQuality(SOUND_QUALITY_STEREO);
        break;
    case SOUND_QUALITY_NONE:
        m_noOutput = 1;
        if (gpSoundOutput) {
            delete gpSoundOutput;
            gpSoundOutput = 0;
        }
        break;
    default:
        gpSoundOutput = NewSoundOutput(SOUND_QUALITY_STEREO);
        if (gpSoundOutput->m_status == 0)
            SetQuality(SOUND_QUALITY_BASIC);
        break;
    }
    cMemorySystem::GetMemorySys()->engineShutdown = 0;
}

// OG 0x004af4e0
void cPS2SoundInterface::Initialise()
{
    m_maxActive = 12;
    m_commentaryOpen = 0;
    m_useStreamingMusic = 0;
    m_musicStarted = 0;
    m_musicVolume = 0.0f;
#ifdef LR2_DIRECTX
    m_cdTrack = 0;
    m_music = 0;
#endif
    m_musicCreated = 0;
    m_suspended = 0;
    m_noOutput = 0;
    m_numListeners = 0;
    MasterSetReverb(0.0f, 0.0f);
    m_frameTime = GetSecondsPerFrame();

    CreateOutput();

    ResetEffects();
    ResetSamples();
    ResetListeners();
    MasterSetVolume(1.0f, 1.0f);
    MasterSetReverb(0.0f, 0.0f);
    m_unk18 = -1;
    MasterPauseSounds(0);
}

// OG 0x004af6c0
void cPS2SoundInterface::GetQuality(SoundQuality &q)
{
    q = m_quality;
}

// Restarting the system makes the new kind of output. (OG 0x004af6d0)
void cPS2SoundInterface::SetQuality(SoundQuality q)
{
    if (m_quality != q) {
        m_quality = q;
        if (m_noOutput == 0 && gpSoundOutput->m_status != 0)
            Suspend();
        Restore();
    }
}

// OG 0x004af710
void cPS2SoundInterface::MasterSetVolume(float left, float right)
{
    m_masterVolLeft = Clamp(left, 0.0f, 1.0f);
    m_masterVolRight = Clamp(right, 0.0f, 1.0f);
}

// OG 0x004af790
void cPS2SoundInterface::MasterGetVolume(float &left, float &right)
{
    left = m_masterVolLeft;
    right = m_masterVolRight;
}

// OG 0x004af7b0
void cPS2SoundInterface::MasterSetReverb(float a, float b)
{
    m_reverbChanged = 1;
    m_reverbRoom = a * 4000.0f - 2000.0f;
    m_reverbDecay = b / 10.0f;
}

// OG 0x004af7e0
void cPS2SoundInterface::MasterPauseSounds(int pause)
{
    m_paused = pause != 0;
#ifdef LR2_DIRECTX
    if (m_music)
        m_music->Pause(pause);
#else
    gMusicPlayer.Pause(pause != 0);
#endif
}

// OG 0x004af810
void cPS2SoundInterface::UpdateSoundSystem(int step)
{
    if (m_noOutput == 0 && m_suspended == 0) {
        m_frameTime = GetSecondsPerFrame();
        UpdateEffects();
        StopFinishedEffects();
        UpdateActiveEffects();
        gpSoundOutput->UpdateListener();
#ifdef LR2_DIRECTX
        (void)step;
#else
        static_cast<cSoundOutputMixer *>(gpSoundOutput)->Record(step);
#endif
        if (m_commentaryOpen)
            PlayNextCommentary();
    }
}

// OG 0x004af860
void cPS2SoundInterface::StopFinishedEffects()
{
    for (int i = 0; i < 0x200; i++) {
        cPS2SoundEffect *effect = &m_effects[i];
        if (effect->m_inUse && effect->m_paused == 0 && (effect->m_stopped == 0 || effect->m_started == 0)) {
            int restart = (int)((effect->m_flags >> 10) & 1);
            gpSoundOutput->Stop(effect->m_buffer);
            if (restart)
                effect->m_started = 1;
            else
                effect->m_stopped = 1;
        }
    }
}

// Hands changes of pitch and start requests to the output. (OG 0x004af8d0)
void cPS2SoundInterface::UpdateActiveEffects()
{
    cPS2SoundEffect *effect = m_firstActive;
    while (effect) {
        cSoundBuffer *buffer = effect->m_buffer;
        int loop = (int)((effect->m_flags >> 10) & 1);
        if (effect->m_rewind) {
            if ((effect->m_flags & 0x400) == 0)
                gpSoundOutput->Rewind(buffer);
            effect->m_rewind = 0;
        }
        if (effect->m_frequency)
            gpSoundOutput->SetFrequency(buffer, FloatToInt((float)effect->m_frequency * effect->m_pitch));
        if (effect->m_started) {
            gpSoundOutput->Play(buffer, (unsigned int)loop);
            effect->m_started = 0;
        }
        effect = effect->m_nextActive;
    }
}

// The next change comes after a random time between the two limits. [inferred], always inlined
inline void cPS2SoundEffect::WaitOffTime()
{
    if (m_offTimeB - m_offTimeA == 0.0f)
        m_duration = m_offTimeA;
    else
        m_duration = (float)(CRand() % FloatToInt(m_offTimeB - m_offTimeA)) + m_offTimeA + 1.0f;
}

inline void cPS2SoundEffect::WaitOnTime()
{
    if (m_onTimeB - m_onTimeA == 0.0f)
        m_duration = m_onTimeA;
    else
        m_duration = (float)(CRand() % FloatToInt(m_onTimeB - m_onTimeA)) + m_onTimeA + 1.0f;
}

// Moves every effect with on and off times through its cycle, then picks the ones to play: those within hearing, best
// rank first. (OG 0x004af980)
void cPS2SoundInterface::UpdateEffects()
{
    m_firstActive = 0;
    cPS2SoundEffect *effect = m_effects;
    for (int i = 0; i < 0x200; i++, effect++) {
        effect->m_nextActive = 0;
        effect->m_paused = 0;
        if ((effect->m_flags & 0x200) && effect->m_onTimeB != 0.0f) {
            if (effect->m_onTimeB - effect->m_onTimeA >= 0.0f && effect->m_offTimeB - effect->m_offTimeA >= 0.0f) {
                effect->m_timer += m_frameTime;
                switch (effect->m_fadeState) {
                case 0:
                    if (effect->m_timer >= effect->m_duration) {
                        if (effect->m_started != 1 && effect->m_stopped != 1) {
                            if (effect->m_fadeTimeB == 0.0f) {
                                effect->m_fadeState = 0;
                                effect->m_timer = 0.0f;
                                effect->WaitOffTime();
                                effect->StopSound();
                            } else {
                                effect->m_fadeState = 1;
                                effect->m_timer = 0.0f;
                                effect->m_duration = effect->m_fadeTimeB;
                            }
                        } else {
                            if (effect->m_fadeTimeA == 0.0f) {
                                effect->m_fadeState = 0;
                                effect->m_timer = 0.0f;
                                effect->WaitOnTime();
                                effect->StartSound();
                            } else {
                                effect->StartSound();
                                effect->m_fadeState = 2;
                                effect->m_timer = 0.0f;
                                effect->m_duration = effect->m_fadeTimeA;
                            }
                        }
                    }
                    break;
                case 1:
                    if (effect->m_fadeLevel <= 0.0f) {
                        effect->StopSound();
                        effect->m_timer = 0.0f;
                        effect->WaitOnTime();
                        effect->m_fadeState = 0;
                        break;
                    }
                    effect->m_fadeLevel = 1.0f - effect->m_timer / effect->m_duration;
                    break;
                case 2:
                    if (effect->m_fadeLevel >= 1.0f) {
                        effect->StartSound();
                        effect->m_timer = 0.0f;
                        effect->WaitOffTime();
                        effect->m_fadeState = 0;
                        break;
                    }
                    effect->m_fadeLevel = effect->m_timer / effect->m_duration;
                    break;
                }
            }
        } else {
            effect->m_fadeLevel = 1.0f;
        }
        gpSoundOutput->UpdateEffect(effect);

        if (effect->m_inUse && effect->m_stopped == 0 && (effect->m_flags & 0x10) && (m_paused == 0 || (effect->m_flags & 0x4000))) {
            if (effect->m_silent) {
                if (effect->m_buffer)       // port: 0 if there is no such file
                    effect->m_buffer->SetVolume(-8000);
                if (effect->m_owner == 0)
                    effect->m_owner = ObjectGetFromName(effect->m_ownerName);
                effect->m_silent = 0;
            }
            cSoundBuffer *buffer = effect->m_buffer;
            if ((effect->m_flags & 0x400) || effect->m_started || gpSoundOutput->IsPlaying(buffer)) {
                if (effect->m_flags & 0x80) {
                    sSoundVector position;
                    sSoundVector listenerPosition;
                    if (effect->m_hasOwner == 0)
                        position = effect->m_velocity;
                    else if (ObjectHasPhysics(effect->m_owner))
                        ObjectGetPositionVector(effect->m_owner, &position);
                    else
                        position = effect->m_position;
                    GetNearestListenerPosition(&position, &listenerPosition);
                    position -= listenerPosition;
                    effect->m_distance = position.GetLength();
                    if (effect->m_maxDistance + 50.0f < effect->m_distance)
                        continue;
                }

                cPS2SoundEffect **link = &m_firstActive;
                for (int n = 0; n < m_maxActive; n++) {
                    cPS2SoundEffect *other = *link;
                    if (other == 0 || other->GetRank() > effect->GetRank() || (effect->m_flags & 0x80) == 0) {
                        effect->m_nextActive = other;
                        *link = effect;
                        break;
                    }
                    link = &other->m_nextActive;
                }
            }
        }
    }

    effect = m_firstActive;
    for (int n = 0; n < m_maxActive && effect; n++) {
        effect->m_paused = 1;
        effect = effect->m_nextActive;
    }
}

// OG 0x004aff40
void cPS2SoundInterface::SfxAddSound(sInitSoundEffect *init, void *owner, unsigned int /*flags*/)
{
    cPS2SoundEffect *effect = GetFreeEffect();
    if (effect) {
        effect->m_owner = owner;
        effect->m_ownerName = init->m_objName;
        effect->m_name = init->m_name;
        if (strcmp(effect->m_ownerName.d, "NON C OBJECT") == 0)
            effect->m_hasOwner = 0;
        else
            effect->m_hasOwner = 1;
        effect->m_volLeft = Clamp(init->m_volumeC8, 0.0f, 1.0f);
        effect->m_volRight = Clamp(init->m_volumeCC, 0.0f, 1.0f);
        effect->m_pitch = Clamp(init->m_pitchD0, 0.0f, 4.0f);
        effect->m_flags = (unsigned int)((init->m_flags114 ? 0x4000 : 0) | (init->m_flagsF0 ? 0x400 : 0) | (init->m_flagsF4 ? 0x210 : 0)
            | (init->m_flagsDC ? 0x100 : 0) | (init->m_flagsD8 ? 0x80 : 0) | (init->m_flagsD4 ? 0x40 : 0)
            | (init->m_flagsEC ? 0x10 : 0) | (init->m_priorityE0 & 0xf));
        effect->m_offTimeA = init->m_valueFC;
        effect->m_offTimeB = init->m_value100;
        effect->m_onTimeA = init->m_value104;
        effect->m_onTimeB = init->m_value108;
        effect->m_fadeTimeA = init->m_value10C;
        effect->m_fadeTimeB = init->m_value110;
        if (init->m_maxDistanceE8 >= 0.0f && init->m_minDistanceE4 >= 0.0f) {
            effect->m_maxDistance = init->m_maxDistanceE8;
            effect->m_minDistance = init->m_minDistanceE4;
        }
        effect->m_started = 1;
        effect->m_stopped = 0;
        effect->m_rewind = 0;
        effect->m_silent = 1;
        effect->m_inUse = 1;

        cSoundSample *sample = LoadSample(&init->m_file);
        if (sample) {
            effect->m_buffer = gpSoundOutput->DuplicateBuffer(sample->m_buffer);
            effect->m_frequency = sample->m_frequency;
            effect->m_sample = sample;
            sample->m_refCount++;
        }
    }
}


// OG 0x004b01e0
void cPS2SoundInterface::SfxRemoveSound(cSoundEffect *sound)
{
    if (sound)
        ((cPS2SoundEffect *)sound)->Release();
}

// OG 0x004b01f0
void cPS2SoundInterface::SfxRemoveAllFromObj(void *obj)
{
    if (obj) {
        for (int i = 0; i < 0x200; i++) {
            cPS2SoundEffect *effect = &m_effects[i];
            if (effect->m_owner == obj)
                effect->Release();
        }
    }
}

// OG 0x004b0220
cSoundEffect *cPS2SoundInterface::SfxGetSound(void *owner, String24 *name)
{
    if (owner) {
        for (int i = 0; i < 0x200; i++) {
            cPS2SoundEffect *effect = &m_effects[i];
            if (effect->m_inUse && effect->m_owner == owner && effect->m_name == *name)
                return effect;
        }
    }
    return 0;
}

// OG 0x004b0290
int cPS2SoundInterface::GetSoundStatus(int which)
{
    cSoundBuffer *buffer = m_effects[which].m_buffer;
    return buffer ? gpSoundOutput->IsPlaying(buffer) : 0;       // port: retail crashes if the effect has no buffer
}

// OG 0x004b02d0
void cPS2SoundInterface::ResetEffects()
{
    for (int i = 0; i < 0x200; i++) {
        cPS2SoundEffect *effect = &m_effects[i];
        effect->Reset();
        effect->m_index = i;
    }
}

// OG 0x004b0300
void cPS2SoundInterface::ReleaseEffects()
{
    for (int i = 0; i < 0x200; i++)
        m_effects[i].Release();
}

// OG 0x004b0320
cPS2SoundEffect *cPS2SoundInterface::GetFreeEffect()
{
    for (int i = 0; i < 0x200; i++) {
        cPS2SoundEffect *effect = &m_effects[i];
        if (effect->m_inUse == 0)
            return effect;
    }
    return 0;
}

// ---- one sound ----

// OG 0x004b0340
cPS2SoundEffect::cPS2SoundEffect()
{
    Reset();
}

// OG 0x004b03b0
void cPS2SoundEffect::Reset()
{
    m_nextActive = 0;
    m_inUse = 0;
    m_started = 0;
    m_stopped = 0;
    m_paused = 0;           // port: unset in the original, but the first Restore reads it
    m_distance = 0.0f;
    m_duration = 0.0f;      // port: as above, UpdateEffects compares the timer with it
    m_rewind = 0;
    m_silent = 1;
    m_hasOwner = 1;
    m_owner = 0;
    m_flags = 0;
    m_ownerName = "";
    m_name = "";
    m_pitch = 1.0f;
    m_volLeft = 1.0f;
    m_volRight = 1.0f;
    m_offTimeA = 0.0f;
    m_offTimeB = 0.0f;
    m_onTimeA = 0.0f;
    m_onTimeB = 0.0f;
    m_fadeTimeA = 0.0f;
    m_fadeTimeB = 0.0f;
    m_maxDistance = 150.0f;
    m_minDistance = 30.0f;
    m_sample = 0;
    m_buffer = 0;
    m_frequency = 0;
#ifdef LR2_DIRECTX
    m_buffer3D = 0;
    m_unkc8 = 0;
#else
    m_placed = 0;
#endif
    m_direction.Clear();
    m_position.Clear();
    m_velocity.Clear();
    m_timer = 0.0f;
    m_fadeState = 0;
    m_fadeLevel = 1.0f;
}

// OG 0x004b04c0
cPS2SoundEffect::~cPS2SoundEffect()
{
    Release();
}

// OG 0x004b04e0
void cPS2SoundEffect::Release()
{
    ReleaseBuffer();
    Reset();
}

// The last effect of a sample frees it. (OG 0x004b0500)
void cPS2SoundEffect::ReleaseBuffer()
{
    if (m_buffer) {
        gpSoundOutput->ReleaseEffect(this);
        m_buffer = 0;
        if (m_sample) {
            m_sample->m_refCount--;
            if (m_sample->m_refCount == 0) {
                m_sample->Release();
                m_sample = 0;
            }
        }
    }
}

// OG 0x004b0550
int cPS2SoundEffect::GetSoundIndex()
{
    return m_index;
}

// OG 0x004b0560
void cPS2SoundEffect::SetPosition(float x, float y, float z)
{
    m_position.x = x;
    m_position.y = y;
    m_position.z = z;
}

// OG 0x004b0580
void cPS2SoundEffect::SetVelocity(float x, float y, float z)
{
    m_velocity.x = x;
    m_velocity.y = y;
    m_velocity.z = z;
}

// OG 0x004b05a0
void cPS2SoundEffect::SetDirection(float x, float y, float z)
{
    m_direction.x = x;
    m_direction.y = y;
    m_direction.z = z;
}

// Only the second distance is kept. (OG 0x004b05c0)
void cPS2SoundEffect::SetObjectDistances(float /*a*/, float b)
{
    m_minDistance = b;
}

// OG 0x004b05d0
void cPS2SoundEffect::SetPriority(unsigned int priority)
{
    m_flags = (m_flags & ~0xfu) | priority;
}

// OG 0x004b05f0
void cPS2SoundEffect::SetFlags(unsigned int flags)
{
    m_flags = (m_flags & 0xf) | flags;
}

// OG 0x004b0610
void cPS2SoundEffect::SetOffTimes(float a, float b)
{
    m_offTimeA = a;
    m_offTimeB = b;
}

// OG 0x004b0630
void cPS2SoundEffect::SetOnTimes(float a, float b)
{
    m_onTimeA = a;
    m_onTimeB = b;
}

// OG 0x004b0650
void cPS2SoundEffect::SetFadeTimes(float a, float b)
{
    m_fadeTimeA = a;
    m_fadeTimeB = b;
}

// OG 0x004b0670
void cPS2SoundEffect::SetVol(float left, float right)
{
    m_volLeft = Clamp(left, 0.0f, 1.0f);
    m_volRight = Clamp(right, 0.0f, 1.0f);
}

// OG 0x004b0700
void cPS2SoundEffect::SetPitch(float pitch)
{
    m_pitch = Clamp(pitch, 0.0f, 4.0f);
}

// OG 0x004b0750
void cPS2SoundEffect::StartSound()
{
    m_flags |= 0x10;
    m_stopped = 0;
    m_started = 1;
    m_rewind = 1;
}

// OG 0x004b0780
void cPS2SoundEffect::StopSound()
{
    m_flags &= ~0x10u;
}

// OG 0x004b0790
void cPS2SoundEffect::AllowReverb(int allow)
{
    if (allow)
        m_flags |= 0x100;
    else
        m_flags &= ~0x100u;
}

// ---- the loaded samples ----

// OG 0x004b07c0
void cPS2SoundInterface::ResetSamples()
{
    for (int i = 0; i < 0x100; i++)
        m_samples[i].Reset();
}

// OG 0x004b07e0
void cPS2SoundInterface::ReleaseSamples()
{
    for (int i = 0; i < 0x100; i++)
        m_samples[i].Release();
}

// OG 0x004b0800
cSoundSample *cPS2SoundInterface::FindSample(const char *name)
{
    for (int i = 0; i < 0x100; i++) {
        cSoundSample *sample = &m_samples[i];
        if (sample->m_inUse && strcmp(sample->m_fileName.name, name) == 0)
            return sample;
    }
    return 0;
}

// OG 0x004b0870
cSoundSample *cPS2SoundInterface::GetFreeSample()
{
    for (int i = 0; i < 0x100; i++) {
        cSoundSample *sample = &m_samples[i];
        if (sample->m_inUse == 0)
            return sample;
    }
    return 0;
}

// The sample of a file, loaded if no effect has it yet. (OG 0x004b08a0)
cSoundSample *cPS2SoundInterface::LoadSample(sFileName *fileName)
{
    if (m_noOutput)
        return 0;

    sFileName name;
    MakeSampleName(&name, fileName);
    cSoundSample *sample = FindSample(name.name);
    if (sample == 0) {
        sample = GetFreeSample();
        if (sample == 0)
            return sample;
        if (sample->Load(name) == 0) {
            sample->Release();
            return 0;
        }
        sample->m_buffer = gpSoundOutput->CreateBuffer(sample->m_data, sample->m_dataSize);
        sample->m_frequency = (int)gpSoundOutput->GetSampleRate(sample->m_data, sample->m_dataSize);
        sample->FreeData();
        sample->m_refCount = 0;
        sample->m_inUse = 1;
    }
    return sample;
}

// Every sound file is an .aif file here, whatever the level files call it. (OG 0x004b09b0)
void cPS2SoundInterface::MakeSampleName(sFileName *result, const sFileName *fileName)
{
    char *extension = 0;
    *result = *fileName;
    for (unsigned int i = 0; i < 0x7e; i++) {
        if (result->name[i] == 0)
            break;
        if (result->name[i] == '.')
            extension = &result->name[i + 1];
    }
    if (extension)
        strcpy(extension, "aif");
    ConvertToLowerCase(result->name);
}

// OG 0x004b0a20
cSoundSample::cSoundSample()
{
    Reset();
}

// OG 0x004b0a40
void cSoundSample::Reset()
{
    m_inUse = 0;
    m_refCount = 0;
    m_fileName.SetName("");
    m_dataSize = 0;
    m_data = 0;
    m_buffer = 0;
    m_frequency = 0;
}

// OG 0x004b0a80
cSoundSample::~cSoundSample()
{
    Release();
}

// OG 0x004b0a90
void cSoundSample::Release()
{
    if (m_buffer) {
        gpSoundOutput->ReleaseBuffer(&m_buffer);
        m_buffer = 0;
    }
    FreeData();
    Reset();
}

// OG 0x004b0ad0
int cSoundSample::Load(sFileName fileName)
{
    m_fileName = fileName;
    int opened = 0;
    cFile file(fileName.name, kFileRead, &opened);
    if (!opened)
        return 0;
    int size = file.Size();
    m_dataSize = (unsigned int)size;
    if (size <= 0)
        return 0;

    cMemorySystem::GetMemorySys()->engineShutdown = 1;
    m_data = new char[m_dataSize];
    cMemorySystem::GetMemorySys()->engineShutdown = 0;
    if (m_data == 0)
        return 0;
    if (!file.Read(m_data, (int)m_dataSize, 1))
        return 0;
    file.CloseFile();
    return 1;
}

// The file's bytes live on the CRT heap. (OG 0x004b0bd0)
void cSoundSample::FreeData()
{
    if (m_data) {
        cMemorySystem::GetMemorySys()->engineShutdown = 1;
        delete[] m_data;
        cMemorySystem::GetMemorySys()->engineShutdown = 0;
        m_data = 0;
        m_dataSize = 0;
    }
}

// ---- the listeners ----

// OG 0x004b0c20
void cPS2SoundInterface::ListenerAdd(const String24 *name, void *listener)
{
    cSoundListener *entry = GetFreeListener();
    if (entry) {
        entry->m_name = *name;
        entry->m_inUse = 1;
        entry->m_object = listener;
        m_numListeners++;
    }
}

// OG 0x004b0c60
void cPS2SoundInterface::ListenerRemove(void *listener)
{
    cSoundListener *entry = FindListener(listener);
    if (entry) {
        entry->m_inUse = 0;
        if (--m_numListeners < 0)
            Fatal("Invalid amount of listeners <0");
    }
}

// OG 0x004b0ca0
void cPS2SoundInterface::ListenerPause(void *listener, int pause)
{
    cSoundListener *entry = FindListener(listener);
    if (entry)
        entry->m_paused = pause;
}

// OG 0x004b0cc0
void cPS2SoundInterface::ListenerReverb(void *listener, int reverb)
{
    cSoundListener *entry = FindListener(listener);
    if (entry)
        entry->m_reverb = reverb;
}

// OG 0x004b0ce0
void cPS2SoundInterface::ListenerVol(void *listener, float left, float right)
{
    cSoundListener *entry = FindListener(listener);
    if (entry) {
        entry->m_volLeft = Clamp(left, 0.0f, 1.0f);
        entry->m_volRight = Clamp(right, 0.0f, 1.0f);
    }
}

// OG 0x004b0d80
void cPS2SoundInterface::ResetListeners()
{
    for (int i = 0; i < 8; i++) {
        cSoundListener *listener = &m_listeners[i];
        listener->Reset();
        listener->m_index = i;
    }
}

// OG 0x004b0da0
cSoundListener *cPS2SoundInterface::GetFreeListener()
{
    for (int i = 0; i < 8; i++) {
        cSoundListener *listener = &m_listeners[i];
        if (listener->m_inUse == 0)
            return listener;
    }
    return 0;
}

// OG 0x004b0dc0
cSoundListener *cPS2SoundInterface::FindListener(void *object)
{
    for (int i = 0; i < 8; i++) {
        cSoundListener *listener = &m_listeners[i];
        if (listener->m_inUse && listener->m_object == object)
            return listener;
    }
    return 0;
}

// The place of the listener nearest to `position`. (OG 0x004b0df0)
void cPS2SoundInterface::GetNearestListenerPosition(const Vector *position, Vector *result)
{
    Vector nearest;
    float nearestDistance = 900001000.0f;
    for (int i = 0; i < 8; i++) {
        cSoundListener *listener = &m_listeners[i];
        Vector offset = *position;
        if (listener->m_inUse && listener->m_paused == 0 && listener->m_object) {
            Vector place;
            ObjectGetPositionVector(listener->m_object, &place);
            offset.x -= place.x;
            offset.y -= place.y;
            offset.z -= place.z;
            float distance = offset.GetLengthSquared();
            if (distance < nearestDistance) {
                nearest = place;
                nearestDistance = distance;
            }
        }
    }
    *result = nearest;
}

// OG 0x004b0ed0
void cPS2SoundInterface::GetNearestListener(const Vector *position, cSoundListener **result)
{
    float nearestDistance = 1.0e9f;
    for (int i = 0; i < 8; i++) {
        cSoundListener *listener = &m_listeners[i];
        Vector offset = *position;
        if (listener->m_inUse && listener->m_paused == 0 && listener->m_object) {
            Vector place;
            ObjectGetPositionVector(listener->m_object, &place);
            offset.x -= place.x;
            offset.y -= place.y;
            offset.z -= place.z;
            float distance = offset.GetLengthSquared();
            if (distance < nearestDistance) {
                nearestDistance = distance;
                *result = listener;
            }
        }
    }
}

// OG 0x004b0f90
int cPS2SoundInterface::HasListeners()
{
    return m_numListeners > 0;
}

// OG 0x004b0fa0
cSoundListener::cSoundListener()
{
    Reset();
}

// OG 0x004b0fc0
void cSoundListener::Reset()
{
    m_inUse = 0;
    m_paused = 0;
    m_name = "";
    m_object = 0;
    m_reverb = 0;
    m_volLeft = 0.0f;
    m_volRight = 0.0f;
}

// OG 0x004b1000
cSoundListener::~cSoundListener()
{
    Release();
}

// OG 0x004b1010
void cSoundListener::Release()
{
    Reset();
}

// Gives up everything that needs the sound card, so another program can have it. (OG 0x004b1020)
void cPS2SoundInterface::Suspend()
{
    if (m_suspended == 0 && m_noOutput == 0) {
#ifdef LR2_DIRECTX
        if (m_commentaryOpen && m_commentary)
            m_commentary->ReleasePlaybackBuffer();
        if (m_useStreamingMusic && m_music)
            m_music->ReleasePlaybackBuffer();
#else
        gMusicPlayer.Stop();
#endif

        int i;
        for (i = 0; i < 0x200; i++) {
            cPS2SoundEffect *effect = &m_effects[i];
            if (effect->m_inUse)
                gpSoundOutput->ReleaseEffect(effect);
        }
        for (i = 0; i < 0x100; i++) {
            cSoundSample *sample = &m_samples[i];
            if (sample->m_inUse)
                gpSoundOutput->ReleaseBuffer(&sample->m_buffer);
        }

        // Nothing may be left.
        for (i = 0; i < 0x200; i++) {
            cPS2SoundEffect *effect = &m_effects[i];
            if (effect->m_buffer)
                MyPrintf("Monkeys on fire: %s", effect->m_ownerName.d);
        }
        for (i = 0; i < 0x100; i++) {
            cSoundSample *sample = &m_samples[i];
            if (sample->m_buffer)
                MyPrintf("Monkeys exploding: %s %p", sample->m_fileName.name, (void *)sample->m_buffer);
        }

        cMemorySystem::GetMemorySys()->engineShutdown = 1;
        if (gpSoundOutput) {
            delete gpSoundOutput;
            gpSoundOutput = 0;
        }
        cMemorySystem::GetMemorySys()->engineShutdown = 0;
        m_suspended = 1;
    }
}

// Makes the output again and gives every sample and effect a new buffer. (OG 0x004b1150)
void cPS2SoundInterface::Restore()
{
    CreateOutput();

    if (m_noOutput == 0) {
        int i;
        for (i = 0; i < 0x100; i++) {
            cSoundSample *sample = &m_samples[i];
            if (sample->m_inUse) {
                sample->Load(sample->m_fileName);
                sample->m_buffer = gpSoundOutput->CreateBuffer(sample->m_data, sample->m_dataSize);
                sample->FreeData();
            }
        }
        for (i = 0; i < 0x200; i++) {
            cPS2SoundEffect *effect = &m_effects[i];
            if (effect->m_sample)
                effect->m_buffer = gpSoundOutput->DuplicateBuffer(effect->m_sample->m_buffer);
            if (effect->m_paused)
                effect->StartSound();
        }
#ifdef LR2_DIRECTX
        if (m_commentaryOpen && m_commentary)
            m_commentary->CreatePlaybackBuffer(gpSoundOutput->m_device, 22050, 1);
        if (m_useStreamingMusic && m_music)
            m_music->CreatePlaybackBuffer(gpSoundOutput->m_device, 22050, 2);
#endif
        m_suspended = 0;
    }
}

// OG 0x004b13d0
int cPS2SoundInterface::IsSuspended()
{
    return m_suspended;
}
