#ifndef LR2_LEGOBERGRACER_H
#define LR2_LEGOBERGRACER_H
#include "LayoutCheck.h"

#include "LegoRacer.h"   // cLegoRacer spine -- the real base ShutDownObject (0x00448f40)
#include "WalkerSkeleton.h"   // cWalkerSkeleton -- cBergSkeleton's base (ctor 0x00452460)

// Lego Berg Racer.cpp — cLegoBergRacer (the "berg"/snow racer variant vehicle). PS2 oracle: Lego Berg
// Racer.cpp / cLegoBergRacer (LR2.MAP). PC cluster ~0x0043e5xx-0x0043e9xx. Trivial state/accessor leaves;
// reconstructed with this-offset casts (large vehicle object; no full layout).
//
// Fields (PC; note PS2 has the physics sub-object ptr @+0x1f8, PC @+0x1f4 -- a layout diff, the operation
// is identical so the names hold): mode/anim-state @+0xdc; a physics/contact sub-object ptr @+0x1f4 whose
// +0x2ac subfield is the surface normal and +0x2dc the last ground contact.

// Class STATIC data members, named from the PS2 oracle's symbol table (m_IdleToRunFade__14cLegoBergRacer
// et al in Lego Berg Racer.cpp). Declared-only -- every use is a reloc-masked global read.
// All four are CONSECUTIVE on PC and in the ORACLE'S OWN LISTED ORDER, which is itself corroboration:
//   m_MinRunScale      @0x00531310   lower run-scale clamp; dropping below it returns the racer to STANDING
//   m_MaxRunScale      @0x00531314   upper run-scale clamp
//   m_RunScaleAddition @0x00531318   per-frame run-scale delta (scaled x3 braking / x0.2 coasting)
//   m_IdleToRunFade    @0x0053131c   idle<->run anim-blend fade rate per second

struct sInitLegoRacer;   // the racer init descriptor (ctor argument); layout not needed here
struct sInitSkeleton;    // the skeleton init descriptor; also fwd-declared in Skeleton.h/WalkerSkeleton.h

struct cAnimMaster;
struct cBergSkeleton;

// LAYOUT 02.12.2026 (raw cleanup): a real cLegoRacer subclass (flat spine, 0x1f4). Own fields from
// InitialiseObject 0x0043e100 and the mode ticks. PS2 reads each own field +4 higher. Names [inferred].
struct cLegoBergRacer : cLegoRacer {
    cBergSkeleton *m_skeleton;     // +0x1f4  the berg skeleton (created by InitialiseObject; its +0x39c links back)
    cAnimMaster   *m_animMaster;   // +0x1f8  = m_skeleton->m_animMaster (copied by InitialiseObject)
    int            m_idleAnimId;   // +0x1fc  FindAnimationID("IDLE_LOOP") -> anim slot 0
    int            m_i200;         // +0x200  TODO
    int            m_runAnimId;    // +0x204  FindAnimationID("RUN_LOOP")  -> anim slot 1
    char           _pad208[0x214 - 0x208];   // +0x208  no access modelled
    Vector         m_v214;         // +0x214  zeroed by InitialiseObject; meaning TODO
    float          m_runScale;     // +0x220  run animation speed (ModeRunning; m_MinRunScale..m_MaxRunScale)
    float          m_runBlend;     // +0x224  idle->run blend weight [0,1]

    // 0x0043e0e0 (oracle __ct__14cLegoBergRacerFP14sInitLegoRacer) -- run the cLegoRacer base ctor
    // (0x004484b0) then install this class's vtable at +0x00. Takes the descriptor by POINTER, which is
    // the oracle's own spelling.
    cLegoBergRacer(sInitLegoRacer *init);   // 0x0043e0e0

    static const float m_MinRunScale;      // 0x00531310
    static const float m_MaxRunScale;      // 0x00531314
    static const float m_RunScaleAddition; // 0x00531318
    static const float m_IdleToRunFade;    // 0x0053131c

    void ModeRunning(float dt);    // 0x0043e5c0 (PS2 0x003608e0) running mode tick
    // 0x0043e370 (oracle UpdateObject__14cLegoBergRacerFf, Lego Berg Racer.cpp) -- cObject per-frame tick.
    // Returns the base cLegoRacer::UpdateObject result unchanged (`ret 4`, value parked in EDI).
    int  UpdateObject(float dt);   // 0x0043e370
    // 0x0043e100 (oracle InitialiseObject, Lego Berg Racer.cpp) -- cObject bring-up: create the berg
    // skeleton on first call, wire it up, resolve the two animations, and run the base racer init.
    virtual int  GetObjectSize() { return 0x228; }       // folded onto 0x00445f30 (PS2 multidef)
    void InitialiseObject();       // 0x0043e100

