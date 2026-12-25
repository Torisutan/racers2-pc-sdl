#ifndef LR2_CFLARE_H
#define LR2_CFLARE_H
#include "LayoutCheck.h"

#include "Object.h"   // cObject spine -- the real base teardown (cObject::ShutDownObject 0x004a2fe0)

// cFlare.cpp — cFlare (a lens-flare game object, cObject-derived; PC vtable 0x00531054, object size 0x5c;
// active-flare handle @+0x58, -1 == none). Made by cRegisterFlare::MakeGameObj. PS2 twin cFlare.cpp. Backend base.

// ShutDownObject reaches the effects-manager singleton (@0x0055449c); its cEffectFlares sub-object (@+0x84)
// stops the active flare via StopFlare(handle). Declared-only views (reloc-masked).
#include "Maths.h"   // Vector -- sInitFlare's leading position

// sInitFlare (0x1c) and cEffectFlares now live in include/FlareFX.h. UNIFIED 2026-10-16 (queue
// spine-unify-sinitflare): the two duplicate sInitFlare definitions are now ONE 0x1c definition whose
// layout is proven by two exact frame tilings -- 0x0043c650 (sub esp,1ch, the temp fills it exactly)
// and 0x0043c7a0 (sub esp,28h = 1ch temp + 3 dwords); consumers read only +0x00..+0x18 (PC 0x00477170,
// PS2 twin 0x32F660). See docs/evidence/_audit/spine-dup-unification-2026-10-15.md. This TU builds an
// sInitFlare and calls cEffectFlares::StartFlare/StopFlare through cEffectsManager::flares, so it includes the
// header for the complete types. The invented cFlareEffect view is gone; cEffectsManager::flares is the
// attested cEffectFlares sub-object of cEffectsManager at +0x84.
#include "FlareFX.h"

#include "EffectsManager.h"   // g_effectsManager @0x0055449c (cEffectsManager*)

#include "InitCObject.h"   // sInitCObject -- the spawn descriptors below extend it

// The spawn descriptors the two flare objects read through cObject::m_objInit (+0x44). Field offsets are the
// ones the InitialiseObject bodies read; names [inferred] from how the fields are used.
struct sInitFlareObj : sInitCObject {
    Vector        pos;      // +0x34  flare position
    float         size;     // +0x40
    unsigned char col[4];   // +0x44  stored channel-swapped into sInitFlare::col (see cFlare.cpp)
    int           type;     // +0x48  flare texture index
};
struct sInitFlareCircle : sInitCObject {
    Vector        centre;   // +0x34  ring centre (y copied straight, x/z offset by radius*cos/sin)
    float         radius;   // +0x40
    int           count;    // +0x44  flares on the ring (scaled down on low detail)
    float         size;     // +0x48
    unsigned char col[4];   // +0x4c
    int           type;     // +0x50
};
LR2_CHECK(sizeof(sInitFlareObj) == 0x4c);
LR2_CHECK(sizeof(sInitFlareCircle) == 0x54);

struct cFlare : cObject {
    // Inline (no PC/PS2 body of its own): both MakeGameObj twins inline it -- base cObject(eObjType 9),
    // m_handle = -1, and the compiler's cFlare vptr store (PS2 0x35bb20; PC 0x0043c600).
    cFlare(sInitCObject *init) : cObject(9, init, 0), m_handle(-1) {}

    // 0x0043c650 (slot 4; PS2 InitialiseObject__6cFlareFv 0x35bc20) -- if no flare is active yet
    // (@+0x58 == -1), build an sInitFlare from the descriptor at @+0x44 and start one; then the base init.
    void InitialiseObject();
    void ShutDownObject();       // 0x0043c6e0 (slot 7) base + stop the active flare (if the effect exists) + reset handle

    int m_handle;                // +0x58  active cEffectFlares handle, -1 = none (MakeGameObj seeds -1)
};
LR2_CHECK(sizeof(cFlare) == 0x5c);

// cFlareCircle — sibling in cFlare.cpp (PC vtable 0x005310b4, object size 0x25c); holds a handle ARRAY @+0x5c
// (count @+0x58). ShutDownObject stops every active flare in the array.
struct cFlareCircle : cObject {
    // Inline like cFlare's: both MakeGameObj twins expand it. The loop is PS2 0x35ba68.
    cFlareCircle(sInitCObject *init) : cObject(9, init, 0)
    {
        for (int i = 0; i < 0x80; i++)
            m_handles[i] = -1;
    }

    void ShutDownObject();       // 0x0043c8d0 (slot 7) base + stop each flare in the @+0x5c array + reset handles
    void InitialiseObject();     // 0x0043c7a0 (slot 4) place the ring of flares (PS2 0x35b860)

    int m_count;                 // +0x58  flares actually started (descriptor count, detail-scaled)
    int m_handles[0x80];         // +0x5c  handles, -1 = none (MakeGameObj fills 0x80 dwords: rep stosd)
};
LR2_CHECK(sizeof(cFlareCircle) == 0x25c);

// Registration pointer(s) the engine/game link pass calls GetVersionNum (vtable slot 2) through.
// NAMES ATTESTED: LR2.MAP .sdata pRegisterX; PC slot value read from the image = &gRegisterX.
struct cClassRegistration;
extern cClassRegistration *pRegisterFlare;   // 0x0054220c  (cFlare.cpp)
extern cClassRegistration *pRegisterFlareCircle;   // 0x00542210  (cFlare.cpp)

// Compiler-emitted vtables: address claims only (reloc_target_check); no code reads them.
extern int cRegisterFlare_vt;        // 0x00531044
extern int cRegisterFlareCircle_vt;  // 0x005310a4 -- slots NOT read
extern int cFlareCircle_vt;          // 0x005310b4 -- cFlareCircle's own vtable; slots NOT read

#endif // LR2_CFLARE_H
