#ifndef LR2_EXPLOSION_H
#define LR2_EXPLOSION_H
#include "LayoutCheck.h"

// Explosion effect subsystem (Explosion Manager.cpp / Explosion Effects.cpp).
// PS2 oracle: cExplosionManager + cExplosionList + the cExplosion<Type> effect hierarchy
// (LR2.MAP). PC cluster ~0x00471000-0x00474100; anchored via the texture-path string
// "game data\\common\\textures\\explosion2\\combined.tga" @0x00547554 (ref in the PC
// cExplosionManager::Initialise FUN_00473250).
//
// Effect class hierarchy (PS2 ctor of cExplosionFireball installs three vtables in order):
//   cEffectRenderer  ->  cExplosionRenderer  ->  cExplosion<Type>
// On PC MSVC folds cEffectRenderer+cExplosionRenderer into one base ctor (FUN_00473aa0).
//
// Effect vtable slot layout (byte offsets): +0 Initialise, +4 Update, +8 Render,
//   +0x10 Shutdown, +0x14 Reinitialise.

#include "BGRA.h"       // cBGRA, passed by value to the Initiate family
#include "Models.h"     // cModel::ReplaceTexture (0x004a95b0) — the debris model is re-skinned once per burst
// The global is gpRenderer (ORACLE-ATTESTED). This header used to declare `g_explRenderer` for
// 0x00549dfc -- a second symbol. The batch VIEW TYPE stays, reached by cast (collapse 2026-07-30).
#include "Renderer.h"   // cRenderer spine + gpRenderer @0x00549dfc
#include "Maths.h"      // Vector -- now held by value (cExplosionFireball/BlastRing/SmokingDebris/ScreenFlash)

// A fixed-capacity pool of same-type effect objects (one per type, embedded in the manager).
struct cExplosionList {
    void *base;        // +0x00  contiguous array of `capacity` effect objects
    int   stride;      // +0x04  sizeof one element
    int   capacity;    // +0x08
    int   activeCount; // +0x0c

    // Header inlines, like GetElement: cExplosionManager::Shutdown 0x00473c80 expands Destroy five times and calls the
    // copies 0x00473ec0 and 0x00473b30 once its inline budget is spent.
    void *GetElementByIndex(int idx)    // 0x00473b30  base+stride*idx, or 0 if idx>=capacity  [inferred]
    {
        if (idx >= capacity)
            return 0;
        return (char *)base + stride * idx;
    }
    inline void Create(void *elements, int size, int count);   // [inferred], expanded in cExplosionManager::Initialise
    inline void Destroy();              // 0x00473ec0  Shutdown() every element, free the pool   [inferred]
    inline struct cEffectObj *GetElement();  // PS2 GetElement__14cExplosionListFv 0x002f04e0 (multidef =
                                             // header inline); claim the first free element. Defined below.
};

// 0x00473210 is NOT a free helper -- it is cExplosionManager::ReinitialiseElements, declared as a
// MEMBER of the class below. MEASURED 2026-10-19, packet
// docs/evidence/explosion/spine-00473210-thiscall-2026-10-19.md: all SEVEN OG call sites
// (0x004739f7 0x00473a04 0x00473a11 0x00473a1e 0x00473a2b 0x00473a38 0x00473a45, every one inside
// cExplosionManager::Initialise) execute `mov ecx,ebp` -- EBP is `this`, set by the 0x00473258
// `mov ebp,ecx` -- before `call 0x00473210`. That is the __thiscall member shape. The header used
// to declare `void __stdcall ExplosionReinitAll(int, cExplosionList*)`, wrong on both counts:
// __stdcall (no ecx) and an invented name. Oracle name: LR2.MAP:11468
// ReinitialiseElements__17cExplosionManagerFiP14cExplosionList. The callee ends `ret 8`, which
// fits BOTH conventions and therefore proves nothing on its own; the CALLERS are the evidence.

