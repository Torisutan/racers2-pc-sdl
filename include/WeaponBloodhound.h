// Weapon Bloodhound.cpp — cWeaponBloodhound. PS2 twin Weapon Bloodhound.cpp / cWeaponBloodhound. Stringless cLegoWeapon subclass anchored by GetObjectSize
// = `mov eax,0x4f0; ret` (unique @0x004819d0). See [[legoweapons-subsystem]].

#ifndef WEAPONBLOODHOUND_H
#define WEAPONBLOODHOUND_H
#include "LayoutCheck.h"

#include "Renderer.h"   // cRenderer spine + the attested singleton gpRenderer (0x00549dfc)

#include "LegoWeapon.h"   // cLegoWeapon base -- ShutDownObject PC 0x00451be0 (5-byte tail-jump to the folded base body 0x004bcef0), PS2 0x002e7a40

#include "SoundInterface.h"   // cSoundInterface::GetSoundSystem + StopSound (slot 15) — ShutDownObject stops 3 sounds

struct cLegoRacer;

// ShutDownObject callees (declared-only, reloc-masked): render-obj un-shadow + the renderer texture unload.
#include "RenderObject.h"   // cRenderObject (SetShadowable 0x004aa260, PS2-attested)   // 0x004aa260 cRenderObject::SetShadowable

#include "SoundEffect.h"   // cSoundEffect: StartSound (slot 13) / StopSound (slot 14)

#include "BGRA.h"
#include "RenderQuad.h"   // sRenderTri
#include "FlareFX.h"   // cEffectFlares::StopFlare 0x00477350 (the trail flare, g_effectsManager->flares)

extern sInitLegoWeapon DefaultLWBloodhoundInit;   // 0x00573580

struct cWeaponBloodhound : cLegoWeapon {
    static const cBGRA m_EngineColour;    // 0x005737b4
    // LR2.MAP: .rodata cWeaponBloodhound::m_LaunchTime (PS2 0x0038c038); PC .rdata.
    static const float m_LaunchTime;      // 0x0053356c
    static const float m_LaunchStartVel;  // 0x00533570  this and the names below: LR2.MAP, unused
    static const float m_LaunchVelStep;   // 0x00573228
    static const float m_MaxEngineFlare;  // 0x00533574
    static const float m_FlareStartTime;  // 0x00573790
    static const float m_MaxFlyTime;      // 0x00533578
    static const float m_MaxSpeed;        // 0x0053357c
    static const float m_MinSpeed;        // 0x00533580
    static const float m_AccelVal;        // 0x00533584
    static const float m_StrikeRangeSQ;   // 0x00533588
    static const float m_MinFlyTime;      // 0x0053358c
    static const Vector m_FlareOffset;    // 0x005736f8  LR2.MAP
    // OWN DATA (03.12.2026, raw cleanup). Object size 0x4f0 (GetObjectSize). Offsets read off the PC bodies
    // (== PS2 twins); names [inferred]. The gaps are not touched by any reconstructed body yet.
    // Render 0x00482b00 reads one entry as x and the entry two further on as y (a quarter turn).
    float       m_burstCos[16];           // +0x194  two turns of a circle of radius 0.28, in eighths [inferred]
    float       m_time;                   // +0x1d4  seconds in the current phase [inferred]
    // UpdatePhysics 0x004829a0 (PS2 twin): while launching, the missile's velocity is the owner's vehicle
    // velocity plus speed * direction. [inferred names]
    float       m_launchSpeed;            // +0x1d8
    Vector      m_launchDir;              // +0x1dc
    int         m_flareSlot;              // +0x1e8  cEffectFlares slot of the trail flare, -1 = none
    float       m_enginePower;            // +0x1ec  0..1, fades the engine in: sound volume and burst [inferred]
    float       m_flicker;                // +0x1f0  m_enginePower times a random 0.7..1 [inferred]
    int         m_newBurst;               // +0x1f4  set by UpdateObject: Render picks new burst textures [inferred]
    sRenderTri  m_burst[8];               // +0x1f8  the engine burst triangles [inferred]
    int         m_textures[3];            // +0x4b8..+0x4c0 tracking textures (unloaded high index first)
    struct cAISection *m_section;         // +0x4c4  where the hound is on the racing line [inferred]
    int         m_sectionNode;            // +0x4c8  [inferred]
    cLegoRacer *m_huntTarget;             // +0x4cc  the racer being hunted (0 = none)
    Vector      m_flyTarget;              // +0x4d0  the point FlyTowardsPoint last steered to [inferred]
    float       m_speed;                  // +0x4dc  [inferred]
    char        _pad4e0[0x4e4 - 0x4e0];   // +0x4e0
    cSoundEffect *m_soundA;               // +0x4e4  "Launch"
    cSoundEffect *m_trail;                  // +0x4e8  trail effect/sound: Stop() on deactivate, StopSound'd
    cSoundEffect *m_soundB;               // +0x4ec  "Explode"

