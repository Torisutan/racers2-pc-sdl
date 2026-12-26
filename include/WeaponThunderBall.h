// Weapon ThunderBall.cpp — cWeaponThunderBall. PS2 twin Weapon ThunderBall.cpp / cWeaponThunderBall. Stringless cLegoWeapon subclass anchored by GetObjectSize
// = `mov eax,0x258; ret` (unique @0x0048e510). See [[legoweapons-subsystem]].

#ifndef WEAPONTHUNDERBALL_H
#define WEAPONTHUNDERBALL_H
#include "MostRacers.h"
#include "LayoutCheck.h"

#include "SoundInterface.h"   // cSoundInterface::GetSoundSystem + StopSound (slot 15, vtable +0x3c)
#include "Renderer.h"         // cRenderer::UnloadTexture (0x4c0ee0) / UnloadMaterial (0x4c1050)

// cLegoWeapon base ShutDownObject (called qualified via its 0x451be0 thunk); uniquely named view to dodge dup.
#include "LegoWeapon.h"   // cLegoWeapon base -- ShutDownObject 0x00451be0 (was a local cTBWeaponBaseSD view)   // cLegoWeapon::ShutDownObject 0x00451be0
#include "RenderGroup.h"   // cRenderGroup spine -- ~cRenderGroup() 0x004a7cc0 (shared prim teardown)

#include "Lighting.h"         // sColour
#include "Textures.h"         // cMaterial
#include "Maths.h"            // Vector (the aim position copied into +0x218)
#include "GenMobile.h"        // cGeneralMobile spine -- the REAL base (dtor tail-jmp target 0x004bcea0)

// The per-player session/race table (see GameData.h); UseWeapon clears one slot per active racer.
// Racer count @+0x18. Each TU declares its own char* view of this global.
#include "RaceData.h"   // sRaceData *gpRaceData @0x0053e3c0 (canonical, PS2-attested layout)

#include "SoundEffect.h"   // cSoundEffect: StartSound (slot 13) / StopSound (slot 14)


// **REAL MULTIPLE INHERITANCE 2026-08-06** (was a flat method-only view; the ??_G was borrowed from the
// generic src/weapons/WeaponScalarDtor.cpp shape and re-homed here). Deriving for real is what makes MSVC
// emit the three destructor symbols retail has, including the one that cannot be hand-written:
//   ??1cWeaponThunderBall@@UAE@XZ     0x0048e550  real dtor -- vtable 0x00533ed8 @+0 + 0x00533e88 @+0x58,
//                                                 then tail-jmp ~cGeneralMobile 0x004bcea0 (from the OG bytes)
//   ??_GcWeaponThunderBall@@UAEPAXI@Z 0x0048e530  scalar deleting dtor (slot 0 of the PRIMARY vtable)
//   [adjustor{88}] thunk              0x0048fd20  `83 e9 58` SUB ECX,0x58 + `e9` JMP 0x0048e530 = LR2.MAP's
//                                                 @88@__dt__18cWeaponThunderBallFv.
// Modelled as a DIRECT cGeneralMobile subclass because that is what the codegen attests: the real dtor's
// tail-jmp goes to ~cGeneralMobile, so the intervening cLegoWeapon has no destructor of its own. The class
// holds no explicit fields (every member access is a `(char *)this + off` cast), so gaining a vptr at +0
// shifts nothing. NOTE: the `cTBAimSource` view above is the SAME +0x58 subobject this MI now names
// (cMobilePhysics); it is retained as a placeholder-virtual view because only its slot 5 is vcalled and
// cMobilePhysics's virtual slot order is unattested (see the vein memory's Phase B note).
// 03.12.2026 (raw cleanup): now on its REAL cLegoWeapon base (cLegoWeapon : cGeneralMobileFadable has no
// dtor of its own, so the dtor still tail-jmps ~cGeneralMobile). Own data +0x194..+0x257, object size
// 0x258 (GetObjectSize). Offsets read off the PC bodies (== PS2 twins); names [inferred].
struct cWeaponThunderBall : cLegoWeapon {
    // LR2.MAP .rodata cWeaponThunderBall::m_ThunderBuildTime/m_ThunderFireTime (PS2 4.5/0.0 == PC .rdata).
    static const float m_ThunderBuildTime;   // 0x00533e64
    static const float m_ThunderFireTime;    // 0x00533e68
    // The sphere of GenerateVertices and InitialiseObject. Names from the PS2 link map.
    static const int m_XComplexity;          // 0x00533e6c
    static const int m_YComplexity;          // 0x00533e70
    static const int m_NumIndices;           // 0x00533e74
    static const int m_NumTriangles;         // 0x00533e78
    static const int m_NumVectors;           // 0x00533e7c
    static const float m_GV_UDelta;          // 0x00533e80
    static const float m_GV_VDelta;          // 0x00533e84
    static float m_GV_Delta;                 // 0x00576f20
    static float m_GV_DeltaY;                // 0x00576a48
    char          _pad194[0x19c - 0x194];   // +0x194
    float         m_timer;         // +0x19c  seconds since the shot started to build [inferred]
    float         m_radius;        // +0x1a0  blast radius (2.0f on activate; cull + hit sphere)
    char          _pad1a4[0x1a8 - 0x1a4];   // +0x1a4
    float         m_growth;        // +0x1a8  added to the radius every step once fired; 1.2f, shrinks by 2% a step [inferred]
    float         m_brightness;    // +0x1ac  0..1, scales the colours and the damage [inferred]
    int           m_stage;         // +0x1b0  0 idle, 2 on fire
    int           m_release;       // +0x1b4  2 while the button is held, 1 let go after a second, 0 let go before [inferred]
    int           m_i1b8;          // +0x1b8  zeroed on activate. TODO
    int           m_hit[MOST_RACERS]; // +0x1bc  per-racer "already shocked this discharge" (gpRaceData order)
    cRenderGroup *m_renderGroup;   // +0x1dc  effect render group (ShutDownObject deletes it)
    cMaterial    *m_materialData;  // +0x1e0  the record behind m_material, looked up by GenerateVertices [inferred]
    int           m_material;      // +0x1e4
    int           m_texture2;      // +0x1e8
    int           m_texture1;      // +0x1ec
    sColour       m_ambient;       // +0x1f0  the material's first two colour groups at full brightness [inferred]
    sColour       m_diffuse;       // +0x200
    cBGRA         m_colourA;       // +0x210  the blast ring's inner and
    cBGRA         m_colourB;       // +0x214  outer colour
    Vector        m_centre;        // +0x218  ball centre (snapshotted from the owner's mobile on fire)
    Vector        m_rotation;      // +0x224  ball rotation angles (RenderDirectly) [inferred]
    Vector        m_rotationStep;  // +0x230  added to m_rotation every step [inferred]
    Quaternion    m_orientation;   // +0x23c  set to the identity by InitialiseObject, not read anywhere found yet [inferred]
    cSoundEffect *m_soundA;        // +0x24c  the blast
    cSoundEffect *m_soundB;        // +0x250  the early release
    cSoundEffect *m_fireSink;      // +0x254  looping fire sound/effect: slot 13 on fire, StopSound'd on shutdown