// Polymorphic effect instance. Only the vtable + the +0x04 active flag are touched by the
// manager; the six declared-only virtuals reproduce the exact vtable-slot call offsets
// (Update slot1/+4, Render slot2/+8, Shutdown slot4/+0x10, Reinitialise slot5/+0x14).
struct cEffectObj {
    virtual void Initialise();     // slot 0  (+0x00)
    virtual int  Update();         // slot 1  (+0x04)  returns 0 when the effect has finished
    virtual void Render();         // slot 2  (+0x08)
    virtual void slot3() {}          // slot 3  (+0x0c)
    virtual void Shutdown();       // slot 4  (+0x10)
    virtual void Reinitialise();   // slot 5  (+0x14)
    int active_flag;               // +0x04  set to 0 when returned to its pool
};

// [inferred] name and inline form: take over a new array of effects and initialise each of them. Retail shows the function in
// pools 3 to 6 of cExplosionManager::Initialise 0x00473250: the four stores go through the list pointer that the call of
// GetElementByIndex takes as `this`, the loop has no entry test, and that call is not expanded, which VC6 does only inside another inline.
inline void cExplosionList::Create(void *elements, int size, int count)
{
    base = elements;
    stride = size;
    capacity = count;
    activeCount = 0;
    for (int i = 0; i < capacity; i++) {
        cEffectObj *element = (cEffectObj *)GetElementByIndex(i);
        element->Initialise();
    }
}

inline void cExplosionList::Destroy()
{
    if (base != 0) {
        for (int i = capacity - 1; i >= 0; i--) {
            cEffectObj *element = (cEffectObj *)GetElementByIndex(i);
            element->Shutdown();
        }
        ::operator delete(base);
        base = 0;
    }
}

// cExplosionList::GetElement()  (PS2 0x002f04e0, LR2.MAP "multidef" -> header inline; PC inlines it into
// cExplosionManager::AddToList 0x00473f00). Statement shape copied from the PS2 twin: early-out when the
// pool is full, then walk the elements by the runtime stride and claim the first inactive one.
inline cEffectObj *cExplosionList::GetElement()
{
    cEffectObj *e = (cEffectObj *)base;
    if (activeCount == capacity)
        return 0;
    for (int i = 0; i < capacity; i++) {
        if (e->active_flag == 0) {
            e->active_flag = 1;
            return e;
        }
        e = (cEffectObj *)((char *)e + stride);
    }
    return 0;
}

// One entry of the manager's active list: {owning pool, live effect instance} (8 bytes).
struct sActiveEntry {
    void      *pool;   // +0x00  cExplosionList* the element came from
    cEffectObj *elem;  // +0x04
};

// Explosion effect manager — only the active-list view (first three fields) is modelled here.
struct cExplosionManager {
    sActiveEntry *active;     // +0x00
    int           activeCap;  // +0x04
    int           activeCount;// +0x08
    // LAYOUT 03.12.2026 (ExplosionManager.cpp raw cleanup). Pool order/strides from Initialise; texture
    // roles from the three LoadTexture paths (names [inferred]).
    cExplosionList m_fireballs;       // +0x0c  pool 0  cExplosionFireball (stride 0x30, 0x20)
    cExplosionList m_hotFragments;    // +0x1c  pool 1  cExplosionHotFragments (stride 0xfcc, 8)
    cExplosionList m_blastRings;      // +0x2c  pool 2  cExplosionBlastRing (stride 0xac8, 8)
    cExplosionList m_campFires;           // +0x3c  pool 3  cExplosionCampFire (stride 8, 0x10)
    cExplosionList m_smokingDebris;   // +0x4c  pool 4  cExplosionSmokingDebris (stride 0x1fc, 0x20)
    cExplosionList m_screenFlash;     // +0x5c  pool 5  cExplosionScreenFlash (1)
    cExplosionList m_sparks;           // +0x6c  pool 6  cExplosionSparks (stride 8, 8)
    int            m_ringTex[16];     // +0x7c  ring01..ring16.tga
    int            m_texExplosion;    // +0xbc  explosion2\combined.tga (fireball elements)
    int            m_texFireball;     // +0xc0  fireball\combined.tga (volcanic boulder)
    int            m_texSnowflake;    // +0xc4  snowflakes\snowflake2.tga (hot fragments, smoking debris)
    cModel        *m_debrisModel;     // +0xc8  default debris model (element 0 of pool 4)
    int            m_reskinned;       // +0xcc  one-shot "debris texture already swapped" latch

