// Weapon Slizer.cpp — cWeaponSlizer. PS2 twin Weapon Slizer.cpp / cWeaponSlizer. Stringless cLegoWeapon subclass anchored by GetObjectSize
// = `mov eax,0x2cb8; ret` (unique @0x0048b8c0). See [[legoweapons-subsystem]].

#ifndef WEAPONSLIZER_H
#define WEAPONSLIZER_H
#include "LayoutCheck.h"

#include "Renderer.h"   // cRenderer spine + the attested singleton gpRenderer (0x00549dfc)

#include "GenMobile.h"   // cGeneralMobile::RealDtor 0x004bcea0 (the real base destructor body)

#include "LegoWeapon.h"   // cLegoWeapon base -- ShutDownObject PC 0x00451be0 (5-byte tail-jump to the folded base body 0x004bcef0), PS2 0x002e7a40

#include "Particles.h"        // gParticleManager (0x0067a318) + cParticleManager::FreeParticle (0x004bd590)
#include "SoundInterface.h"   // cSoundInterface::GetSoundSystem + SfxRemoveAllFromObj (slot 16)
#include "SoundEffect.h"      // cSoundEffect -- the four loaded weapon sounds @+0x2ca8..+0x2cb4

struct cLegoRacer;
// cCollisionSystem::DisableCollisions(cCollisionObject*) — a static (F, no this), __cdecl one-arg helper.
#include "CollisionSystem.h"   // cCollisionSystem::Enable/DisableCollisions @0x004b9850/0x004b9830

// The cLegoWeapon base ctor (0x004813c0) comes from LegoWeapon.h above. It used to be a local view --
// `struct cSlizerWeaponBase { void Ctor(void *); }` -- kept uniquely named only to dodge the dup-type
// ratchet, which is the tell that it was a duplicate of Weapon Shockwave.cpp's identical view rather
// than a distinct type. Spelling a constructor as a plain method minted a second mangled name for one
// function; collapsed 2026-07-30. cWeaponSlizer really does derive from cLegoWeapon, so it now names
// the base ctor in its mem-init list instead of calling it by hand.
extern int vtSlizerMain;    // 0x00533c34 (primary vtable @+0)
extern int vtSlizerSub58;   // 0x00533be4 (cObject sub-vtable @+0x58)

// ShutDownObject callees (declared-only, reloc-masked): the renderer that unloads the two shared
// slizer textures, and the cLegoWeapon base teardown (ICF-folded to 0x00451be0 -> cGeneralStatic::ShutDownObject).


#include "RenderQuad.h"   // sRenderQuad
#include "BGRA.h"

struct cWeaponSensor;
struct cParticle;
// One trail-poly record (stride 0x38; 0x40 of them @+0x2a4). Layout from PS2 UpdateTrail 0x2fcd00 / PC 0x0048ca50:
// each frame the current slot takes the slizer's position and a side direction (up x velocity, normalised,
// x1.8); every live slot then fades its alpha by dt and widens by dt*0.35, and its two edges are rebuilt as
// pos -/+ dir*width. Render 0x0048c340 draws edgeA/edgeB of a slot and its predecessor as one quad.
// InitTrailPolys clears m_alpha. Field names [inferred].
struct sSlizerTrailPoly {
    Vector m_pos;                  // +0x00 the slizer's position when the slot was laid
    Vector m_edgeA;                // +0x0c m_pos - m_dir * m_width
    Vector m_edgeB;                // +0x18 m_pos + m_dir * m_width
    Vector m_dir;                  // +0x24 side direction, 1.8 long
    float  m_width;                // +0x30 1.0 when laid, grows by dt*0.35
    float  m_alpha;                // +0x34 1.0 when laid, falls by dt; 0 = slot dead
};
// The slizer's descriptor; LR2.MAP __ct__13cWeaponSlizerFP17sInitWeaponSlizer. Size 0xf0, so no field of its own.
// [inferred] constructor: the start-up row 0x0048b540 copies a finished sInitLegoWeapon once more.
struct sInitWeaponSlizer : sInitLegoWeapon {
    sInitWeaponSlizer(const sInitLegoWeapon &init) : sInitLegoWeapon(init) {}
};
extern sInitWeaponSlizer DefaultLWSlizerInit;   // 0x00576490

// The trail texture files; names [inferred].
extern const char *SlizerParticleTextureName;   // 0x00548c78
extern const char *SlizerPolygonTextureName;    // 0x00548c7c

