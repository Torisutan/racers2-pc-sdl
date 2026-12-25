// Golden Brick.cpp - cGoldenBrick. PS2 twin Golden Brick.cpp / cGoldenBrick. Anchored by GetObjectSize = `mov eax,0x128; ret`
// (unique @0x0043b540, single vtable ref -> no ICF fold). GetObjectSize sweep. See [[legoweapons-subsystem]].

#ifndef GOLDENBRICK_H
#define GOLDENBRICK_H
#include "LayoutCheck.h"

#include "RenderObject.h"    // cRenderObject
#include "LegoBricks.h"   // cGeneralStatic spine -- the real base teardown (PC 0x004bcef0, PS2 0x00303170)

#include "ClassRegistration.h"   // cClassRegistration base
#include "Renderer.h"        // cRenderer::UnloadTexture (0x4c0ee0)
#include "Particles.h"       // gParticleManager + FreeParticle (0x4bd590)
#include "MemorySystem.h"    // cMemorySystem::GetMemorySys (0x4a3ed0) / FreeMemory (0x4a4150)
#include "AwardDisplay.h"    // sModelTracker gModelTracker (0x579168) + DeleteModel (0x4a7a70)

struct sInitGoldenBrick;

// A shutdown-able sub-object (@+0xc4): only vtable slot 0 (the scalar-deleting dtor) is vcalled with flag 1.
struct cModel;

// cGoldenBrick — a collectable golden-brick game object (cObject subclass in retail; modelled flat here
// since the factory/size goldens never touch the base). m_name (+0x10) ends in a digit '1'-'3' giving the
// hidden-slot index; cStoryManager reads it + calls GoldenBrickCollected. Extended 2026-07-18 to absorb
// the StoryControl.h consumer copy (was a thin dup). Size/ctor goldens use literals, so fields are inert.
// **REAL BASE 2026-08-14 (tick 20s):** retail is `cGoldenBrick : cGeneralStatic`, and the layout proves it --
// sizeof(cGeneralStatic) is 0xb4 and the ctor's first own-field store is at exactly +0xb4, the last at +0x124
// (+4 = 0x128 = GetObjectSize). Was modelled flat (`char _pad[0x10]; char m_name[1];`), which forced the base
// ctor to be spelled as an explicit `Construct(...)` call in the ctor BODY. The brick name at +0x10 lives
// inside the cObject subobject; its one consumer (StoryControl.cpp) now reaches it by offset.
struct cGoldenBrick : cGeneralStatic {
    static const int m_NumShards;          // 0x00530ec0  these five: LR2.MAP, unused
    static const float m_ShardRotSpeed;    // 0x00530ec4
    static const float m_ShardRadius;      // 0x00530ec8
    static const float m_ShardOffsetY;     // 0x00530ecc
    static const float m_ShardTiltAngle;   // 0x0056cc00
    static const float m_ShardBounceFreq;       // LR2.MAP, unused
    static const float m_ShardBounceSize;       // LR2.MAP, unused
    static const float m_ShardBounceDeltaAng;   // LR2.MAP, unused
    int  m_state;                           // +0xb4  fade state (StartFade)
    float m_alpha;                          // +0xb8  fade alpha (StartFade: 1.0 in, 0 out)
    cModel *m_models[2];                    // +0xbc  cached models (ShutDownObject deletes [1] then [0], PS2 shape)
    cRenderObject *m_shardObject;           // +0xc4  owned; RenderShard draws with it [inferred]
    Quaternion m_shardOrient;               // +0xc8  place of the first shard on the ring [inferred]
    Quaternion m_shardStep;                 // +0xd8  from one shard to the next [inferred]
    Quaternion m_shardTurn;                 // +0xe8  how far the ring turns each frame [inferred]
    Quaternion m_shardSpin;                 // +0xf8  turn of each shard about itself [inferred]
    float m_bobAngle;                       // +0x108  [inferred]
    float m_emitTimer;                      // +0x10c  physics ms banked toward the next sparkle [inferred]
    float m_emitInterval;                   // +0x110  ms between sparkles [inferred]
    int  m_nextParticle;                    // +0x114  ring cursor into m_particles [inferred]
    int  m_numParticles;                    // +0x118  (PS2 ShutDownObject loop bound)
    struct cParticle **m_particles;         // +0x11c  memory-system block of particle pointers
    int  m_texture;                         // +0x120  texture handle (UnloadTexture)
    int  m_124;                             // +0x124