    // [inferred] Drop one entry of the active list; the last one before `end` takes its place.
    void RemoveFromList(sActiveEntry *entry, sActiveEntry *&end)
    {
        cExplosionList *list = (cExplosionList *)entry->pool;
        entry->elem->active_flag = 0;
        list->activeCount--;
        if (entry < end - 1)
            *entry = *(end - 1);
        activeCount--;
        end--;
    }
    void  Render();          // 0x00473c60  call Render() on every active element
    void  Shutdown();        // 0x00473c80 (PS2 0x002effa0 Shutdown__17cExplosionManagerFv; cEffectsManager teardown)
    int   Update();          // 0x00473bf0  call Update() on every active element; swap-remove dead; ret 0
    void *AddToList(cExplosionList *list);  // 0x00473f00  claim a free pool slot + track it [inferred]
    cExplosionManager();     // 0x004731f0  clears active(+0) + 7 pool-slot heads (+0xc stride 0x10)
    void  Initialise();      // 0x00473250  build the whole subsystem once, else re-init every
                        //   pool. Non-virtual: the manager is never vtable-reached (zero absolute
                        //   references to that address in the image).
    void  ReinitialiseElements(int count, cExplosionList *list);
                        // 0x00473210  Reinitialise() the first `count` elements of one pool.
                        //   __thiscall member, TWO stack args (callee pops 8). The body never
                        //   reads `this` -- a member that ignores this compiles to exactly this.
                        //   Inlined per-pool on PS2, so the oracle has no PS2 .text address for
                        //   it (name attested at LR2.MAP:11468/11460 only).

    // The rest of the Initiate* family, all declared-only (reloc-masked) and all name-confirmed by the
    // PS2 twin of Initiate: their PARAMETER COUNTS match the LR2.MAP signatures exactly, which is what
    // pins each PC address to its PS2 name. On PS2 the pool-claim block is inlined into every branch of
    // Initiate; on PC each one is its own out-of-line function, which is why the twin is 904B and the PC
    // dispatcher only 175B.
    void InitiateFireball(const Vector &pos, float scale);                        // 0x00473f80
    void InitiateHotFragments(const Vector &pos, float scale, float speed, int count,
                              cBGRA colour, float life);                      // 0x00473fb0
    void InitiateBlastRing(const Vector &pos, float scale, float radius, float speed, float delay,
                           cBGRA inner, cBGRA outer, const Vector *axis);  // 0x00474010
    void InitiateScreenFlash(cBGRA colour, const Vector *at, float in, float out); // 0x00474120
    // 0x004741d0 (PS2 Initiate__17cExplosionManagerFRC6Vectorfi 0x002f0ae0) — the flag dispatcher.
    void Initiate(const Vector &pos, float scale, int flags);

    // 0x00474070 (PS2 0x002f0770) — arm `count` smoking-debris elements out of the +0x4c pool at `pos`.
    // The debris pool is pool #4; the manager's own fields used here are all past the modelled prefix and
    // are reached by raw offset: +0xc4 (an int handed to each element), +0xc8 (default debris cModel*),
    // +0xcc (one-shot "texture already swapped" flag). `scale` is accepted and DROPPED — the PS2 twin
    // passes a literal 0.0f in that slot too, so it is dead in both builds, not a PC divergence.
    void InitiateSmokingDebris(const Vector &pos, float scale, int count, cModel *model);

    // 0x00474170 (PS2 InitiateVolanicBoulder__17cExplosionManagerFRC6VectorffP6cModel -- the
    // misspelling is the ORACLE'S, kept verbatim). ATTESTED: it is the only Initiate* in LR2.MAP left
    // unclaimed once the other six are matched by address, and its parameter list is exactly the four
    // slots `ret 0x10` proves. Arms ONE element of the same +0x4c debris pool InitiateSmokingDebris
    // uses, behind the same RNG-singleton gate, but with a fixed 100.0f/8 burst and the manager's
    // +0xc0 rather than +0xc4.
    void InitiateVolanicBoulder(const Vector &pos, float d, float e, cModel *model);
};
LR2_CHECK((unsigned)&((cExplosionManager *)0)->m_ringTex == 0x7c);
LR2_CHECK((unsigned)&((cExplosionManager *)0)->m_reskinned == 0xcc);

