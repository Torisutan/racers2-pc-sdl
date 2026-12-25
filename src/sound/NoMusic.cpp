// NoMusic.cpp -- music and commentary for builds without DirectSound: none until docs/ROADMAP.md, step 7, gets there. Port only.
#include "SoundEngine.h"

void cPS2SoundInterface::StopMusic() {}
void cPS2SoundInterface::CdSetStreamingMusic(const sFileName & /*file*/, int /*loop*/) {}
void cPS2SoundInterface::CdPlayTrack(int /*track*/) {}
void cPS2SoundInterface::CdStopTrack() {}
void cPS2SoundInterface::CdPauseTrack(int /*pause*/) {}
void cPS2SoundInterface::CdSetVol(float left, float /*right*/) { m_musicVolume = left; }
void cPS2SoundInterface::CdGetVol(float &left, float &right) { left = right = m_musicVolume; }

// Nothing in the game starts these.
int  cPS2SoundInterface::PlayNextCommentary() { return 0; }
void cPS2SoundInterface::StreamingSFXInit(char * /*name*/, int /*a*/, int /*b*/) {}
void cPS2SoundInterface::StreamingSFXVol(float /*volume*/) {}
void cPS2SoundInterface::StreamingSFXPlay(int /*offset*/, int /*size*/) {}
void cPS2SoundInterface::StreamingSFXStop(int /*all*/) {}
void cPS2SoundInterface::StreamingSFXShutDown() {}
void cPS2SoundInterface::MediaStreamInit(void * /*format*/) {}
void cPS2SoundInterface::MediaStreamShutdown() {}
void cPS2SoundInterface::MediaStreamSample(unsigned char * /*samples*/, int /*size*/, int /*b*/) {}
