// NoSound.cpp -- the sound system without sound: for builds without DirectSound, until step 7 of docs/ROADMAP.md. The game uses its
// sounds without asking whether it got one, so there is one that does nothing. Port only.
#include "SoundEffect.h"
#include "SoundInterface.h"

struct cNoSoundEffect : cSoundEffect {
    void SetPriority(unsigned int) override {}
    void SetFlags(unsigned int) override {}
    void SetOffTimes(float, float) override {}
    void SetOnTimes(float, float) override {}
    void SetFadeTimes(float, float) override {}
    void SetVol(float, float) override {}
    void SetPitch(float) override {}
    void SetPosition(float, float, float) override {}
    void SetVelocity(float, float, float) override {}
    void SetDirection(float, float, float) override {}
    void SetObjectDistances(float, float) override {}
    int  GetSoundIndex() override { return 0; }
    void StartSound() override {}
    void StopSound() override {}
    void AllowReverb(int) override {}
};

struct cNoSound : cSoundInterface {
    cNoSoundEffect m_effect;
    float m_volume[2];
    float m_musicVolume[2];

    cNoSound() : m_volume{ 1.0f, 1.0f }, m_musicVolume{ 0.0f, 0.0f } {}
    void GetQuality(SoundQuality &quality) override { quality = (SoundQuality)3; }      // 3 = no sound
    void SetQuality(SoundQuality) override {}
    void CreateSoundSample() override {}
    void UpdateSoundSystem(int) override {}
    void MasterSetVolume(float left, float right) override { m_volume[0] = left; m_volume[1] = right; }
    void MasterGetVolume(float &left, float &right) override { left = m_volume[0]; right = m_volume[1]; }
    void MasterSetReverb(float, float) override {}
    void MasterPauseSounds(int) override {}
    void MasterStopSounds(float, int) override {}
    void SfxAddSound(sInitSoundEffect *, void *, unsigned int) override {}
    void UpLoadAllSounds() override {}
    void SfxRemoveSound(cSoundEffect *) override {}
    void SfxRemoveAllFromObj(void *) override {}
    cSoundEffect *SfxGetSound(void *owner, String24 *) override { return owner ? &m_effect : 0; }
    int  GetSoundStatus(int) override { return 0; }
    void SetCacheSizes(unsigned int, unsigned int, unsigned int) override {}
    void FlushCache(unsigned int) override {}
    void SetFileRootPath(const char *) override {}
    void CdSetStreamingMusic(const sFileName &, int) override {}
    void CdPlayTrack(int) override {}
    void CdStopTrack() override {}
    void CdPauseTrack(int) override {}
    void CdSetVol(float left, float right) override { m_musicVolume[0] = left; m_musicVolume[1] = right; }
    void CdGetVol(float &left, float &right) override { left = m_musicVolume[0]; right = m_musicVolume[1]; }
    void ListenerAdd(const String24 *, void *) override {}
    void ListenerRemove(void *) override {}
    void ListenerPause(void *, int) override {}
    void ListenerReverb(void *, int) override {}
    void ListenerVol(void *, float, float) override {}
    void StreamingSFXInit(char *, int, int) override {}
    void StreamingSFXVol(float) override {}
    void StreamingSFXPlay(int, int) override {}
    void StreamingSFXStop(int) override {}
    void StreamingSFXShutDown() override {}
    void MediaStreamInit(void *) override {}
    void MediaStreamShutdown() override {}
    void MediaStreamSample(unsigned char *, int, int) override {}
};

cSoundInterface *cSoundInterface::GetSoundSystem(int /*quality*/)
{
    static cNoSound sound;
    return &sound;
}

void ShutdownSoundSystem() {}