// Global particle manager (PC 0x0067a318); FreeParticle is __thiscall (OG 0x004bd590).
#include "Particles.h"   // cParticleManager + gParticleManager (spine owner: Particles.cpp)
#include "CollisionSystem.h"   // cCollisionSystem::Enable/DisableCollisions @0x004b9850/0x004b9830

// cEffectRenderer -> cExplosionRenderer: the REAL abstract bases of the effect family (04.12.2026).
// PC vtable 0x00532db0 (cExplosionRenderer): slots 0/1/2/4 = _purecall 0x0051a08f, slot 3 = the empty
// RenderDirectly stub 0x00403930 (PS2 cEffectRenderer::RenderDirectly, 8 B), slot 5 = the empty
#include "EffectRenderer.h"

// Shared intermediate base (PS2 cExplosionRenderer). The out-of-line PC constructor is 0x00473aa0.
// Its field initializer and derived-class inlining under SP5 /Ob2 reproduce the original constructor stores.
struct cExplosionRenderer : cEffectRenderer {
    int field4;   // +0x04  cleared by the ctor; the manager zeroes it when an element returns to its pool

    cExplosionRenderer() : field4(0) {}         // 0x00473aa0, the copy cExplosionManager::Initialise calls
    virtual void Reinitialise() {}              // slot 5: PS2 cExplosionRenderer::Reinitialise (empty)
};

// cExplosionFireball — one explosion-effect subclass. Modelled non-polymorphic (fields only);
// the one virtual dispatch (Shutdown's tail-call) goes through the cEffectObj vtable cast.
struct cExplosionFireball : cExplosionRenderer {
    cExplosionFireball() {}
    cParticle *particle;  // +0x08  owned while the effect is live (Initiate / Update / Reinitialise)
    Vector m_pos;    // +0x0c  [inferred] Render's GetZOrder key (attested Vector by GetZOrder's signature)
    // POSITIONAL NAMES -- nothing attests these six. Read only by Update (0x004711b0): +0x18/+0x1c are
    // a pre-incremented life counter and its limit; +0x20/+0x24/+0x28 are a 16.16 cursor, its per-frame
    // step and its wrap value; +0x2c is copied unchanged into the first dword of the particle's
    // 20-byte block at +0x20.
    int   field18;   // +0x18
    int   field1c;   // +0x1c
    int   field20;   // +0x20
    int   field24;   // +0x24
    int   field28;   // +0x28
    int   field2c;   // +0x2c  copied into the particle's texture handle (cParticle::m_tex.m_handle)

    void Initialise();     // 0x00471180  particle = 0
    void Reinitialise();   // 0x00471190  gParticleManager.FreeParticle(particle); particle = 0
    int  Update();         // 0x004711b0  (vtable slot 1) advance the cursor, rebuild the particle UVs
    void Shutdown();       // 0x004718c0  tail-call this->Reinitialise() (vtable slot 5)
    void Render();         // 0x00471280  (vtable slot 2) submit the live particle to the device
    // 0x004712c0 [declared-only, POSITIONAL name -- unattested]. Arms a freshly claimed fireball slot.
    // Called only from cExplosionManager::InitiateFireball, which supplies a LITERAL 80.0f for the
    // second argument and 0x10 for the third; the fourth is the manager's field at +0xbc.
    void Initiate(const Vector &pos, float scale, int count, int host);
};

// cExplosionHotFragments — effect subclass holding a particle array + live count. Shutdown ICF-
// folds to cExplosionFireball::Shutdown (0x4718c0), so it is not a distinct target.
struct cExplosionHotFragments : cExplosionRenderer {
    cExplosionHotFragments() {}
    cParticle *particles[1000]; // +0x08 .. +0xfa8
    int   count;           // +0xfa8  live particle count
    // UNATTESTED NAMES, read only by Update (0x004714d0) -- the roles come from that body: +0xfb8 is
    // bumped by 1.0f every tick and compared against +0xfbc, and +0xfc0 accumulates +0xfc4.
    Vector m_pos;          // +0xfac  burst centre (Initiate copies it into every fragment) [name inferred]
    float age;             // +0xfb8
    float life;            // +0xfbc
    float fade;            // +0xfc0
    float fadeRate;        // +0xfc4
    cBGRA m_colour;        // +0xfc8  base tint for every fragment (RenderDirectly 0x004716e0); pool stride 0xfcc

