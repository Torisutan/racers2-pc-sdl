// Sound Engine.cpp -- cSoundEffect, ONE playing/playable sound handle as the sound system hands it out.
// PS2 class name ATTESTED: LR2.MAP:22115 `0039D480 00000048 .vtables cSoundEffect::__vt (Sound Engine.cpp)`.
// The PC object is reached only through its vtable here; NO data member is modelled (none is read by any
// reconstructed body). Unified 30.11.2026 from four TU-local views in src/car/LegoCar.cpp that all
// described the same object: sCarSoundSlots (slot 14), cBrickSoundObj (slot 13), sPitFixView (slot 13)
// and cCarSoundObjVT (slots 2/6/7/14) -- every receiver is a cLegoCar::soundObjects[] entry, the handle
// cSoundInterface slot 17 (+0x44) returns.
//
// The concrete PAL cPS2SoundEffect table at 0x0039d430 names the virtuals used
// by StartCollSFX: SetVol +0x20, SetPosition +0x28 and StartSound +0x3c.
// PAL's two table header words account for the difference from the PC offsets.
// Every slot but the destructor is pure: the PC vtable 0x00535b8c holds _purecall in slots 1..15.

#ifndef LR2_SOUNDEFFECT_H
#define LR2_SOUNDEFFECT_H

// SLOT ORDER ATTESTED (07.12.2026) by the PAL cPS2SoundEffect vtable 0x0039d430 (two header words, then):
//   0 ~dtor 1 SetPriority(Ui) 2 SetFlags(Ui) 3 SetOffTimes(ff) 4 SetOnTimes(ff) 5 SetFadeTimes(ff)
//   6 SetVol(ff) 7 SetPitch(f) 8 SetPosition(fff) 9 SetVelocity(fff) 10 SetDirection(fff)
//   11 SetObjectDistances(ff) 12 GetSoundIndex() 13 StartSound() 14 StopSound() 15 AllowReverb(i)
// The PC offsets used by every caller agree index-for-index (slot names applied 07.12.2026, user-approved).
struct cSoundEffect {
    virtual ~cSoundEffect() {}
    virtual void SetPriority(unsigned int priority) = 0;
    virtual void SetFlags(unsigned int flags) = 0;  // slot  2 (+0x08)  0x5C0/0x580/0x1C0/0x180 at init
    virtual void SetOffTimes(float a, float b) = 0; virtual void SetOnTimes(float a, float b) = 0;
    virtual void SetFadeTimes(float a, float b) = 0;
    virtual void SetVol(float left, float right) = 0;  // slot 6 (+0x18)
    virtual void SetPitch(float pitch) = 0;       // slot  7 (+0x1c)  0 or 1.0f at init
    virtual void SetPosition(float x, float y, float z) = 0;  // slot 8 (+0x20)
    virtual void SetVelocity(float x, float y, float z) = 0;  // slot 9 (+0x24)
    virtual void SetDirection(float x, float y, float z) = 0; // slot 10 (+0x28)
    virtual void SetObjectDistances(float a, float b) = 0;    // slot 11 (+0x2c)
    virtual int  GetSoundIndex() = 0;                         // slot 12 (+0x30)
    virtual void StartSound() = 0;               // slot 13 (+0x34)
    virtual void StopSound() = 0;                // slot 14 (+0x38)
    virtual void AllowReverb(int allow) = 0;     // slot 15 (+0x3c)
};

#endif // LR2_SOUNDEFFECT_H
