#ifndef LR2_PARTICLES_H
#define LR2_PARTICLES_H
#include "LayoutCheck.h"

// Particles.cpp — cParticleManager (a cObject subclass) owning a particle pool as two intrusive
// doubly-linked lists (active + free) plus a small registered-renderer array. PS2 oracle:
// Particles.cpp (LR2.MAP). PC cluster ~0x004bd480-0x004bd7c0. The global instance is
// gParticleManager @0x0067a318 (FreeParticle already referenced from the Explosion effects).
//
// cParticle links: prev @+0x60, next @+0x64.
// cParticleManager (: cObject): rendererCount @+0x58, renderers[] @+0x5c, activeHead @+0xa0, freeHead @+0xa4.

struct cEffectRenderer;   // opaque; only pointers are stored

#include "BGRA.h"    // cBGRA (m_tint)
#include "Maths.h"   // Vector (cParticle velocity / position)
#include "RenderEnums.h"
#include "Overlay.h" // cTextureRect

// LAYOUT 03.12.2026 (Waterfalls.cpp raw cleanup). Pool stride 0x68 (cParticleManager::InitialiseObject).
// Names [inferred]: cWaterFall::UpdateWaterDrops (PS2 0x327b40) integrates +0x10..+0x18 += +0x00..+0x08
// and bleeds +0x04, and GetParticle zeroes +0x00..+0x08 -- a velocity/position pair. +0x58 is a
// per-effect word (the waterfall stores the drop's floor Y there; Geyser zeroes it).
// The 20-byte block at +0x20 is a cTextureRect: the pool build 0x004bd2e0 runs its default constructor for every
// slot (handle = 0, array helper over the two corners), PS2 0x002ee2e0 / 0x002fcb20 construct two 8-byte corners,
// and every effect writes it in one struct assignment (`rep movsd`, ecx = 5).

struct cParticle {
    Vector     m_vel;          // +0x00  [inferred] (GetParticle: 0)
    cBGRA      m_colour;       // +0x0c  [inferred] (GetParticle: -1; PS2 Geyser GetParticles 0x32e9f0 copies its cBGRA tint here byte-wise)
    Vector     m_pos;          // +0x10  [inferred]
    cBGRA      m_tint;         // +0x1c  byte colour: PS2 cStartLights::Update/SetupLights 0x2b32e0/0x2b3970 store its four bytes
    cTextureRect m_tex;        // +0x20  texture handle + UV corners
    float      m_size;         // +0x34  [inferred] (Geyser GetParticles: 5.0f)
    float      m_f38;          // +0x38  SetupLights stores 1.2f; RenderDirectly batch argument
    float      m_f3c;          // +0x3c  SetupLights stores 1.2f
    int        m_f40;          // +0x40  [inferred] cEffectFlares::Render stores the screen-angle byte ((int)t & 255)
    float      m_depthBias;    // +0x44  start-light depth value (SetupLights)
    eTransparencyType m_mode;  // +0x48  SetupParticleRendering's transparency argument
    union {
        float  m_f4c;         // +0x4c  [inferred] Geyser view
        int    m_age;         // +0x4c  [inferred] SmokingDebris integer age (PS2 0x2ee2e0)
    };
    // +0x50 draw gate. Geyser tests it as a FLOAT (> 0.0f); cFireWork stores int 1 and tests it as an INT (`cmp dword,0`).
    // Layout-neutral anonymous union (03.12.2026) so each effect reads it the way its OG code does.
    union {
        float  m_fade;         // +0x50  [inferred] Geyser view
        int    m_live;         // +0x50  [inferred] FireWork view (1 = alive)
    };
    union {
        float  m_f54;         // +0x54  [inferred]
        int    m_frame;       // +0x54  [inferred] SmokingDebris 16.16 atlas frame (PS2 0x2ee2e0)
    };
    // +0x58 per-effect user word. cWeaponSlizer::Render (PC 0x0048c363) tests it as an INT (`mov eax,[esi+58h];
    // test eax,eax`) to skip hidden trail particles; layout-neutral union like +0x50 (08.12.2026).
    union {
        float  m_user58;       // +0x58  [inferred] Waterfall/Geyser float view
        int    m_visible;      // +0x58  [inferred] Slizer trail-particle draw flag
    };
    float      m_f5c;          // +0x5c  [inferred] Geyser: the strength of the jet when the particle started (0x00477e36)
    cParticle *prev;   // +0x60
    cParticle *next;   // +0x64

