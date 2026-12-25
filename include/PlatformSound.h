#ifndef LR2_PLATFORMSOUND_H
#define LR2_PLATFORMSOUND_H

// The sound card. Port only; implemented in src/platform/sdl/Sound.cpp. Both functions are for the main thread.

// Has to write the next `frames` frames, 16 bits for each channel. It is called in a thread of its own that must not be kept waiting,
// so it should neither read files nor wait for other threads for long.
typedef void (*PlatformSoundSource)(void *data, short *out, int frames);

// Plays what the source gives, on the system's usual device, also if the user chooses another one later. 0 = there is no sound card.
int  PlatformStartSound(PlatformSoundSource source, void *data, int frequency, int channels);
void PlatformStopSound();       // the source is not called any more once this returns. Allowed if nothing was started

#endif // LR2_PLATFORMSOUND_H