    void Initialise();     // 0x00471450  zero the first `count` particle slots, count = 0
    void Reinitialise();   // 0x00471480  FreeParticle each of the first `count`, zero it, count = 0
    int  Update();         // 0x004714d0  (vtable slot 1) age, then free-all or integrate every particle
    void Render();         // 0x004715d0, PS2 0x002ec1a0
    void RenderDirectly(void *); // 0x004716e0, PS2 0x002ec270
    void Shutdown();       // 0x004718c0 (ICF), PS2 0x002ec590
    // 0x004718d0, PS2 Initiate__22cExplosionHotFragmentsFRC6VectorffiiG5cBGRAf 0x002ec5a0 (types attested,
    // parameter names [inferred] from the body). InitiateHotFragments supplies scale*0.15f and PhysicsFPS*speed.
    void Initiate(const Vector &pos, float speed, float life, int host, int count,
                  cBGRA colour, float size);
};

#include "Overlay.h"   // cBGRA -- Initiate takes two BY VALUE (pulled up; the later include is a no-op)

// cExplosionBlastRing — effect subclass with 24 ring-segment records (stride 0x70) at +0x0c.
#include "RenderQuad.h"   // sRenderQuad -- the 0x70 mode-3 quad record (shared with cQuadRing)
struct cExplosionBlastRing : cExplosionRenderer {
    // 24 ring-segment quads; Render submits each with DrawBatch(3). Ctor 0x00473b80 builds them.
    sRenderQuad m_quads[24];   // +0x008 .. +0xa88
    // Scalar state, names [inferred] from Update/Render/Initiate (roles in their comments).
    Vector  m_centre;          // +0xa88  ring centre (refreshed from m_follow each Render)
    float   m_radius;          // +0xa94  inner radius = phase (Update: += m_growth)
    float   m_maxRadius;       // +0xa98  Update returns m_radius < m_maxRadius; Render fades past half of it
    float   m_width;           // +0xa9c  outer radius = inner + width
    float   m_growth;          // +0xaa0
    float   m_aa4;             // +0xaa4  Update: += m_aa8
    float   m_aa8;             // +0xaa8  Initiate's `stored_aa8`
    int     m_cursor;          // +0xaac  16.16 material cursor
    int     m_cursorStep;      // +0xab0
    int     m_cursorWrap;      // +0xab4
    int    *m_materials;       // +0xab8  indexed by m_cursor >> 16
    cBGRA   m_colour1;         // +0xabc
    cBGRA   m_colour2;         // +0xac0
    const Vector *m_follow;    // +0xac4

    // The implicit constructor is 0x00473b80.
    void Initialise();   // 0x00471b80  fill each of the 24 records with the default segment pattern
    void Shutdown() {}   // PC 0x00479030, PS2 0x002ed010: empty
    int  Update();       // 0x00471bc0  advance the ring timers/phase; return alive (a94 < a98)
    void Render();       // 0x00471c30  (vtable slot 2, 0x00532ea0) rebuild the 50-Vector ring, scatter
                       // 24 segment records and submit each one (GetZOrder + DrawBatch mode 3)

    // 0x00471f40. FULL SIGNATURE FROM THE PS2 MANGLING
    // (Initiate__19cExplosionBlastRingFRC6VectorfffffiPi5cBGRA5cBGRAPC6Vector): a const Vector&, FIVE
    // floats, an int, an int*, TWO cBGRA BY VALUE, and a const Vector*. Seed the ring burst: position
    // (from `follow` when given, else `pos`), radius/growth, a 16.16 fade increment derived from
    // cAtomPhysics::PhysicsDeltaMS, and the two colours -- which are RNG-picked from three presets
    // when both are passed as 0.
    // CORRECTED 31p: parameter 5 was declared `int flags`, contradicting the PS2 mangling quoted
    // directly above it (`fffff` = FIVE consecutive floats) and this row's recorded ps2_name. The OG
    // call site at 0x00474010 settles it -- it forwards that slot with a plain 32-bit `push edx`, the
    // way MSVC passes an unchanged float; an int parameter would have forced a conversion. Renamed
    // positionally because nothing is known about it beyond the raw store to +0xaa8.
    void Initiate(const Vector &pos, float radius, float width, float growth, float stored_aa8,
                  float lifetime, int a, int *b, cBGRA c1, cBGRA c2, const Vector *follow);
};
LR2_CHECK(sizeof(cExplosionBlastRing) == 0xac8);   // manager pool stride