struct cWeaponSlizer : cLegoWeapon {
    // The shared trail textures, -1 = not loaded. LR2.MAP .sdata cWeaponSlizer::m_ParticleTextureIndex/
    // m_PolygonTextureIndex (PS2 gp-0x742c/gp-0x7428): the PS2 InitTrailParticles reads only the particle one,
    // as the PC's 0x0048c910 reads only 0x00548c80; ShutDownObject unloads them in the same order on both.
    // Were the free globals g_SlizerTexture0/g_SlizerTexture1 until 16.12.2026 (wrong names).
    static int m_ParticleTextureIndex;   // 0x00548c80
    static int m_PolygonTextureIndex;    // 0x00548c84
    cWeaponSlizer(sInitWeaponSlizer *init);  // 0x0048b850 (ctor: base ctor + 64-record bank build + vtables)
    void InitialiseObject();    // 0x0048b8d0 (PS2 0x002fb620) slot 4: textures, sounds, ray sensor, trail quads
    virtual int  GetObjectSize() { return 0x2cb8; }       // 0x0048b8c0 (PS2 cWeaponSlizer::GetObjectSize) -- return 0x2cb8
    // ===== OWN DATA MEMBERS (layout 02.12.2026, WeaponSlizer.cpp raw cleanup; names [inferred]) =====
    float         m_flightTime;    // +0x194 seconds armed, then seconds in flight; UseWeapon 0
    float         m_spinAngle;     // +0x198 one turn every SLIZER_SPIN_TIME
    float         m_spinTime;      // +0x19c
    int           m_launched;      // +0x1a0 InitialiseObject 0, Launch 1
    Vector        m_forward;       // +0x1a4 Launch: the racer's forward axis, then turned and scaled to the impulse
    Vector        m_v1b0;          // +0x1b0 UpdatePhysics hands it to SetSensorPosition as the 2nd vector; Launch
                                   //        takes the racer's up axis, UpdateObject eases it to m_sensorHit
    float         m_spring;        // +0x1bc PreparePhysics gain
    Vector        m_v1c0;          // +0x1c0
    Vector        m_sensorHit;     // +0x1cc
    int           m_bounceCount;   // +0x1d8 CollisionCallBack 0x0048c880 pre-increments it (`[esi+0x180]` off
                                   //        the +0x58 subobject); at 50 the weapon deactivates
    cWeaponSensor *m_sensor;       // +0x1dc the downward ray sensor (ShutDownObject shuts down + deletes it)
    cParticle    *m_trailParticles[0x30];   // +0x1e0
    int           m_i2a0;          // +0x2a0
    sSlizerTrailPoly m_trailPolys[0x40];    // +0x2a4..+0x10a3
    sRenderQuad      m_segments[0x40];      // +0x10a4..+0x2ca3 trail quads, built by the ctor 0x0048b850
    int           m_curTrailPoly;  // +0x2ca4 InitTrailPolys 0; Render skips the record it names
    // +0x2ca8..+0x2cb4 the four sounds LoadSounds 0x0048d310 loads (SL_FIRE, SL_FLY, SL_BOUNCE, 4th).
    cSoundEffect *m_sndFire;       // +0x2ca8
    cSoundEffect *m_sndFly;        // +0x2cac
    cSoundEffect *m_sndBounce;     // +0x2cb0 Play()ed by CollisionCallBack on every bounce
    cSoundEffect *m_snd2cb4;       // +0x2cb4
    // 0x0048c8f0 (PS2 PreventCollisionImpulse__13cWeaponSlizerFP14cCollisionInfo 0x002fcb00, 20 bytes).
    // OVERRIDE of cMobilePhysics slot 13 (secondary vtable 0x00533be4): `this` = the +0x58 subobject.
    int  PreventCollisionImpulse(struct cCollisionInfo *info);   // 0x0048c8f0
    // 0x0048c880 (PS2 CollisionCallBack__13cWeaponSlizerFP14cCollisionInfoR16cPhysicsCollInfo). OVERRIDE of
    // cMobilePhysics slot 15 -- was a TU-local `cSlizerCollisionIface` view until 30.11.2026.
    void CollisionCallBack(struct cCollisionInfo *info, struct cPhysicsCollInfo &coll);   // 0x0048c880
    void UpdateTrail(float dt); // 0x0048ca50 (PS2 0x2fcd00) -- lay the next trail slot, age particles and slots
    void InitTrailPolys();      // 0x0048c9f0 -- zero the 0x40 trail-poly slots (@+0x2d8, stride 0x38) + @+0x2ca4
    void FreeTrailParticles();  // 0x0048ca20 -- hand the 0x30 trail particles (@+0x1e0) back to gParticleManager
    void FreeSounds();          // 0x0048d3e0 -- ask the sound system to free every sound owned by this weapon
    void LoadSounds();          // 0x0048d310 -- preload 4 sound banks + load the 4 SL_* weapon sounds
    void ShutDownObject();      // 0x0048ba20 (slot 7) sub-obj shutdown + free sounds/particles + 2 global textures + base + delete sub
    virtual float GetTotalWeaponEffectTime() { return 1.0f; }   // slot 21, 0x00485d30 (folded)
    virtual int ReInitialisable() { return 0; }   // slot 5, 0x00403910 (folded)
    void ActivateWeapon(cLegoRacer *racer);      // 0x0048baa0 (PS2 0x2fb980) base-activate + disable both collision objs + init trail
    void InitTrailParticles();  // 0x0048c910 (declared-only; seeds the trail particle array @+0x1e0)
    float GetLaunchRotation();  // 0x0048bee0
    void Launch();              // 0x0048bb00 (PS2 0x002fb9f0)
    int  UpdateObject(float dt);   // 0x0048c060 (PS2 0x002fc0d0) slot 6
    void DeactivateWeapon();    // 0x0048bf10 (PS2 0x002fbe80) slot 24
    void UseWeapon();           // 0x0048bae0 (PS2 0x2fb9d0) set weapon state @+0x184=5, zero +0x194/+0x19c/+0x198
    int  PreparePhysics();      // 0x0048c540 (PS2 PreparePhysics__13cWeaponSlizerFv 0x2fc730)
    // 0x0048c340, 0x1fa (PS2 0x2fc4b0), vtable 0x00533c34 slot 12 (+0x30) -- draw the 0x30 trail particles
    // and then the 0x40 trail-poly quads. Bare `ret`, so no stack arguments.
    void Render();
    // ADDED 2026-08-07. Declared-only, and NOT marked virtual on purpose: cObject declares
    // `virtual int UpdatePhysics()` at slot 8, so this same-signature name becomes an IMPLICIT override --
    // exactly the mechanism that already gave PreparePhysics above its `@88@` thunk for free. Without this
    // declaration cWeaponSlizer inherited UpdatePhysics and the TU emitted cGeneralMobile's thunk instead
    // of its own. Body 0x0048c740 is not reconstructed (row IDENTIFIED, no golden at risk).
    // Attested: LR2.MAP @88@UpdatePhysics__13cWeaponSlizerFv; PRIMARY vtable 0x00533c34 slot 8 = 0x0048c740
    // (anchored by slot 20 = 0x0048b8c0 GetObjectSize, byte-matched), SECONDARY 0x00533be4 slot 11 ->
    // thunk 0x0048da20, which occurs ONCE in .rdata.
    int  UpdatePhysics();       // 0x0048c740 -> secondary slot 11 @88@ thunk 0x0048da20
};
LR2_CHECK(sizeof(cWeaponSlizer) == 0x2cb8);
LR2_CHECK((unsigned)&((cWeaponSlizer *)0)->m_bounceCount == 0x1d8);
LR2_CHECK((unsigned)&((cWeaponSlizer *)0)->m_trailPolys == 0x2a4);
LR2_CHECK((unsigned)&((cWeaponSlizer *)0)->m_segments == 0x10a4);
LR2_CHECK((unsigned)&((cWeaponSlizer *)0)->m_sndFire == 0x2ca8);
LR2_CHECK(sizeof(sSlizerTrailPoly) == 0x38);

