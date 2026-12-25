// Sound.cpp -- PlatformSound.h with SDL3. Port only.
#include "PlatformSound.h"
#include <SDL3/SDL.h>

static SDL_AudioStream    *sStream;
static PlatformSoundSource sSource;
static void               *sData;
static int                 sChannels;

// SDL wants at least `needed` more bytes. It converts them to what the device can play.
static void SDLCALL FillStream(void * /*unused*/, SDL_AudioStream *stream, int needed, int /*total*/)
{
    short     buffer[1024];
    const int frameSize = sChannels * (int)sizeof(short);
    while (needed > 0) {
        const int most = (int)sizeof(buffer) / frameSize;
        const int frames = SDL_min((needed + frameSize - 1) / frameSize, most);
        sSource(sData, buffer, frames);
        if (!SDL_PutAudioStreamData(stream, buffer, frames * frameSize))
            return;
        needed -= frames * frameSize;
    }
}

int PlatformStartSound(PlatformSoundSource source, void *data, int frequency, int channels)
{
    if (sStream || channels < 1 || channels > 8 || !SDL_InitSubSystem(SDL_INIT_AUDIO))
        return 0;
    sSource = source;
    sData = data;
    sChannels = channels;
    const SDL_AudioSpec format = { SDL_AUDIO_S16, channels, frequency };
    sStream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &format, FillStream, 0);
    if (sStream && SDL_ResumeAudioStreamDevice(sStream))
        return 1;
    SDL_DestroyAudioStream(sStream);
    sStream = 0;
    SDL_QuitSubSystem(SDL_INIT_AUDIO);
    return 0;
}

void PlatformStopSound()
{
    if (sStream == 0)
        return;
    SDL_DestroyAudioStream(sStream);        // closes the device as well and waits for its thread
    sStream = 0;
    SDL_QuitSubSystem(SDL_INIT_AUDIO);
}