    cParticle() : prev(0), next(0) {}   // inline: the pool build 0x004bd2e0 is the only user
    // Inline, name [inferred]: InitTrailParticles 0x0048c910 loads the same constant twice and stores the pair, which is
    // what two by-value arguments give.
    void SetSize(float width, float height) { m_f38 = width; m_f3c = height; }
    // [inferred] name and inline form: cExplosionHotFragments::Update 0x004714d0.
    void Move() { m_pos += m_vel; }
    // [inferred] Getters: cGoldenBrick::RenderDirectly 0x0043bf28 passes both values on through the FPU, which a plain
    // member does not give.
    float GetWidth() const { return m_f38; }
    float GetSize() const { return m_size; }
    void SetTint(cBGRA tint);   // 0x0048b0c0 [inferred] name; defined in Weapon Shockwave.cpp (owner ruling 21.12)
    // [inferred] cEffectDustPuffs::MakeDustParticle 0x00470b19; the PS2 copies the colour once more, as for a by-value argument.
    void SetColour(cBGRA colour) { m_colour = colour; }
};
LR2_CHECK(sizeof(Vector) == 0xc && (unsigned)&((cParticle *)0)->m_user58 == 0x58);
LR2_CHECK(sizeof(cParticle) == 0x68);
LR2_CHECK((unsigned)&((cParticle *)0)->m_fade == 0x50 && (unsigned)&((cParticle *)0)->m_mode == 0x48);

#include "Object.h"   // cObject base (sizeof 0x58)

// cParticleManager : cObject (rebased 15.12.2026; was a flat view with a `void *vtable` + eight never-read
// fields at +0x04..+0x24 that overlapped cObject's own members). Evidence: PS2 cParticleManager::__vt
// 0x0039d0a0 = 2 header + 21 slots = cObject's 20 + GetObjectSize, paired slot-for-slot with PC 0x0053632c
// (tools/vtable_pair.py; own overrides at 0/4/5/6/7/12/20). PS2 __sinit_Particles.cpp constructs the global;
// its PC twin, the dynamic initializer 0x004bd280, runs cObject::cObject(eObjType(7), 0, 0) on 0x0067a318,
// zeroes +0x58 and +0x9c, then stores the vptr 0x0053632c -- i.e. the default ctor below.
// port: where and how large a particle is drawn.
struct sParticlePlace {
    Vector position;
    float  width, height;
};

struct cParticleManager : cObject {
    cParticleManager() : cObject(7, 0, 0), rendererCount(0), poolBase(0) {}

    int              rendererCount;  // +0x58
    cEffectRenderer *renderers[16];  // +0x5c .. +0x9c
    cParticle       *poolBase;       // +0x9c  particle pool allocation
    cParticle       *activeHead;     // +0xa0
    cParticle       *freeHead;       // +0xa4
    int              _unka8;         // +0xa8  [untouched; size 0xac = GetObjectSize]

    void       RegisterRenderer(cEffectRenderer *r);    // 0x004bd480
    void       UnregisterRenderer(cEffectRenderer *r);  // 0x004bd4a0
    cParticle *GetParticle();                           // 0x004bd4f0
    void       FreeParticle(cParticle *p);              // 0x004bd590
    // port: pictures between two steps. The particles stay as the step left them, only the drawing asks for a place in between.
    void           StoreOldPlaces();                                    // before each step
    void           SetSubFrame(float subFrame);                         // 0 = the last step, 1 = the one before
    sParticlePlace GetPlace(const cParticle &particle) const;
    void           StartAnew(const cParticle *p);                       // it was put somewhere else, do not draw it on the way there
    void           MoveOldPlace(const cParticle *p, const Vector &by);  // it was moved together with what it belongs to
    virtual void ShutDownObject();                        // 0x004bd380  (slot 7; PS2 0x2c5ca0) free poolBase@+0x9c + base ShutDownObject
    virtual void InitialiseObject();                // 0x004bd2e0  alloc + thread the 4000-particle pool [inferred]
    virtual int  ReInitialisable() { return 0; }  // slot 5 (PS2 multidef 0x2c6090 = header inline; PC ICF 0x00403910)
    virtual int  GetObjectSize();                    // 0x004bd3b0  return 0xac (PS2 cParticleManager::GetObjectSize)
    virtual int  UpdateObject(float dt);             // 0x004bd3c0  (slot 6; PS2 0x2c5d00) tick every registered renderer
    virtual void Render();                           // 0x004bd3f0  (slot 12) open the batch, draw every renderer, close
};

// The single global particle manager (the effects register as renderers + return particles through it).
extern cParticleManager gParticleManager;   // 0x0067a318

#endif // LR2_PARTICLES_H
