// cSound.cpp -- cRegisterSound, the object-registry factory for "Sound" level records.
//
// OWNER ORACLE-ATTESTED: LR2.MAP carries MakeGameObj__14cRegisterSoundFiPv (PS2 0x00349c90) and
// pRegisterSound in `cSound.cpp`. PC span of the compiland's code: 0x004ff930..0x004ff967 (MakeGameObj only;
// the registry object pRegisterSound 0x0054b9cc is declared in include/cSound.h).

#include "ClassRegistration.h"   // cClassRegistration (MakeGameObj is its slot 1)
#include "Object.h"              // sInitCObject: the common 0x34-byte record header
#include "InitSoundEffect.h"     // sInitSoundEffect: the sound description that follows it
#include "SoundInterface.h"      // cSoundInterface::GetSoundSystem / SfxAddSound
#include "cSound.h"
#include "MathsConstants.h"

#include <string.h>
#pragma intrinsic(strlen)

// The level-file record of a "Sound" object: the cObject header, then the sound description the PS2 hands to
// SfxAddSound at +0x34. [inferred] type and field names.
struct sInitSound : sInitCObject {
    sInitSoundEffect sound;   // +0x34
};

struct cRegisterSound : cClassRegistration {
    cRegisterSound();                                 // 0x004ff910  the file-scope initializer
    void *MakeGameObj(int version, void *initData);   // 0x004ff930 (PS2 0x00349c90)
};

// cRegisterSound::cRegisterSound()  (OG 0x004ff910, 0x1a bytes) -- the 0x1a registration idiom for "Sound".
inline cRegisterSound::cRegisterSound()
    : cClassRegistration((char *)"Sound")
{
}

cRegisterSound gRegisterSound;   // 0x006f9ae0 LR2.MAP name (owner ruling 21.12)
cClassRegistration *pRegisterSound = &gRegisterSound;   // 0x0054b9cc

// cRegisterSound::MakeGameObj(int,void*)  (OG 0x004ff930, 0x37 bytes; PS2 0x00349c90) -- a sound record
// creates no object: if it names a sound, register it with the sound system (no owner, flags 1); the
// non-null token 1 tells the loader it was handled (same shape as cRegisterGeyser/cRegisterFireWork).
void *cRegisterSound::MakeGameObj(int version, void *initData)
{
    sInitSound *init = (sInitSound *)initData;
    if (strlen(init->sound.m_objName.d))
        cSoundInterface::GetSoundSystem(1)->SfxAddSound(&init->sound, 0, 1);
    return (void *)1;
}
