// SpotLightLinker.cpp — cSpotLightLinker game object (ctor) + object-registry factory.
// PS2 twin SpotLightLinker.cpp. Backend base.
//
// t1295: these two definitions MOVED HERE from src/reverb/ReverbArea.cpp [renamed-from].
// t540 proved by vtable that they are cSpotLightLinker, not cReverbArea, and corrected every
// name — but left them in the reverb TU. The ledger's `owner` has read SpotLightLinker.cpp
// ever since while its `src` read ReverbArea.cpp [renamed-from] (that file is cReverbArea.cpp
// from t1296). See include/SpotLightLinker.h for the full t540 evidence; it is not repeated here.
//
// The oracle's SpotLightLinker.cpp carries 13 symbols; the dtor 0x00334110 is unrowed on the PC side.

#include "SpotLightLinker.h"
#include "Lighting.h"   // cSpotLight
#include "Spline.h"     // cSpline
#include "MathsConstants.h"
#include "ReverbArea.h"   // cObject::GetcObject 0x004a37f0 (the one shared declaration)

extern void *operator new(unsigned int size);                  // engine op-new wrapper (OG 0x004a4190)
inline void *operator new(unsigned int, void *p) { return p; } // placement new

// cSpotLightLinker::cSpotLightLinker(sInitSpotLightLinker*)  (OG FUN_00501b40, 0x59 bytes)
// cObject base ctor (type tag 9), copy the staged default name into the String24 name field, then
// seed two dwords out of the init descriptor (the other two of the four-dword block are zeroed).
//
// **BYTE-IDENTICAL 2026-08-14 (tick 20u). THE "FLOOR" ONCE RECORDED HERE WAS WRONG ON BOTH COUNTS**
// (it claimed ~70.6% skel / 85.7% CF from the base ctor's by-value eObjType(9) argument):
//   1. the eObjType-byval argument stopped being a floor when eObjType got a declared-only copy
//      ctor (tick 20d), and the score was already 88.5% before that tick — 70.6% was stale;
//   2. the remaining store ordering WAS source-steerable: the four field stores belong in the
//      MEM-INITIALIZER LIST, not the body, which is the whole of the residual (20r's rule).
// **20u: ALL FOUR FIELD STORES MOVED FROM THE BODY INTO THE MEM-INITIALIZER LIST.** The OG runs
// `call <cObject ctor>; call <name ctor @+0x58>; mov [esi+0x80],0; mov [esi+0x7c],eax;
// mov [esi+0x84],ecx; mov [esi+0x88],0; mov [esi],0x5374a8` — every field store precedes the vptr
// store, which is the init-list position (20r's rule; 20t was the second confirmation).
cSpotLightLinker::cSpotLightLinker(sInitSpotLightLinker *init)
    : cObject(9, init, 0),
      m_name(""),
      m_speed(init->speed),
      m_distance(0),
      m_startPercent(init->startPercent),
      m_flags(0)
{
}

// cSpotLightLinker::InitialiseObject()  (OG 0x00501ba0, 0x96 bytes; PS2 0x00333eb0)
// Take the light's name from the spawn descriptor. The default (scratch) name means no light: flag 0x80 and
// UpdateObject does nothing. Otherwise find the light, follow the parent spline from startPercent of its length.
// The length is read through cSpline::GetLength() (header inline): the OG keeps the epilogue pops after the
// fst of m_length, which a direct member read does not give (owner ruling 21.12, item 12).
void cSpotLightLinker::InitialiseObject()
{
    cObject::InitialiseObject();
    m_name = ((sInitSpotLightLinker *)m_objInit)->lightName;
    String24 noLight("");
    if (m_name == noLight) {
        m_flags |= 0x80;
        return;
    }
    m_light = (cSpotLight *)cObject::GetcObject(m_name, 1, 0);
    m_spline = (cSpline *)m_objParent;
    m_length = m_spline->GetLength();
    m_distance = m_length * m_startPercent * 0.01f;
}

// cSpotLightLinker::UpdateObject(float)  (OG 0x00501c40, 0x28 bytes; PS2 0x00333fb0)
int cSpotLightLinker::UpdateObject(float dt)
{
    if (m_flags & 0x80)
        return 0;
    FollowSpline(m_spline, m_light, dt);
    return 1;
}

// cSpotLightLinker::FollowSpline(cSpline *, cSpotLight *, float)  (PC 0x00501c70, PAL 0x00333ff0) -- move along the
// spline, wrapping at both ends, and point the light at the new place.
void cSpotLightLinker::FollowSpline(cSpline *spline, cSpotLight *light, float dt)
{
    float distance = dt * m_speed + m_distance;
    if (distance >= m_length)
        distance -= m_length;
    else if (distance < 0.0f)
        distance += m_length;

    Vector dir;
    int section;
    spline->GetPointAtDistance(dir, distance, section);
    m_distance = distance;
    const Vector &pos = m_light->m_position;   // operator-= is declared out of line, so spelled out
    dir.x -= pos.x;
    dir.y -= pos.y;
    dir.z -= pos.z;
    if (dir.z * dir.z + dir.y * dir.y + dir.x * dir.x > 0.0f) {
        dir.Normalise();
        m_light->SetDirection(dir);
        m_light->SetLightInfo();
    }
}

// cRegisterSpotLightLinker::cRegisterSpotLightLinker()  (OG 0x00501d60) -- puts the class in the registry.
inline cRegisterSpotLightLinker::cRegisterSpotLightLinker()
    : cClassRegistration((char *)"cSpotLightLinker")
{
}

cRegisterSpotLightLinker RegisterSpotLightLinker;   // 0x006f9bc8  (NAME ATTESTED: LR2.MAP global RegisterSpotLightLinker; sib #39903)
cClassRegistration *pRegisterSpotLightLinker = &RegisterSpotLightLinker;   // 0x0054ba8c

// cRegisterSpotLightLinker::MakeGameObj(int, void*)  (OG 0x00501d80, 0x25 bytes; PS2 0x00334170, 0xd0)
// -- allocate a cSpotLightLinker (0x8c) and construct it from the init data; null on alloc fail.
//
// The bytes settle the class without any behavioural argument --
// `push 0x8c` / `call 0x004a4190` / `test eax,eax` / `mov ecx,eax` / `call 0x00501b40` / `ret 8` --
// the ctor it calls IS 0x00501b40, whose vtable proves the class.
// The real cRegisterReverbArea::MakeGameObj (PS2 0x00357800) is the PC body at 0x0043ced0, which
// allocates 0x8c and calls the cReverbArea ctor at 0x0043ce00 instead.
void *cRegisterSpotLightLinker::MakeGameObj(int version, void *initData)
{
    return new cSpotLightLinker((sInitSpotLightLinker *)initData);
}