// cWeaponSensor : cGeneralMobile (primary vtable 0x00533cf4 @+0) + secondary cGeneralMobileFadable
// interface (vtable 0x00533ca4 @+0x58). Multiple inheritance. Same TU as cWeaponSlizer (Weapon Slizer.cpp).
// No-arg ctor 0x0048d590 (PS2 cWeaponSensor() 0x002fd410, eObjType 0xb), pc_size 0x2a; object size 0x1a0,
// made by cWeaponSlizer::InitialiseObject from its own record DefaultSensorInit.
// Base dtor cGeneralMobile::~ = 0x004bcea0.
void operator delete(void *p);          // 0x004a41b0
// **CONVERTED TO REAL MULTIPLE INHERITANCE 2026-08-06** (was a flat view with hand-written `RealDtor()` /
// `ScalarDeletingDtor()` method names and manual vtable stores). Deriving for real is what makes MSVC emit
// the three destructor symbols retail has, INCLUDING the one that cannot be hand-written:
//   ??1cWeaponSensor@@UAE@XZ    0x0048d5e0  the real dtor -- two vptr stores + tail-jmp to ~cGeneralMobile
//   ??_GcWeaponSensor@@UAEPAXI@Z 0x0048d5c0  the scalar deleting dtor (slot 0 of the PRIMARY vtable)
//   [adjustor{88}] thunk         0x0048da10  `83 e9 58` SUB ECX,0x58 + `e9` JMP 0x0048d5c0 -- slot 0 of the
//                                            SECONDARY vtable, matching LR2.MAP's @88@__dt__13cWeaponSensorFv.
// Those 8 thunk bytes are emitted by the compiler only when the class really derives; there is no way to
// spell them by hand. The `@88@` in the oracle's name IS the 0x58 in that SUB.
struct cWeaponSensor : cGeneralMobile {
    // OWN DATA (02.12.2026): cGeneralMobile ends at +0x180; object size 0x1a0. The first three are what
    // GetSensorInfo 0x0048d880 hands out; cWeaponSlizer::PreparePhysics backs off along +0x194 from the
    // sensor's world position. [names inferred]
    int    m_hit;                       // +0x180  the ray has hit something
    Vector m_hitNormal;                 // +0x184
    float  m_hitDist;                   // +0x190
    Vector m_facing;                    // +0x194
    cWeaponSensor();                    // 0x0048d590 (PS2 0x002fd410)
    virtual ~cWeaponSensor();           // 0x0048d5e0 (+ ??_G 0x0048d5c0 + adjustor thunk 0x0048da10)
    // 0x0048d600 (slot 4; PS2 InitialiseObject__13cWeaponSensorFv 0x2fd510) -- base init, three bitfield
    // sets on the flags word @+0x8, then disable the sensor's collision object @+0x60 and re-arm it as a
    // downward ray of length 10.
    void  InitialiseObject();
    virtual void Render() {}           // slot 12, 0x004038d0 (folded)
    virtual void ShutDownObject();     // slot 7, 0x00451be0 (folded)
    // 0x0048d880 (PS2 GetSensorInfo__13cWeaponSensorFP14cCollisionInfo) -- NAMED 2026-08-01 from the
    // PreparePhysics twin. Fills in the sensor's current hit and returns non-zero when there is one.
    int   GetSensorInfo(struct cCollisionInfo *out);
    // 0x0048d8d0 (PS2 SetSensorPosition__13cWeaponSensorFRC6VectorRC6VectorRC6Vector)
    void  SetSensorPosition(const Vector &pos, const Vector &v2, const Vector &vel);
    void  Reset();                      // 0x0048d830 (LR2.MAP, unused); SetSensorPosition 0x0048d8d0 ends with it
    // 0x0048d6c0 (PS2 PreventCollisionImpulse__13cWeaponSensorFP14cCollisionInfo 0x2fd680) -- cMobilePhysics slot 13.
    int   PreventCollisionImpulse(struct cCollisionInfo *info);
    // PHASE B 2026-08-06 -- the two NON-DESTRUCTOR `@88@` adjustor thunks. Declared virtual on BOTH chains
    // (cObject slots 8/9 + cMobilePhysics slots 11/12), which is what makes MSVC emit the secondary-vtable
    // adjustor. Located by byte-searching .rdata for the consecutive thunk pair: hit 0x00533cd0, minus 0x2c
    // = 0x00533ca4 = cWeaponSensor's secondary vtable, so these really are its slots 11/12.
    // Both retail bodies are the shared `xor eax,eax; ret` stub -- trivial overrides that ICF-folded onto
    // it (slot 11 -> 0x00473140, slot 12 -> 0x00403910), so they reconstruct as `return 0;`.
    virtual int UpdatePhysics();        // slot 11  -> @88@ thunk 0x0048d9f0
    virtual int PreparePhysics();       // slot 12  -> @88@ thunk 0x0048da00
};

LR2_CHECK(sizeof(cWeaponSensor) == 0x1a0);

#endif // WEAPONSLIZER_H
