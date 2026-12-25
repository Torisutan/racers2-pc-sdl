// MixerMusic.cpp -- the music of cPS2SoundInterface on the port's own player, for builds without DirectSound: CdMusic.cpp without the CD
// player. Commentary, which nothing in the game starts, does nothing. Port only.
#include "SoundEngine.h"
#include "DebugHandling.h"      // MyPrintf
#include <stdio.h>
#include <string.h>

cMusicPlayer gMusicPlayer;

void cPS2SoundInterface::StopMusic()
{
    CdStopTrack();
    gMusicPlayer.Shutdown();
}

void cPS2SoundInterface::CdSetStreamingMusic(const sFileName &file, int /*loop*/)
{
    if (m_noOutput == 0 && m_suspended == 0) {
        m_useStreamingMusic = 1;
        strcpy(m_musicPath, file.name);
    }
}

// The file of a track is m_musicPath, a dot and the track's number.
void cPS2SoundInterface::CdPlayTrack(int track)
{
    if (m_noOutput == 0 && m_suspended == 0 && m_useStreamingMusic) {
        char name[sizeof(m_musicPath) + 16];
        snprintf(name, sizeof(name), "%s.%d", m_musicPath, track);
        if (!gMusicPlayer.Play(name))
            MyPrintf("Cannot play %s", name);
    }
}

void cPS2SoundInterface::CdStopTrack()
{
    gMusicPlayer.Stop();
}

// As in the original this does nothing: MasterPauseSounds pauses the music.
void cPS2SoundInterface::CdPauseTrack(int /*pause*/) {}

// What CdGetVol gives back is not what was set, but stands for the same as in the original.
void cPS2SoundInterface::CdSetVol(float left, float /*right*/)
{
    if (m_noOutput == 0 && m_suspended == 0) {
        m_musicVolume = VolumeToPower(left);
        gMusicPlayer.SetVolume((int)((left * 4.0f - 4.0f) * 1000.0f));
    }
}

void cPS2SoundInterface::CdGetVol(float &left, float &right)
{
    left = right = m_musicVolume;
}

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
