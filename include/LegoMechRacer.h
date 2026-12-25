#ifndef LR2_LEGOMECHRACER_H
#define LR2_LEGOMECHRACER_H
#include "LayoutCheck.h"

#include "LegoRacer.h"   // cLegoRacer spine -- the real base ShutDownObject (0x00448f40)
#include "WalkerSkeleton.h"   // cWalkerSkeleton -- cMechSkeleton's base (ctor 0x00452460)

// Lego Mech Racer.cpp — cLegoMechRacer (the "mech" walker racer variant). PS2 oracle: Lego Mech Racer.cpp /
// cLegoMechRacer (LR2.MAP). PC cluster ~0x004464xx. Trivial mode-state leaves (twin of cLegoBergRacer's
// InitMode pair; the mode-enum value differs per vehicle: mech = 7/6, berg = 10/9). this-offset casts.

struct sInitLegoRacer;   // the racer init descriptor (ctor argument); layout not needed here

struct cAnimMaster;
struct cMechSkeleton;

// LAYOUT 02.12.2026 (raw cleanup): a real cLegoRacer subclass (flat spine, 0x1f4), size 0x228
// (GetObjectSize). Same own-field layout as the cLegoBergRacer twin. Names [inferred].
struct cLegoMechRacer : cLegoRacer {
    cMechSkeleton *m_skeleton;     // +0x1f4  the mech walker skeleton (its +0x39c links back)
    cAnimMaster   *m_animMaster;   // +0x1f8  the skeleton's anim master (ModeStanding drives slots 0/1)
    int            m_idleAnimId;   // +0x1fc  FindAnimationID("IDLE_LOOP") -> anim slot 0
    int            m_i200;         // +0x200  TODO
    int            m_runAnimId;    // +0x204  FindAnimationID("SUPERRUN_LOOP") -> anim slot 1
    char           _pad208[0x214 - 0x208];   // +0x208  no access modelled
    Vector         m_v214;         // +0x214  zeroed by InitialiseObject; meaning TODO
    float          m_runScale;     // +0x220  anim slot 1 speed
    float          m_standBlend;   // +0x224  stand->run blend weight, decays to 0 in ModeStanding