// The generic array-element construct helper (0x00401020) + the trivial POD element ctor (0x00409190),
// both now shared. ExplosionEffects.cpp (renamed from Explosion.cpp at t1252) constructs its ring
// inner-element pool with them.
#include "ArrayConstruct.h"   // ArrayConstruct (0x00401020), TrivialElementCtor (0x00409190)

#include "GenMobile.h"
struct sInitGeneralMobile;

// PS2 Initialise (0x002eee00) constructs cGeneralMobile then installs cBoulderObject's two vtables.
// PC 0x00473ab0 does the same; the allocation is 0x188. This is not cGeneralMobileFadable (0x18c).
struct cBoulderObject : cGeneralMobile {
    cBoulderObject(eObjType type, sInitGeneralMobile *init) : cGeneralMobile(type, init) {}   // 0x00473ab0
    virtual void Render(); // Render, PC 0x00472d60 / PS2 0x002ee670
    virtual void RenderDirectly(void *ctx); // PC 0x00472e20
    virtual void CollisionCallBack(struct cCollisionInfo *info, struct cPhysicsCollInfo &coll); // PC 0x00473ae0 / PS2 0x002eed50
    int   m_hitGround;        // +0x180 [inferred], set by CollisionCallBack, cleared by SmokingDebris::Reinitialise
    float m_fadeAmount;       // +0x184 [inferred], Render passes it to the render object
};
LR2_CHECK(sizeof(cBoulderObject) == 0x188);

// cExplosionSmokingDebris — effect subclass with a fixed 110-slot particle array.
// Real subclass of cExplosionRenderer (vtable 0x00532eb0: Initialise 0x472110, Update 0x4721b0, Render
// 0x472490, RenderDirectly 0x4724d0, Shutdown 0x4725a0, Reinitialise 0x472120).
struct cExplosionSmokingDebris : cExplosionRenderer {
    cParticle *particles[110];  // +0x08 .. +0x1c0
    // Burst state, names [inferred] from Initiate (0x004725d0) / RenderDirectly / SetupParticleTexture.
    float  m_age;          // +0x1c0  physics steps since Initiate; Update 0x004721b0 ends the burst at m_lifetime
    float  m_lifetime;     // +0x1c4  Initiate: PhysicsFPS * 20 (or * 10)
    float  m_nextPuff;     // +0x1c8  Initiate: 0; Update makes a particle each time m_time passes it
    float  m_puffInterval; // +0x1cc  Initiate: 50.0f (or 10.0f)
    float  m_time;         // +0x1d0  milliseconds since Initiate
    cBGRA  m_colour;       // +0x1d4  Initiate: -1 (or 0xffff8000)
    int    m_1d8;          // +0x1d8  Initiate: 0
    int    m_animStep;     // +0x1dc  16.16 step (0 = no textured particles; RenderDirectly/SetupParticleTexture test it)
    int    m_animWrap;     // +0x1e0  (spin << 16) - 1
    int    m_texHandle;    // +0x1e4  Initiate's `count`; BeginBatch handle / particle texture handle
    Vector m_pos;          // +0x1e8
    cBoulderObject *m_debris;   // +0x1f4, the owned 0x188-byte boulder
    struct cSoundEffect *m_sound;   // +0x1f8  cSoundInterface::SfxGetSound result (ExplosionManager.cpp stores it)

