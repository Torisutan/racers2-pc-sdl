// The window DirectSound works for (PC only, file name [inferred]). Its .obj is 0x004ee6b0..0x004ee6d5, between its
// own start-up code and that of StreamingSFX.cpp at 0x004ee6e0.
#include "PlatformWindow.h"
#include "SoundEngine.h"
#include "MathsConstants.h"

// Called by cSoundInterface::GetSoundSystem only. (OG 0x004ee6d0)
void *GetSoundWindow()
{
    return PlatformNativeWindow();
}