    // 0x00445ef0 (oracle __ct__14cLegoMechRacerFP14sInitLegoRacer, PS2 0x0032fc40 size 0x34 -- the FIRST
    // function in Lego Mech Racer.cpp). Run the cLegoRacer base ctor (0x004484b0) and install this class's
    // vtable (0x0053175c) at +0x00. Single inheritance: one vptr, no MI secondary.
    cLegoMechRacer(sInitLegoRacer *init);   // 0x00445ef0
    void InitialiseObject();       // 0x00445f40 (PS2 0x0032fc80), vtable slot 4
    int  UpdateObject(float dt);   // 0x004461e0 (PS2 0x00330070), vtable slot 6
    virtual int  GetObjectSize() { return 0x228; }       // 0x00445f30 (vtable slot 20) -- return 0x228 (PS2 0x22c, racer -4)
    void InitModeRunning();     // 0x004464c0  mode@+0xdc = 7
    void InitModeStanding();    // 0x00446410  mode@+0xdc = 6
    // 0x004463b0 (PS2 0x003302d0, 0x54). ORACLE-ATTESTED. Reset to the default (standing) mode: copy the
    // racer's orientation quaternion out through vtable slot 22, hand it to the walker skeleton @+0x1f4,
    // swap the current mobile from @+0x1e8 to @+0x1f4, then run the standing mode leaf.
    void SetDefaultMode();      // 0x004463b0
    // cLegoRacer pure-virtual overrides (slots 23..32) the class lacked (open item racer-subclass-overrides,
    // closed 15.12.2026). PS2 __vt slot names + PC vtable 0x0053175c (tools/vtable_pair.py). Declared-only.
    void SetPosition(const Vector &pos, int update);                     // slot 23  0x00446640 (PS2 0x00330630)
    void SetOrientation(const Quaternion &q, int update);                // slot 24  0x0043e710 ICF w/ berg (PS2 0x003306e0)
    void RepairRacer() {}                                                  // slot 25  0x004038d0 ICF stub (PS2 0x003317c0)
    void HitThePits(float /*dt*/) {}                                           // slot 26  0x00403930 ICF stub (PS2 0x003317d0)
    void TurboBoost(float amount);                                       // slot 27  0x004ef550 ICF (PS2 0x00330620)
    void StopPlayerMoving(int stop);                                     // slot 29  0x004ef550 ICF (PS2 0x003305f0)
    void KillPlayerMotion();                                             // slot 30  0x00479030 ICF stub (PS2 0x00330600)
    void SetIgnorePlayerInputs(int ignore);                              // slot 31  0x00446630 (PS2 0x00330610)
    void HitRacerWithWeapon(int weapon, float strength, void *source);   // slot 32  0x004466b0 (PS2 0x00330770)
    // 0x00446420 (PS2 0x00330340, 0xd4). ORACLE-ATTESTED. The per-frame standing state: request the
    // running mode when the control edge asks for it, decay the stand-blend @+0x224 toward zero, and push
    // the two animation blends into the walker's anim master @+0x1f8.
    void ModeStanding(float dt);   // 0x00446420
    void ModeRunning(float dt);    // 0x004464d0 (PS2 0x00330430)
    static const float m_MinRunScale;      // 0x005316a8 (LR2.MAP)  the mech twins of the four cLegoBergRacer statics, same order
    static const float m_MaxRunScale;      // 0x005316ac (LR2.MAP)
    static const float m_RunScaleAddition; // 0x005316b0 (LR2.MAP)
    static const float m_IdleToRunFade;    // 0x005316b4 (LR2.MAP)
    // 0x00446380 [declared-only; ORACLE NAME UNRESOLVED]. A one-argument mode setter this class calls with
    // 7 (= the running mode InitModeRunning writes). It is NOT the oracle's neighbouring
    // cLegoMechRacer::SetDefaultMode(), which takes no arguments. Named Fn446380 by address, per the
    // cResMgr::Fn4be860 convention, until the oracle pins it.
    void ModeJumping(float dt);    // 0x004ef550 empty; shares its `ret 4` with other empty bodies
    void SetupFootsteps();         // 0x00446790 (PS2 0x00330930)
    void ChangeMechMode(int mode); // 0x00446380 (LR2.MAP)
    void InitModeJumping();     // 0x00446620  mode@+0xdc = 8
    void ShutdownFootsteps();   // 0x00447120  stop the 6 mech footstep sounds
    void ShutDownObject();      // 0x00446180 (PS2 0x0032ff20) cObject vtable slot 7
};

struct String24;

// cMechSkeleton -- the mech racer's walker skeleton (LR2.MAP: Lego Mech Racer.cpp). REAL CLASS since
// 02.12.2026 (moved from a TU-local flat view): `cMechSkeleton : cWalkerSkeleton`, exactly the cBergSkeleton
// twin -- its ctor 0x00445ec0 calls cWalkerSkeleton::cWalkerSkeleton 0x00452460 and installs primary 0x00531708
// + MI secondary 0x005316b8 (+0x58), which a derived ctor emits by itself.
struct cMechSkeleton : cWalkerSkeleton {
    virtual int  GetObjectSize() { return 0x3a0; }       // folded onto 0x00445ee0 (PS2 multidef)
    cMechSkeleton(sInitSkeleton &init);                         // 0x00445ec0
    // 0x004466c0 (PS2 ProcessMessage__13cMechSkeletonFR8String24Pv 0x330790). cObject slot 15 override.
    void ProcessMessage(String24 &msg, void *param);            // 0x004466c0
    // 0x00446350 (PS2 SpecialCameraControl__13cMechSkeletonFP7cCameraRi 0x003302a0). `ret 8`, returns 1.
    int  SpecialCameraControl(struct cCamera *cam, int &mode);  // 0x00446350

    cLegoMechRacer *m_racer;   // +0x39c  back-link to the owning racer (SpecialCameraControl)
};
LR2_CHECK(sizeof(cMechSkeleton) == 0x3a0);
LR2_CHECK(sizeof(cLegoMechRacer) == 0x228);   // GetObjectSize 0x00445f30

extern sInitSkeleton MechInitSkel;   // 0x0056e2a0 (also the Boss-Mech actor's spawn descriptor)

#endif // LR2_LEGOMECHRACER_H