    cGoldenBrick(sInitGoldenBrick &init);   // 0x0043b4e0 [declared-only ctor; masked reloc]
    virtual int  GetObjectSize() { return 0x128; }                   // 0x0043b540 (PS2 cGoldenBrick::GetObjectSize) -- return 0x128
    void GoldenBrickCollected();            // 0x0043c190  forward to StartFade(0) (fade the brick out)
    void StartFade(int fade);               // 0x0043c140  fade in (fade!=0) or out (fade==0): sets state @+0xb4 + alpha @+0xb8
    // ORACLE-ATTESTED t322 (was the invented `FadeVisHelper`): LR2.MAP has
    // `SwitchVisOnOff__12cGoldenBrickFi (func,global) found in Golden Brick.cpp`, PS2 0x00352400 size 0xD0.
    // **THIS ADDRESS IS AN ICF FOLD**: the oracle ALSO has SwitchVisOnOff__12cBonusVortexFi (Bonus Vortex.cpp,
    // PS2 0x00362690) at the SAME SIZE 0xD0, and only one PC body survives. Both classes' method is named
    // SwitchVisOnOff, which is exactly why they folded. The row lives on the cBonusVortex side
    // (src/bonusgame/BonusVortex.cpp, inside that contiguous /Gy- cluster); this stays declared-only.
    void SwitchVisOnOff(int on);            // 0x00439b50 [declared-only; ICF fold, see BonusVortex.cpp]
    void InitialiseObject();                // 0x0043b550 (PS2 0x003513a0, slot 4)
    void ShutDownObject();                  // 0x0043b8c0 (slot 7 teardown)
    int  UpdateObject(float dt);            // 0x0043b980 (PS2 0x00351890, slot 6)
    void Render();                          // 0x0043bce0 (PS2 0x00351d90, slot 12)
    void RenderDirectly(void *ctx);         // 0x0043bee0 (PS2 0x00352040, slot 13)
    void RenderShard(const Vector &pos, const Quaternion &orientation, cModel *model);  // 0x0043c060 (PS2 0x003522d0)
    int  PreventCollisionImpulse(cCollisionInfo *info);   // 0x0043c100 (PS2 0x003523a0, secondary slot 13)
    void CalculateRotationQuat(Quaternion &quat, const Vector &axis, float angle);   // 0x0043c1a0 (PS2 0x003525d0)
};

// Layout assertion: the real base plus the own-field span must reproduce GetObjectSize's 0x128 exactly.
LR2_CHECK(sizeof(cGoldenBrick) == 0x128);

// cRegisterGoldenBrick — the object-registry factory for cGoldenBrick (PS2 cRegisterGoldenBrick, Golden Brick.cpp).
struct cRegisterGoldenBrick : cClassRegistration {
    cRegisterGoldenBrick() : cClassRegistration("cGoldenBrick") {}   // inlined in the start-up code 0x0043b490
    void *MakeGameObj(int version, void *initData);   // 0x0043b4b0  new(0x128) + cGoldenBrick ctor
};

// Compiler-emitted vtables: address claims only (reloc_target_check); no code reads them.
extern int cGoldenBrick_vt;     // 0x00530f3c  primary vtable (scalar-deleting dtor)
extern int cGoldenBrick_vt58;   // 0x00530eec  secondary interface vtable @+0x58

// Registration pointer(s) the engine/game link pass calls GetVersionNum (vtable slot 2) through.
// NAMES ATTESTED: LR2.MAP .sdata pRegisterX; PC slot value read from the image = &gRegisterX.
extern cClassRegistration *pRegisterGoldenBrick;   // 0x00541e68  (Golden Brick.cpp)

#endif // GOLDENBRICK_H
