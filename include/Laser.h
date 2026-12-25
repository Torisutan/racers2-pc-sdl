#ifndef LR2_LASER_H
#define LR2_LASER_H
#include "LayoutCheck.h"

#include "Object.h"   // cObject spine -- the real base teardown (cObject::ShutDownObject 0x004a2fe0)

// Laser.cpp — cQuadRing (a ring of 8 textured quads used by the laser effect). PS2 oracle: Laser.cpp /
// cQuadRing (LR2.MAP). PC SetAlpha @0x004787b0. Found via tools/worklist.py, body-confirmed vs PS2 0x35c7c0.
// Layout: 8 quads @stride 0x70; each quad's 4 vertex-colour alpha bytes at +0x1f/+0x37/+0x4f/+0x67; a
// global alpha byte @+0x380. this-offset casts (no full layout).

// 03.12.2026: REAL LAYOUT, from the PS2 cQuadRing::cQuadRing() (8 records at 0x1c words, a 0x10-byte header
// then a 4-iteration inner loop at 6 words) and the PC cQuadRing::Build 0x00478890 (writes each vertex's
// pos +0, colour +0xc with alpha byte +0xf forced 0xff, u/v +0x10/+0x14). Type NAMES are ours [inferred];
// the colour type cBGRA is PS2-attested (Build(const cVectorRing&,const cVectorRing&,const cBGRA&)).
// The quad record itself is shared with cExplosionBlastRing: include/RenderQuad.h.
#include "RenderQuad.h"
typedef sRenderQuad sLaserQuad;

void PerpendicularVector(Vector &out, const Vector &v);   // 0x00478a70 (PS2 0x0035cb20)

// cVectorRing -- eight points round the beam (class PS2-attested, member name [inferred]).
struct cVectorRing {
    Vector m_points[8];
    void Build(const Vector &centre, const Vector &axis, float radius);   // 0x004789b0 (PS2 0x0035ca20)
};

struct cQuadRing {
    sLaserQuad    m_quads[8];         // +0x000
    unsigned char m_alpha;            // +0x380
    void Build(const cVectorRing &start, const cVectorRing &end, const cBGRA &colour);   // 0x00478890 (PS2 0x0035c860)
    void SetAlpha(unsigned char a);   // 0x004787b0
    // 0x004787e0 cQuadRing::Render() -- PS2 0x0035c7f0, body-matched t1078. The per-ring draw, called once per
    // ring by cLaserEffect::Render. Declared-only (reloc-masked at its only use). Its position immediately
    // after SetAlpha in the same cluster is what places it on cQuadRing.
    void Render();                    // 0x004787e0 (PS2 0x0035c7f0; ORACLE-NAMED t1078)
};
LR2_CHECK(sizeof(cQuadRing) == 0x384);   // cLaserEffect::Render stride

void operator delete(void *p);        // 0x004a41b0 (engine op delete, __cdecl)

#include "Waveforms.h"   // cWaveForm (the alpha curve @+0xa8) + sInitWaveForm (@+0x94)

// cLaserEffect — the laser beam effect object (Laser.cpp). 03.12.2026: REAL LAYOUT on the cObject spine,
// read off PS2 cLaserEffect::InitialiseObject 0x0035c020 (beam start/end/axis, colour, the waveform init
// block it hands cWaveForm::Factory, `new cQuadRing[+0xb0]` into +0xc0, +0xc4 = 0) and the PC bodies below.
// Size 0xc8 = cRegisterLaser::MakeGameObj's allocation.
#include "RGBA.h"   // cRGBA (the init block's colour, r,g,b,a order)

// sInitLaser -- the init block cRegisterLaser::MakeGameObj hands the ctor (type name LR2.MAP
// __ct__12cLaserEffectFP10sInitLaser). Layout read off the ctor in BOTH binaries (PS2 0x35bd40, PC 0x00478110):
// sInitCObject base (0x34), two Vectors, a dword copied to both +0x8c and the waveform type, a 4-byte colour
// whose bytes land r,g,b,a into the cBGRA (+0x50 -> +0x92, +0x51 -> +0x91, +0x52 -> +0x90, +0x53 -> +0x93),
// the four waveform parameters, the fade time (0 => no decay) and the four ring settings. Field names [inferred].
struct sInitLaser : sInitCObject {
    Vector m_start;          // +0x34  -> cLaserEffect::m_start
    Vector m_end;            // +0x40  -> cLaserEffect::m_end
    int    m_waveType;       // +0x4c  -> cLaserEffect::m_waveType and m_waveInit.type
    cRGBA  m_colour;         // +0x50  -> cLaserEffect::m_colour (channel by channel)
    float  m_waveParams[4];  // +0x54  -> m_waveInit.f04..f10
    float  m_fadeTime;       // +0x64  decay = 255 / (fadeTime * numRings), 0 = none
    int    m_numRings;       // +0x68
    float  m_ringRadius;     // +0x6c
    float  m_radius;         // +0x70
    float  m_twist;          // +0x74
};
LR2_CHECK(sizeof(sInitLaser) == 0x78);

