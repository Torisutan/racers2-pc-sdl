// Collision SFX Holder.cpp

#include "CollisionSFXHolder.h"
#include "Maths.h"
#include "SoundEffect.h"
#include "SoundInterface.h"
#include "MathsConstants.h"
#include "MiniFigConstants.h"
#include "InitSoundEffect.h"
#include <stdio.h>
#include <iterator>      // std::size

// [inferred names] Named in the source: retail loads them from memory where a plain number is folded or stored directly.
const float g_five531118 = 5.0f;   // 0x00531118
const float g_forty53111c = 40.0f;   // 0x0053111c

// PC 0x0043c9d0 / PAL 0x00369670. Object type 9; no sounds until InitialiseObject.
cCollisionSFXManager::cCollisionSFXManager(sInitCObject *init)
    : cObject(9, init, 0), m_soundCount(0)
{
}

// cCollisionSFXManager::InitialiseObject()  (OG 0x0043ca10, 0x264 bytes; PS2 0x003696f0) -- load the impact sounds
// Col01 to Col14.
void cCollisionSFXManager::InitialiseObject()
{
    if (!m_State.flag23) {
        m_soundCount = 14;
        cSoundInterface *sound = cSoundInterface::GetSoundSystem(1);
        for (int i = 0; i < m_soundCount; i++) {
            char name[16] = "Colxx";
            char path[128];
            name[3] = (char)('0' + (i + 1) / 10);
            name[4] = (char)('0' + (i + 1) % 10);
            snprintf(path, std::size(path), "Game Data\\Sounds\\impacts\\%s.vag", name);
            sFileName fileName(path);
            String24 effectName(name);
            sInitSoundEffect effect(effectName, fileName, m_objName, 1);
            sound->SfxAddSound(&effect, this, 0);
            String24 soundName(name);
            m_sounds[i] = sound->SfxGetSound(this, &soundName);
            m_sounds[i]->SetVol(0.9f, 0.9f);
            m_sounds[i]->SetPitch(1.0f);
            m_sounds[i]->SetFlags(0x1c0);
        }
    }
    cObject::InitialiseObject();
}

// 0x0043cc80 / PAL 0x003699d0. TODO: the shared sound interface still
// declares PC slot 15 as StopSound(int). PAL identifies SfxRemoveSound(cSoundEffect*).
void cCollisionSFXManager::ShutDownObject()
{
    cObject::ShutDownObject();
    cSoundInterface *ss = cSoundInterface::GetSoundSystem(1);
    for (int i = m_soundCount - 1; i >= 0; i--)
        ss->SfxRemoveSound((cSoundEffect *)m_sounds[i]);   // TODO: slot 15 is SfxRemoveSound(cSoundEffect*) (PAL); int signature shared by ~50 callers
}

// cCollisionSFXManager::UpdateObject(float)  (vtable slot 6, folded at 0x004047a0)
int cCollisionSFXManager::UpdateObject(float)
{
    return 0;
}

// cCollisionSFXManager::CalculateImpactVolume(float)  (OG 0x0043cd30, 0x30 bytes; PS2 0x00369b50;
// LR2.MAP:2186 CalculateImpactVolume__20cCollisionSFXManagerFf) -- ramp an impact magnitude into 0..1.
// __thiscall with an UNUSED this (the body never touches ECX; `ret 4`). THE PC BUILD DOES NOT FOLD THE
// DIVISOR: 40.0f and 5.0f are loaded and FSUBs'd at runtime (PS2 folds to the literal 35.0 -- PC wins,
// so the source must NOT say / 35.0f). The only clamp is the FCOM / FNSTSW AX / TEST AH,0x41 / JNZ-skip
// over `fstp st0` + `fld 1.0f` -- exactly `if (t > 1.0f) t = 1.0f;`, with NO lower clamp.
// 0x00531118 / 0x0053111c are THIS COMPILAND'S OWN .rdata (its vtable starts at the very next dword,
// 0x00531120); values measured from the retail image. 0x0052f2d0 is the shared pooled 1.0f.

float cCollisionSFXManager::CalculateImpactVolume(float volume)
{
    float t = (volume - g_five531118) / (g_forty53111c - g_five531118);
    if (t > 1.0f)
        t = 1.0f;
    return t;
}

// 0x0043ccc0 / PAL 0x00369a60. Collision sound IDs start at one.
void cCollisionSFXManager::StartCollSFX(int id, Vector *at, float volume)
{
    if (id > 0 && id <= m_soundCount) {
        float impactVolume = CalculateImpactVolume(volume);
        if (impactVolume >= 0.001f) {
            --id;
            cSoundInterface::GetSoundSystem(1);
            m_sounds[id]->SetPosition(at->x, at->y, at->z);
            m_sounds[id]->SetVol(impactVolume, impactVolume);
            m_sounds[id]->StartSound();
        }
    }
}