    // The implicit constructor is 0x00473be0.
    void SetDebrisObject(cBoulderObject *debris) { m_debris = debris; }   // [inferred]
    cBoulderObject *GetDebrisObject() { return m_debris; }                // [inferred]
    void SetSound(struct cSoundEffect *sound) { m_sound = sound; }        // [inferred]
    struct cSoundEffect *GetSound() { return m_sound; }                   // [inferred]
    virtual void Initialise();          // 0x00472110  zero all 110 particle slots (rep stosd)
    virtual int  Update();              // 0x004721b0  (slot 1) [declared-only, IDENTIFIED]
    virtual void Reinitialise();        // 0x00472120  free all 110 particles, then restart the debris render object @+0x1f4
    virtual void Shutdown();            // 0x004725a0  FreeParticle every one of the 110 slots (fixed do-while)
    void ToggleDebrisObject(int on);   // 0x00472c80 (thiscall) [inferred]
    virtual void Render();                     // 0x00472490 (vtable slot 2) -- submit the debris render object
    virtual void RenderDirectly(void *ctx);    // 0x004724d0 (PS2 RenderDirectly__23cExplosionSmokingDebrisFPv 0x002ed870)
    cParticle *GetNewParticle();       // 0x00472900 (PS2 GetNewParticle__23cExplosionSmokingDebrisFv)
    void SetupParticleTexture(cParticle *p); // 0x00472b70 (PS2 SetupParticleTexture__23cExplosionSmokingDebrisFP9cParticle)
    // 0x004725d0 — arm this element: position, model and the fixed burst parameters.
    // Signature is the PS2 oracle's: Initiate__23cExplosionSmokingDebrisFRC6VectorP6cModelfiiff.
    void Initiate(const Vector &pos, cModel *model, float a, int b, int c, float d, float e);
};
LR2_CHECK(sizeof(cExplosionSmokingDebris) == 0x1fc);   // pool stride


// The sub-object cExplosionScreenFlash forwards its Reinitialise/Shutdown to (its field @+8).
// Targets 0x004b2e00 / 0x004b2e20 live in another TU; declared-only here for the reloc'd calls.
#include "Overlay.h"   // cOverlay -- Free 0x004b2e00 / SetVisibility 0x004b2e20 are the real
                      // names behind the former cOverlay::Shutdown / ::Reset.

// cExplosionScreenFlash — thin effect whose lifecycle just drives an overlay sub-object @+8.
struct cExplosionScreenFlash : cExplosionRenderer {
    cExplosionScreenFlash() {}
    cOverlay *overlay; // +0x08
    // Roles ATTESTED by Init4730e0 (which stores its parameters here); names [inferred].
    float     m_level;      // +0x0c  `a`: flash level, aged by Update
    float     m_fadeStep;   // +0x10  subtracted from m_level per Update
    Vector    m_pos;        // +0x14  world position (valid when m_hasPos == 1)
    int       m_hasPos;     // +0x20
    float     m_range;      // +0x24  `out`: Render fades by distance / m_range

    void Initialise();   // 0x00472e30, PS2 cExplosionScreenFlash::Initialise
    void Reinitialise();  // 0x00472f70  overlay->Reset(0)
    void Shutdown();      // 0x004730d0  tail-call overlay->Shutdown()
    void Render();        // 0x00472ff0 (slot 2) fade the flash overlay by camera distance
    // 0x00472f80, 0x65 bytes. NAMED BY PS2 ORDER between two ROWED anchors of this same class: the
    // oracle runs Reinitialise (0x2ee960) -> Update (0x2ee970) -> Render (0x2eea50), and on PC this
    // body sits exactly between the rowed Reinitialise 0x00472f70 and Render 0x00472ff0. Corroborated
    // by ARITY (bare `ret`, matching the no-arg Fv symbol) and by the body, which ages the fade.
    // Returns non-zero while the flash is still active. Non-virtual: nothing derives from this class.
    int  Update();
    // 0x004730e0 [declared-only, POSITIONAL name -- unrowed and unattested]. Arms a screen flash.
    // InitiateScreenFlash supplies a literal 1.0f for the second argument and a per-physics-step fade
    // fraction for the third; the last two are its own `at` and `out` forwarded untouched.
    void Init4730e0(cBGRA colour, float a, float fadeStep, const Vector *at, float out);
};

#endif // LR2_EXPLOSION_H
