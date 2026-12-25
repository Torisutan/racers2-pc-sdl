#ifndef LR2_SPOTLIGHTLINKER_H
#define LR2_SPOTLIGHTLINKER_H

// SpotLightLinker.cpp — cSpotLightLinker game object + its object-registry factory.
// cObject-derived (grand-base cObject, size 0x58); object size 0x8c.
//
// t1295: SPLIT OUT OF include/ReverbArea.h. t540 proved these classes belong to the
// SpotLightLinker.cpp compiland and corrected every NAME, but left the declarations in
// ReverbArea.h and the definitions in src/reverb/ReverbArea.cpp [renamed-from] — for 755 ticks the
// ledger's `owner` said SpotLightLinker.cpp while its `src` said ReverbArea.cpp [renamed-from]
// (that file is cReverbArea.cpp from t1296).
// A correction that renames without refiling leaves every join pointing at the old answer.
//
// WHY THESE CLASSES ARE cSpotLightLinker AND NOT cReverbArea (t540, preserved verbatim in
// substance because it is the evidence, not commentary):
//
// DECIDED BY THE VTABLE, ON TWO ANCHOR SLOTS. The ctor at 0x00501b40 installs 0x005374a8:
//     +0x10  0x00501ba0  cSpotLightLinker::InitialiseObject()   (rowed, PS2 0x333eb0)
//     +0x18  0x00501c40  cSpotLightLinker::UpdateObject(float)  (rowed, PS2 0x333fb0)
// Both are already-rowed cSpotLightLinker methods carrying attested ps2_addrs, so the table is
// cSpotLightLinker's and the object it constructs is a cSpotLightLinker. The real cReverbArea
// vtable is a DIFFERENT table, 0x00531188, installed by the ctor at 0x0043ce00.
//
// CORROBORATION: the factory at 0x00501d80 allocates 0x8c and calls THIS ctor directly
// (`push 0x8c` / `call 0x004a4190` / `mov ecx,eax` / `call 0x00501b40` / `ret 8`), and 0x8c is
// exactly the extent this ctor fills (its highest store is +0x88). Link order agrees: these two
// bodies bracket the three rowed cSpotLightLinker methods at 0x00501ba0..0x00501c70, while every
// cReverbArea.cpp body lives ~0xc4000 away at 0x0043d260..0x0043dd20. ⭐ THAT ~0xc4000 SEPARATION
// WAS VISIBLE THE WHOLE TIME and is the cheapest tell that these two rows were misfiled.
//
// WHY THE OLD ATTRIBUTION LOOKED SAFE, AND WHY IT WAS NOT: it rested on "the ctor registers the
// object into a global list @0x00553888, behaviour unique to cReverbArea". That premise was never
// checked against the rival — the TRUE cReverbArea ctor (0x0043ce00) registers into a DIFFERENT
// global (0x005544bc, the manager's area array). A behaviour asserted unique without reading the
// other candidate's body is not a discriminator. Object SIZE could not decide it either: both
// classes are 0x8c, which the old comment itself flagged as a collision.
//
// PARAMETER TYPE IS THE ORACLE'S: LR2.MAP carries `__ct__16cSpotLightLinkerFP20sInitSpotLightLinker`
// — a POINTER. This was written as a reference until t540. Reference and pointer emit identical
// code, so the byte gate cannot see the difference, but they are DIFFERENT MANGLED SYMBOLS.

#include "Object.h"       // cObject spine base (0x58, polymorphic; ctor FUN_004a2e20)
#include "String24.h"     // String24 name buffer (ctor-from-const-char* = FUN_004a2130)
#include "ClassRegistration.h"   // cClassRegistration base of cRegisterSpotLightLinker

struct cSpline;
struct cSpotLight;
struct sInitSpotLightLinker;

struct cSpotLightLinker : cObject {
    String24 m_name;    // +0x58  (24 bytes; copied from the shared scratch name buffer @0x553888)
    // Names [inferred] from InitialiseObject 0x00501ba0, UpdateObject 0x00501c40 and FollowSpline.
    cSpline    *m_spline;       // +0x70  the parent object; path the light follows
    cSpotLight *m_light;        // +0x74  found by m_name
    float    m_length;          // +0x78  m_spline's length
    float    m_speed;           // +0x7c  distance per second
    float    m_distance;        // +0x80  where the light is along the spline
    float    m_startPercent;    // +0x84  InitialiseObject: m_distance = m_length * this * 0.01f
    unsigned int m_flags;       // +0x88  0x80 = nothing to move

    cSpotLightLinker(sInitSpotLightLinker *init);   // FUN_00501b40 (PS2 symbol is ADDRESS-LESS: inlined there)
    virtual void InitialiseObject();                // slot 4  0x00501ba0 (PS2 0x00333eb0; discovery SpotLightLinker.md)
    virtual int  UpdateObject(float dt);            // 0x00501c40 (PS2 0x00333fb0)
    void FollowSpline(cSpline *spline, cSpotLight *light, float dt);   // 0x00501c70 (PS2 0x00333ff0)
    virtual ~cSpotLightLinker() {}        // slot 0 of 0x005374a8 is the shared 0x004534e0
};

// sInitSpotLightLinker — spawn descriptor. InitialiseObject copies the light's name from +0x34. Names [inferred].
struct sInitSpotLightLinker : sInitCObject {
    String24 lightName;     // +0x34
    float    speed;         // +0x4c -> m_speed
    float    startPercent;  // +0x50 -> m_startPercent
};

struct cRegisterSpotLightLinker : cClassRegistration {   // vtable 0x005374f8
    cRegisterSpotLightLinker();                       // 0x00501d60 registers "cSpotLightLinker"
    void *MakeGameObj(int version, void *initData);   // 0x501d80 (PS2 0x334170) new(0x8c) + the ctor above
};

// Registration pointer(s) the engine/game link pass calls GetVersionNum (vtable slot 2) through.
// NAMES ATTESTED: LR2.MAP .sdata pRegisterX; PC slot value read from the image = &gRegisterX.
extern cClassRegistration *pRegisterSpotLightLinker;   // 0x0054ba8c  (SpotLightLinker.cpp)

#endif // LR2_SPOTLIGHTLINKER_H