    void SetOrientation(const Quaternion &q, int update);  // 0x0043e710 (PS2 0x00360b90)
    void SetDefaultMode();         // 0x0043e4a0 (PS2 0x00360770) back to on-foot/standing
    // cLegoRacer pure-virtual overrides (slots 23..32) the class lacked (open item racer-subclass-overrides,
    // closed 15.12.2026). PS2 __vt slot names + PC vtable 0x005313c4 (tools/vtable_pair.py). Declared-only.
    void SetPosition(const Vector &pos, int update);                     // slot 23  0x00446640 ICF w/ mech (PS2 0x00360ae0)
    void RepairRacer();                                                  // slot 25  0x004038d0 ICF stub (PS2 0x00361010)
    void HitThePits(float dt);                                           // slot 26  0x00403930 ICF stub (PS2 0x00361020)
    void TurboBoost(float amount);                                       // slot 27  0x004ef550 ICF (PS2 0x00360ad0)
    void StopPlayerMoving(int stop);                                     // slot 29  0x004ef550 ICF (PS2 0x00360aa0)
    void KillPlayerMotion();                                             // slot 30  0x00479030 ICF stub (PS2 0x00360ab0)
    void SetIgnorePlayerInputs(int ignore);                              // slot 31  0x00446630 (PS2 0x00360ac0)
    void HitRacerWithWeapon(int weapon, float strength, void *source);   // slot 32  0x004c1d20 (PS2 0x00360c20)
    void ChangeBergMode(int mode); // 0x0043e480 (PS2 ChangeBergMode__14cLegoBergRacerFi) mode dispatcher
    void ModeStanding(float dt);   // 0x0043e510 (PS2 0x00360830) idle mode tick
    void InitModeRunning();       // 0x0043e5b0  mode@+0xdc = 10
    void InitModeStanding();      // 0x0043e500  mode@+0xdc = 9
    const Vector &GetSurfaceNormal();      // 0x0043e9c0  &(subobj@+0x1f4)->[+0x2ac]
    const Vector &GetLastGroundContact();  // 0x0043e9b0  &(subobj@+0x1f4)->[+0x2dc]
    void ShutdownFootsteps();     // 0x0043e980 (PS2 0x360f20)  stop the footstep sound
    void SetupFootsteps();        // 0x0043e770 (PS2 0x00360c40) create the looping footstep sound
void ShutDownObject();        // 0x0043e330 (PS2 0x00360490) cObject vtable slot 7
};

// cBergSkeleton -- the berg racer's skeleton (LR2.MAP files its methods under Lego Berg Racer.cpp, e.g.
// cBergSkeleton::~cBergSkeleton at PS2 0x00360510). REAL CLASS since 02.12.2026: `cBergSkeleton :
// cWalkerSkeleton` -- its ctor 0x0043e0c0 calls cWalkerSkeleton::cWalkerSkeleton 0x00452460 and installs the
// primary (+0x00) and MI secondary (+0x58) vtables, which is exactly what a derived ctor emits. Size 0x3a0
// (InitialiseObject's `push 3a0h` new) = cWalkerSkeleton 0x39c + the racer back-link. Twin of cMechSkeleton.
struct cBergSkeleton : cWalkerSkeleton {
    virtual int  GetObjectSize() { return 0x3a0; }       // folded onto 0x00445ee0 (PS2 multidef)
    // 0x0043e0c0 (oracle __ct__13cBergSkeletonFR13sInitSkeleton) -- takes the descriptor by REFERENCE.
    cBergSkeleton(sInitSkeleton &init);                         // 0x0043e0c0
    // 0x0043e450 (PS2 SpecialCameraControl__13cBergSkeletonFP7cCameraRi 0x00360740, 0x30). `ret 8`,
    // returns 1. Forwards both arguments to cLegoRacer::ProcessNormalRacerCamera 0x00449750 with a fixed
    // pitch and speed.
    int SpecialCameraControl(struct cCamera *cam, int &mode);   // 0x0043e450
    virtual void ProcessMessage(String24 &msg, void *data);   // slot 15, 0x00489970 (folded)

    cLegoBergRacer *m_racer;   // +0x39c  back-link set by cLegoBergRacer::InitialiseObject; read by
                               //         SpecialCameraControl
};
LR2_CHECK(sizeof(cBergSkeleton) == 0x3a0);
LR2_CHECK(offsetof(cLegoBergRacer, m_skeleton) == 0x1f4);
LR2_CHECK(offsetof(cLegoBergRacer, m_runBlend) == 0x224);

#endif // LR2_LEGOBERGRACER_H
