#ifndef LR2_SOUND3D_H
#define LR2_SOUND3D_H

// How a sound at some place is heard, for the output "3D". Port only. It does what DirectSound does with the settings of the original
// (DS3DALG_NO_VIRTUALIZATION, Doppler factor 0.75), found by measuring: the numbers are in tools/soundtest.
#include "Maths.h"

struct sSoundPlace {
    Vector position, velocity;
};
struct sSoundListener3D : sSoundPlace {
    Vector front, up;           // of length 1, at a right angle
};
struct sHeardSound {
    int volume, pan;            // for cSoundVoice::SetSpace, hundredths of a decibel
    int pitch;                  // 65536 = unchanged
};
// Full volume up to minDistance, then half of it for twice the distance, no further change from maxDistance on. As in DirectSound,
// distances that are not above 0 become 1 and "very far".
sHeardSound HearSound(const sSoundPlace &sound, const sSoundListener3D &listener, float minDistance, float maxDistance);

#endif // LR2_SOUND3D_H