struct cLaserEffect : cObject {
    // 0x00478110 (PS2 __ct__12cLaserEffectFP10sInitLaser @0x35bd40) -- eObjType(9) base ctor, then copy the
    // beam endpoints/colour/timing out of the init block, derive the direction (end - start) and Normalise
    // it, and precompute the fade step as 255.0 / (duration * +0xb0).
    cLaserEffect(sInitLaser *init);
    void InitialiseObject();     // 0x004782a0 (slot 4; PS2 0x0035c020)
    void ShutDownObject();       // 0x00478620 (slot 7): base teardown + scalar-delete sub @+0xa8 + delete +0xc0
    int  UpdateObject(float dt);  // 0x00478650 (PS2 0x35c5b0, vtable slot 6)
    void Render();                // 0x00478770 -- draw each of the +0xb0 rings in the +0xc0 array
    ~cLaserEffect();             // 0x00478290  11B: vptr = 0x00532fa8, tail-jmp ~cObject (virtual via cObject)
    void *ScalarDeletingDtor(char flags); // 0x00478270  ??_G scalar deleting dtor (vtable slot 0)

    char          _pad58[0x68 - 0x58];   // +0x58  (ctor-copied init fields no reconstructed body reads)
    Vector        m_start;               // +0x68  beam start
    Vector        m_end;                 // +0x74  beam end
    Vector        m_axis;                // +0x80  normalised (end - start), the ring axis
    int           m_waveType;            // +0x8c  ctor: init->m_waveType (also m_waveInit.type) [inferred]
    cBGRA         m_colour;              // +0x90  handed to cQuadRing::Build
    sInitWaveForm m_waveInit;            // +0x94  -> cWaveForm::Factory
    cWaveForm    *m_waveForm;            // +0xa8  alpha curve sampled by UpdateObject
    int           m_decay;               // +0xac  per-ring alpha decay (0 = uniform alpha)
    int           m_numRings;            // +0xb0
    float         m_ringRadius;          // +0xb4  thickness of the beam: cVectorRing::Build's float (0x0047855f) [inferred]
    float         m_radius;              // +0xb8  how far the twisted beam runs from its axis
    float         m_twist;               // +0xbc  total twist over the beam (x 2*PI / rings) [inferred]
    cQuadRing    *m_rings;               // +0xc0  new cQuadRing[m_numRings]
    float         m_time;                // +0xc4  effect clock
};
LR2_CHECK(sizeof(cLaserEffect) == 0xc8);

// cRegisterLaser -- the object-registry factory for cLaserEffect. **MOVED HERE 2026-08-01 FROM
// include/Lighting.h, WHERE IT WAS MIS-ATTRIBUTED AS `cRegisterLightSpot`.** LR2.MAP settles it three ways:
// `MakeGameObj__14cRegisterLaserFiPv (func,global) found in Laser.cpp` sits directly above
// `__ct__12cLaserEffectFP10sInitLaser` in the call tree (it is the caller); the PS2 sizes are decisive
// (cRegisterLaser::MakeGameObj 0x38 bytes vs cRegisterLightSpot::MakeGameObj 0x1E4 -- our PC function is
// 0x25); and the ctor at 0x00478110 body-confirms FIELD FOR FIELD against the cLaserEffect twin.
// 2026-12-09 (Shank-Mods/port1): now a real cClassRegistration subclass (as cRegisterReverbInit /
// cRegisterFlare), so the file-scope `gRegisterLaser` and its load-time initializer (0x00478ba0) can be
// expressed. MakeGameObj therefore overrides the base's slot-1 virtual (mangled UAE, codegen unchanged).
#include "ClassRegistration.h"   // cClassRegistration base + its ctor 0x004bd200 (declared-only)
struct cRegisterLaser : cClassRegistration {
    cRegisterLaser();
    void *MakeGameObj(int version, void *initData);   // 0x00478b60  new(0xc8) + cLaserEffect ctor
};

// Registration pointer(s) the engine/game link pass calls GetVersionNum (vtable slot 2) through.
// NAMES ATTESTED: LR2.MAP .sdata pRegisterX; PC slot value read from the image = &gRegisterX.
extern cClassRegistration *pRegisterLaser;   // 0x005478ec  (Laser.cpp)

#endif // LR2_LASER_H