    // 0x00483460 (PS2 CollisionCallBack__17cWeaponBloodhoundFP14cCollisionInfoR16cPhysicsCollInfo). OVERRIDE
    // of the cMobilePhysics slot-15 virtual (secondary vtable 0x00533590 +0x3c): `this` = the +0x58
    // subobject. Was a TU-local `cBloodhoundCollisionIface` view until 30.11.2026.
    void CollisionCallBack(struct cCollisionInfo *info, struct cPhysicsCollInfo &coll);   // 0x00483460
    // Secondary (cMobilePhysics) vtable 0x00533590, slots 11/12 -> the `@88@` thunks 0x00483510 /
    // 0x00483520, attested by LR2.MAP as @88@UpdatePhysics__17cWeaponBloodhoundFv /
    // @88@PreparePhysics__17cWeaponBloodhoundFv. Both occur ONCE in .rdata, so the attribution is
    // unambiguous. Declared-only: the real bodies (0x004829a0 / 0x004828f0, which also occupy PRIMARY
    // slots 8/9) are not reconstructed, and each thunk's jmp operand is a masked reloc.
    virtual int UpdatePhysics();     // 0x004829a0 (PS2 UpdatePhysics__17cWeaponBloodhoundFv); secondary slot 11 -> @88@ thunk 0x00483510
    virtual int PreparePhysics();    // secondary slot 12 -> @88@ thunk 0x00483520
    // The steering limits, worked out by the ctor: the cosine and sine of 4 and of 8 degrees. Names from LR2.MAP
    // (.sbss); which of the four PC words is which is [inferred] from their order.
    static float m_BestAngleDot;          // 0x005737b8
    static float m_BestAngleRemainder;    // 0x005737bc
    static float m_FastAngleDot;          // 0x005737c0
    static float m_FastAngleRemainder;    // 0x005737c4
    cWeaponBloodhound(sInitLegoWeapon *init);   // 0x00481910; oracle __ct__17cWeaponBloodhoundFP15sInitLegoWeapon
    void  InitialiseObject();          // 0x004819f0 (PS2 0x003222b0, slot 4)
    void  ShutDownObject();            // 0x00482100 (slot 7) un-shadow + base + stop 3 sounds + unload 3 textures
    virtual int ReInitialisable() { return 0; }   // slot 5, 0x00403910 (folded)
    void  DeactivateWeapon();          // 0x00482380 (PS2 DeactivateWeapon__17cWeaponBloodhoundFv)
    void  ActivateWeapon(cLegoRacer *racer);      // 0x00482180 (PS2 0x322d80) base activate + cache f190->f60 @+0xf4 + targetting change
    void  UseWeapon();                 // 0x004821d0 (PS2 0x00322dd0, slot 23)
    int   UpdateObject(float dt);      // 0x00482400 (PS2 0x00323130, slot 6)
    void  Render();                    // 0x00482b00 (PS2 0x003238b0, slot 12)
    int   TrackTarget();               // 0x00482de0 (PS2 0x00323d90)
    void  CheckForTargettingChange(int a);        // 0x004827c0 (declared-only; masked reloc)
    int   GetWeaponTarget(cLegoRacer *&racer);    // 0x004834c0 (PS2 0x003245f0, slot 25)
    int   AttackTarget();                         // 0x00483030 (PS2 0x3240a0)
    void  FlyTowardsPoint(struct Vector &to, int mode);   // 0x00483110 (PS2 0x003241b0)
    virtual int   GetObjectSize() { return 0x4f0; }              // 0x004819d0 (PS2 cWeaponBloodhound::GetObjectSize) -- return 0x4f0
    float GetTotalWeaponEffectTime();   // 0x004819e0 (PS2 cWeaponBloodhound::GetTotalWeaponEffectTime) sum of 1 static float(s)
};
LR2_CHECK(sizeof(cWeaponBloodhound) == 0x4f0);

#endif // WEAPONBLOODHOUND_H