    cWeaponThunderBall(sInitLegoWeapon *init);   // 0x0048e4f0 (PS2 __ct__18cWeaponThunderBallFP15sInitLegoWeapon)
    virtual ~cWeaponThunderBall();      // 0x0048e550 (+ ??_G 0x0048e530 + adjustor thunk 0x0048fd20)
    void  InitialiseObject();           // 0x0048e570 (PS2 0x00300940, slot 4)
    void  ShutDownObject();             // 0x0048efc0 (slot 7 teardown)
    void  UseWeapon();                  // 0x0048f0d0 (PS2 cWeaponThunderBall::UseWeapon)
    // 0x0048f060, 0x63 bytes. ORACLE-ATTESTED: ActivateWeapon__18cWeaponThunderBallFP10cLegoRacer
    // (PS2 0x003016c0). Base activate, then seed the two beam colours @+0x210/+0x214, the 2.0f @+0x1a0
    // and two zeroed counters.
    void  ActivateWeapon(cLegoRacer *racer);   // 0x0048f060
    // 0x0048f190, 0x34 bytes. ORACLE-ATTESTED in LR2.MAP under Weapon ThunderBall.cpp. Raise the bit-3
    // hide/sleep flag @+8 with the literal never-taken re-test and its dead 0x2000000 follow-up (the
    // BrickBuilder idiom), run the cLegoWeapon base deactivate, then clear the counter @+0x1b0.
    void  DeactivateWeapon();                  // 0x0048f190
    virtual int   GetObjectSize() { return 0x258; }              // 0x0048e510 (PS2 GetObjectSize; ICF fold w/ cKillSphereSupervisor) return 0x258
    float GetTotalWeaponEffectTime();   // 0x0048e520 (PS2 GetTotalWeaponEffectTime) m_ThunderBuildTime + m_ThunderFireTime
    int   UpdateObject(float dt);       // 0x0048f1d0 (PS2 0x00301890, slot 6)
    void  GenerateVertices(float radius, int mode);   // 0x0048f850 (PS2 0x00302210)
    void  SetBrightness(float brightness);            // port: from GenerateVertices
    void  SpreadShellToSubFrame();                    // port: the size of the shell between two steps
    int   RadiusCollisionCheck(int stage, int damage);   // 0x0048f710 (PS2 0x302050)
    void  RenderDirectly(void *ctx);    // 0x0048fc80 (PS2 0x003026f0)
    void  Render();                     // 0x0048fbf0 (PS2 Render__18cWeaponThunderBallFv 0x302670)
};
LR2_CHECK(sizeof(cWeaponThunderBall) == 0x258 + MORE_RACERS * 4);

#endif // WEAPONTHUNDERBALL_H
