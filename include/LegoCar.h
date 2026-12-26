// Lego Car.cpp — cLegoCar. PS2 twin Lego Car.cpp / cLegoCar. Anchored by GetObjectSize = `mov eax,0x2d0; ret` (unique @0x00440950,
// single vtable ref -> no ICF fold). GetObjectSize sweep. See [[legoweapons-subsystem]].

#ifndef LEGOCAR_H
#define LEGOCAR_H
#include "LayoutCheck.h"

struct sInitLegoCar;
struct cLegoRacer;

#include "Car.h"   // cCar -- the ATTESTED DIRECT base
#include "WheelData.h"   // sWheelData
#include "FileName.h"    // sFileName -- gLegoWheelModelFileNames' element

// Wheel-model filename table walked by LoadWheelModels: 14 sFileName slots; an empty first byte means "no
// model" (a null handle is stored). Table end = &gLegoWheelModelFileNames[14] (0x0056e098).
// NAME + TYPE from the PS2 MAP: gLegoWheelModelFileNames, 0x700 B (= 14 x 0x80) in Lego Car.cpp. The element is
// an sFileName: PS2 cCarDisplay::Initialise 0x003213b0 and PC 0x0046a2e0 copy one entry by value (0x80-byte
// block, `mov ecx,20h; rep movsd`) into sInitGeneralStatic::modelFile. Defined by Lego Car.cpp (PS2 MAP), so
// declared here (rule 9; moved from CarBuilderManager.h 21.12.2026).
extern sFileName gLegoWheelModelFileNames[14];   // 0x0056d998


// **`cLegoCar : cCar`, ATTESTED 2026-08-07 by DECODING THE CTOR 0x004408a0**, whose base call targets
// 0x004c7c60 = cCar::cCar (identified via the byte-matched cCar::GetObjectSize 0x004c7c90 at slot 20 of the
// vtable that ctor installs). cCar in turn derives from cGeneralMobileFadable -- see Car.h.
//
// EARLIER I HAD THIS WRONG: the vtable shows slot 12 = 0x004bcf60 (cGeneralMobileFadable::Render) inherited
// unchanged, and I read that as `cLegoCar : cGeneralMobileFadable`. A vtable proves ANCESTRY, not a DIRECT
// base -- cCar sits in between. PRIMARY vtable 0x00531604 (slot 20 = 0x00440950 GetObjectSize, unique in
// .rdata), SECONDARY 0x005315b4, thunks at slots 11/12 = 0x00445ba0 / 0x00445bb0.
// REFUTED 2026-10-17 (spine-apply-legocar-csea-lay3): this header used to claim cLegoCar declares NO
// data members of its own. It has 46 distinct this-relative offsets in 0x1b8..0x2d0, 21 of them stored
// by the ctor alone. The own table is now applied below; raw-offset access still works unchanged.
// The ctor's seventeen early stores (racer @+0x1bc ... i_2cc @+0x2cc) are the MEMBER-INITIALIZER list of
// cLegoCar::cLegoCar: t1168 measured that MSVC6 emits member initializers BEFORE the vptr stores, which is
// exactly how retail 0x004408a0 interleaves them (17 stores, vptr stores at 0x00440924, then the wheel loop).
// The former cLegoCarInitSlot member that performed them by raw offset was retired 2026-12-04.

// sInitLegoCar -- the cLegoCar init descriptor (PS2 __ct__8cLegoCarFP12sInitLegoCar 0x2815e0). An sInitCar
// (0x104): the PS2 ctor hands the record unadjusted to cCar(sInitCar*) and then reads only +0x104/+0x108.
// cRegisterLegoCar::MakeGameObj seeds the inherited inertia (sInitMobilePhysics +0x2c = record +0x60) and
// sInitCar::m_f8 before construction. Own field names [inferred].
struct sInitLegoCar : sInitCar {
    cLegoRacer *m_racer;               // +0x104 -> cLegoCar::racer
    struct sBrickCreationWrapper *m_brickSource; // +0x108 -> cLegoCar::brickSource
    const Vector *m_10c;               // +0x10c  cLegoCar::CreateALegoCar stores the address of a static Vector; no reader found

    // [inferred] CreateALegoCar 0x00443360 copies a finished sInitCar in (0x41 dwords), then stores the three words.
    sInitLegoCar(const sInitCar &car, cLegoRacer *racer, sBrickCreationWrapper *brickSource, const Vector *v)
        : sInitCar(car), m_racer(racer), m_brickSource(brickSource), m_10c(v) {}
};
LR2_CHECK(sizeof(sInitLegoCar) == 0x110);   // CreateALegoCar's ObjectFactory size
LR2_CHECK((unsigned)&((sInitLegoCar *)0)->mobilePhysics.inertia == 0x60);
LR2_CHECK((unsigned)&((sInitLegoCar *)0)->m_racer == 0x104);

struct cLegoCar : cCar {
    static const float m_CloseCamDist;              // 0x00531590  these five: LR2.MAP, unused
    static const float m_TurboCamDist;              // 0x00531594
    static const float m_cMaxPitTimer;              // 0x00531598
    static const float m_cMaxPitHumVol;             // 0x0053159c
    static const float m_MinCollisionVelThreshold;  // 0x005315a0
    // TABLE A APPLIED 2026-10-17 (spine-apply-legocar-csea-lay3) from
    // docs/evidence/_audit/layout-legocar-csea-lay3-2026-10-17.md. Extent is PROVEN, not assumed:
    // GetObjectSize 0x00440950 is `mov eax,0x2d0; ret` (row DONE, pc_size 0x6), so sizeof(cLegoCar) must
    // be 0x2d0 -- asserted at compile time immediately after this struct.
    // WHY THE FILLER IS HERE: cCar is a declared-only view that models NO storage. Measured BEFORE this
    // edit: sizeof(cCar) == 0x5C and sizeof(cLegoCar) == 0x60, so the own payload cannot simply be
    // appended -- the compiler would land the first field at +0x5C, not +0x1b8. _ownGap pins it at +0x1b8
    // exactly (0x1b8 - 0x60 = 0x158). Growing the model 0x60 -> 0x2d0 moves no codegen: measured, nothing
    // in src/ or include/ does `new cLegoCar`, `sizeof(cLegoCar)`, or derives structurally from cLegoCar
    // (cLegoRacer is modelled FLAT, not as a subclass), and src/car/LegoCar.cpp reaches fields by cast.
    // !! UNRESOLVED -- READ BEFORE USING THESE OFFSETS (packet U-1). The SECONDARY vtable 0x005315B4 holds
    // 0x00444A00 CollisionCallBack, 0x00444D30 and 0x00445990 UNTHUNKED, while its neighbours 0x00445BA0
    // and 0x00445BB0 are real @88@ thunks. Working hypothesis [INFERRED, NOT CONFIRMED]: the physics
    // system dispatches straight to those unthunked entries, so their bodies receive the INTERIOR pointer
    // (this+0x58, the vptr stored at 0x0044092a) and every [reg+disp] inside them is +0x58 SHIFTED and must
    // NOT be read as a cLegoCar offset. Four reads in 0x00444a00 contradict this table in exactly that way
    // (fld [edi+1C8h] 0x00444ceb on a pointer slot; mov eax,[edi+244h]; fld [eax+30h] 0x00444a1a treating a
    // float slot as a pointer), with EDI provably unreassigned 0x00444a0e..0x00444d11. Needs ONE
    // caller-side check -- who loads ECX for that slot. TODO. Do NOT bend this table to fit those bodies.
    // ** U-1 RESOLVED IN PRINCIPLE 30.11.2026 (cLegoCar raw-cleanup run) -- the table is right, the bodies
    // are secondary-`this` overrides.** An override of a virtual that only the SECONDARY base
    // (cMobilePhysics, slots 13/14/15/19) declares receives `this` = the subobject at +0x58, with no
    // thunk. Every "contradiction" closes with exactly -0x58: PreventCollisionImpulse 0x00444d30 reads
    // [this+0x164] = +0x1bc racer and compares the party against this-0x58 = the car; ZeroKineticEnergy
    // 0x004449a0 walks [this+0x168] = +0x1c0 wheels (which is why the PS2 twin "walks +0x1c0") and zeroes
    // [this+0x19c] = +0x1f4. DONE 30.11.2026: cMobilePhysics slots 13/14/15/19 are named virtuals and
    // ZeroKineticEnergy / PreventCollisionImpulse below are byte-identical overrides written against members.
    // cCar models its own 0x180..0x1b7 fields; cLegoCar's own data starts at +0x1b8.
    // (30.11.2026); the old `_ownGap` filler that stood in for them is gone.
    char  gap_1b8[4];             // +0x1b8..+0x1bb; +0x1b8 has no this-relative access in this compiland (U-4)
    cLegoRacer *racer;             // +0x1bc cLegoRacer* from init+0x104 (0x004408b6); HIGH, and this header
                                  // already relies on "the racer is at +0x1bc"
    struct cLegoWheel *wheels[4]; // +0x1c0..+0x1cc wheel[0..3]; 4-step walks 0x004443c3 / 0x00444481 / 0x004425b1
    sWheelData *kindDescriptor;   // +0x1d0 the player's wheel fitting (sRacePlayerRecord::m_wheelData)
    sPhysicalSurfaceProps *m_surfaceProps; // +0x1d4 InitialiseObject points at racer->m_surfaceFX
    int   m_groundedWheels;       // +0x1d8 computed by SendThatCarToTheFudgeFactory
    int   i_1dc;                  // +0x1dc int counter (0x00443e68/85). U-3: may be a Vector if U-1 flips.
    int   i_1e0;                  // +0x1e0 int counter (0x00443e70..0x00443e78). U-3 as above.
    Quaternion m_airborneOrientation; // +0x1e4, saved when FudgeFactory enters the airborne state
    float f_1f4;                  // +0x1f4 float (fld 0x00442a02) MED-HIGH
    Vector m_airborneForward;     // +0x1f8, saved horizontal correction direction
    int   i_204;                  // +0x204 wheel index/count (BestWheelSpeed 0x00444280, Slip 0x00444311)
    Vector m_seatPos;             // +0x208 the kit's driver seat (sKitData m_seat, copied at 0x00442086); UpdateWheelie [name inferred]
    unsigned int flags_214;       // +0x214 byte-tested for bit 4 (0x00443c01 then test al,4 at 0x00443c0d)
    float f_218;                  // +0x218 float built from racer+0x7c (fstp 0x004423d8) HIGH
    float f_21c;                  // +0x21c float from racer+0x74; read by GetSurfaceGrip 0x00444d8a HIGH
    float f_220;                  // +0x220 float from racer+0x78 (fstp 0x004423ea) HIGH
    float f_224;                  // +0x224 float (0.3f 0x00442071, 5.0f 0x004427a2; ProcessSounds 0x00444e57) HIGH
    int   stateSelector;          // +0x228 switch-A writes 0..6 (0x00440ddd..0x00440e25); read as switch-B
                                  // selector at 0x00444dce
    float f_22c;                  // +0x22c float (fld 0x00442e73) MED
    float f_230;                  // +0x230 zeroed 0x00442464 only; FLOATNESS UNCONFIRMED (U-5)
    Vector v_234;                 // +0x234 the last hit's contact normal, latched by CollisionCallBack 0x00444a00
                                  // (`[edi+0x1dc]` off the +0x58 subobject) together with f_22c/f_230
    float f_240;                  // +0x240 float seeded from the 5.0f pool 0x00531590 (0x00442416); fadd/fsubr
                                  // ladder 0x00443c29..0x00443c57 HIGH
    float f_244;                  // +0x244 float clamped to 1.0f (0x0044248f). NOTE 0x00444a1a reads it AS A
                                  // POINTER -- that is the U-1 shifted-base signature, not evidence against +0x244.
    int   b_248;                  // +0x248 bool 0/1 (0x00440c2c / 0x00440dba); compared at 0x004426eb HIGH
    struct scSphere *wheelRecords[4]; // +0x24c..+0x25b one collision sphere per wheel, made for wheel kinds 1..8
    float bestSpeed;              // +0x25c float best-wheel |speed| for the engine sound: SndCalcBestWheelSpeed
                                  // 0x00444280 stores the float max (fstp) or a plain 0 (cleared 0x0044428d);
                                  // used as a call arg 0x00444dbe. Was `int i_25c` -- retyped 30.11.2026.
    float bestSlip;               // +0x260 float best-wheel slip (fstp 0x0044435a, cleared 0x0044431b) HIGH
    float skidLevel;              // +0x264 skid-sound level: ProcessSounds ramps it 0.1/frame to 0.6 while the best
                                  //        wheel slips >= 3, decays 0.2/frame after (fld/fadd/fcomp -- a FLOAT, was
                                  //        `int i_264`); the skid volume is level + 0.4 [name inferred]
    float f_268;                  // +0x268 float, 1.0f at 0x004450dc (volume/scale) MED-HIGH
    struct cSoundEffect *soundObjects[9]; // +0x26c..+0x28c NINE sound-object pointers, each from a call [edx+44h] in
                                  // InitialiseObject 0x00441cc5..0x00441d69. STORE order is 270,26c,274,278,
                                  // 27c,280,284,288,28c -- so array order is MEMORY order, NOT store order.
                                  // Released in DESCENDING order 0x0044264d..0x004426cb. Class LOW (U-2).
    int   i_290;                  // +0x290 int/flag, ctor zero only -- UNCONFIRMED (U-5)
    struct sBrickCreationWrapper *brickSource; // +0x294 the player's car data (CreateALegoCar 0x00443360 passes
                                  // sRacePlayerRecord::m_carData through sInitLegoCar)
    struct cCarBrickManager *brickManager; // +0x298 cCarBrickManager* -- DetatchAllBricks 0x0043f4a0 via 0x00444565 HIGH
    struct cCarShellManager *shellManager; // +0x29c the car's shell manager: LegoCarBricks.cpp calls DetachBrick /
                                  // AttachBrick on it, CollisionCallBack reads its m_shellSize. Was `int i_29c`
                                  // ("ctor zero only") until 30.11.2026.
    char *sub_2a0;                // +0x2a0 UNCONFIRMED (U-5). CITATION VOID 2026-10-17 (ro1 s4): the lea at
                                  // 0x004421F0 and the three-dword group below it are car->wheels[ebx]+0x294 --
                                  // ESI = [ebp+ebx*4+0x1c0] at 0x004420A2, i.e. a cLegoWheel field (cf.
                                  // cLegoWheel::StoreSubFrameState fadd [esi+0x294] 0x0044BEA0) -- NOT this
                                  // member. That removes the evidence for a sub-record here; it does not
                                  // disprove that +0x2a0 is a car field.
    float f_2a4;                  // +0x2a4 NotifyPitFix 0x00444633 stores its FLOAT argument here (via edx).
                                  // Was `int i_2a4`; retyped 30.11.2026 from that single (float) writer. LOW
    float f_2a8;                  // +0x2a8 float, 0.1f default (0x00444628) HIGH
    float f_2ac;                  // +0x2ac float (fld 0x004445e3, stored 0x00444613) MED
    float f_2b0;                  // +0x2b0 float, fcomp in FixCar, copied to +0x2bc at 0x004445ac MED
    float f_2b4;                  // +0x2b4 float, default 12.0f (0x004423fa) MED-HIGH
    float f_2b8;                  // +0x2b8 float, default 3.0f (0x004423f0); fcomp/fsub at 13 sites HIGH
    float chassisHp;              // +0x2bc float chassis HP (DamageChassis/RepairChassis 0x00444533..0x0044458a) HIGH
    float f_2c0;                  // +0x2c0 float (fstp 0x0044246a; fmul in FixCar) MED
    // +0x2c4/+0x2c8/+0x2cc RETYPED 30.11.2026 from `float v_2c4[3]`: CollisionEffectCallBack 0x00445990 (and its
    // PS2 twin) accumulate the mass-weighted and raw impact into the two floats and store an INT (the
    // surface id, movsx of a short) into +0x2cc.
    float f_2c4;                  // +0x2c4 running mass-weighted impact
    float f_2c8;                  // +0x2c8 running raw impact
    int   i_2cc;                  // +0x2cc last positive surface id from GetSurfacePropsAtPos
                                  // ctor-zeroed (0x00440912/18/1e); read by
                                  // SetFeedback 0x004456c5 / 0x004457a6, both before its ESI kill
    // 0x00440980. LR2.MAP lists it as a global function of Lego Car.cpp, unlike the destructors of cCar, cWheel, cLegoWheel
    // and cGeneralMobileFadable, which are header inlines. ??_G 0x00440960 calls it; `@88@` thunk 0x00445bc0.
    virtual ~cLegoCar();
    // 0x004431a0 (PS2 UpdatePhysics__8cLegoCarFv @0x284d70) -- sleep check, then tail-call the base.
    // !! RETURN TYPE CHANGED void -> int 2026-08-07: cObject declares slot 8 as `virtual int
    // UpdatePhysics()`, and a differing return type is not covariant, so `void` would NOT override it.
    // As `int` it becomes an implicit override and MSVC emits the `@88@` thunk 0x00445ba0 -- the same free
    // mechanism that gave cWeaponSlizer its thunk. Body 0x004431a0 is only REIMPLEMENTED, no golden risked.
    int  UpdatePhysics() override;
    // 0x00442f20 (PS2 PreparePhysics__8cLegoCarFv @0x284aa0) -- seed this frame's force/torque
    // accumulators; three paths (wheels-on-ground / bonus-game mode / base handoff).
    int  PreparePhysics() override;
    static cLegoCar *CreateALegoCar(cLegoRacer *racer, char *name, const Vector &pos);   // 0x00443360 (PS2 0x00284e40)
    int  UpdateObject(float dt) override;             // 0x00442730 UpdateObject, PAL 0x00284040
    cLegoCar(sInitLegoCar *init);        // 0x004408a0 (PS2 __ct__8cLegoCarFP12sInitLegoCar)
    void StoreSubFrameState(const Vector &pos, const Quaternion &rot) override;   // 0x004436e0 (PS2 0x00285600, slot 1)
    // port: the car is drawn beside its physics, turned by the wheelie, and its wheels go up and down. These follow the picture between
    // two steps, too.
    void StoreOldPQ() override;
    void GetSubFrameSeat(Vector &offset, Quaternion &orientation) const;
    Vector GetSubFrameWheelPos(const cLegoWheel &wheel) const;       // from the car, as cMobilePhysics::m_relPos
    virtual int  GetObjectSize() override { return 0x2d0; }                // 0x00440950 (PS2 cLegoCar::GetObjectSize) -- return 0x2d0
    void RepairChassis(float hp);        // 0x00444580
    void RepairTheCarTotally();          // 0x004445a0 (PS2 RepairTheCarTotally__8cLegoCarFv 0x00286a30)
    void DisableCar();                   // 0x00444370 (PS2 DisableCar__8cLegoCarFv 0x002865c0)
    void EnableCar();                    // 0x00444440 (PS2 EnableCar__8cLegoCarFv 0x002867a0)
    // 0x00445160 -- NAME PINNED BY LINK ORDER, not proximity: PS2 has ProcessSounds 0x002874d0 immediately
    // followed by StopSounds 0x00287a10, and the PC has ProcessSounds 0x00444db0 (ending 0x0044515f)
    // immediately followed by this. `Fv` matches the no-arg thiscall DisableCar makes. Declared-only.
    void StopSounds();                   // 0x00445160 (PS2 StopSounds__8cLegoCarFv 0x00287a10)
    void ProcessSounds();                // 0x00444db0 (PS2 0x002874d0)
    void SendThatCarToTheFudgeFactory();  // 0x00443cd0 (PS2 0x00285eb0)
    void FXSmoke();                      // PC shares the empty retail body at 0x00479030
    void RequestKillMotion(float when) override;  // 0x004449e0
    void PlayAttatchBrickSound();        // 0x004447d0
    void PlayDetatchBrickSound();        // 0x004447e0
    float GetSurfaceGrip();              // 0x00444d70
    void  SndCalcBestWheelSlip();        // 0x00444310
    void  SndCalcBestWheelSpeed();       // 0x00444280
    void  NotifyPitFix(float t);         // 0x004445e0
    // 0x004439f0 (PS2 ProcessMessage__8cLegoCarFR8String24Pv 0x00285980, 1112 bytes). TEN arms: the
    // first four return, the last six fall through. Declared NON-VIRTUAL like the rest of this view.
    void  ProcessMessage(struct String24 &msg, void *param) override;   // 0x004439f0
    void  FixCar(float t);               // 0x00444650 (declared-only; called by NotifyPitFix)
    // 0x004447f0 -- the real DamageCar, CONFIRMED by the PS2 twin's body (0x00286ce0): same two opening
    // guards on +0x2bc and +0x2a8, same brick-detach loop. Declared-only; not yet reconstructed.
    void  DamageCar(float dmg);          // 0x004447f0 (PS2 DamageCar__8cLegoCarFf 0x00286ce0)
    // 0x004409A0 (PS2 InitialiseObject__8cLegoCarFv @0x281750, 0x24D4; LR2.MAP:16295, decorated
    // `InitialiseObject__8cLegoCarFv` LR2.MAP:2202 -> zero parameters). NON-VIRTUAL named view,
    // same convention as cCar::InitialiseObject (include/Car.h:27) -- it HIDES the base rather
    // than overriding it, so declaring it moves no slot and no offset. Additive 2026-10-17.
    void  InitialiseObject() override;
    void  ShutDownObject() override;              // 0x004425a0 (PS2 0x00283ca0), vtable slot 7
    void  PinkEffectRepair();            // 0x00444960 (PS2 PinkEffectRepair__8cLegoCarFv 0x00286e70)
    void  ZeroKineticEnergy() override;           // 0x004449a0 (PS2 ZeroKineticEnergy__8cLegoCarFv 0x00286ed0) --
                                         // override of cMobilePhysics slot 19: `this` = +0x58 subobject
    // 0x00444d30 (PS2 PreventCollisionImpulse__8cLegoCarFP14cCollisionInfo 0x00287410). Declared
    // NON-VIRTUAL deliberately: LR2.MAP gives this an `@88@` thunk, so it lives on the cMobilePhysics
    // SECONDARY vtable, and declaring it virtual here would shift cLegoCar's layout (18c/18g).
    // The parameter is `cCollisionInfo*` per the oracle; typed void* here so the TU asserts no layout it
    // has not verified -- codegen is identical for a pointer argument.
    int   PreventCollisionImpulse(struct cCollisionInfo *info) override;   // 0x00444d30
    // 0x00444a00 (PS2 CollisionCallBack__8cLegoCarFP14cCollisionInfoR16cPhysicsCollInfo 0x00286f60).
    // NON-VIRTUAL for the same reason as PreventCollisionImpulse above -- same cMobilePhysics secondary
    // vtable, same `@88@` thunk family, and `this` is therefore the sub-object at primary+0x58.
    // `ret 8` = two stack args; both typed void* so the TU asserts no layout it has not verified.
    // Declared void: NO path sets eax (unlike PreventCollisionImpulse's explicit `xor eax,eax`), and the
    // mangling encodes no return type, so void is what the bytes evidence.
    void  CollisionCallBack(struct cCollisionInfo *info, struct cPhysicsCollInfo &coll) override;   // 0x00444a00 (slot-15 override)
    // 0x00445990 (PS2 CollisionEffectCallBack__8cLegoCarFP14cCollisionInfo 0x002883e0). NON-VIRTUAL for
    // the same reason as the two above -- `@88@` thunk at PS2 0x002887b0, so `this` is primary+0x58.
    // `ret 4` = one stack arg. Declared void: no path sets eax.
    void  CollisionEffectCallBack(struct cCollisionInfo *info) override;         // 0x00445990
    // 0x00445a80 (PS2 ManageTextureAnimation__8cLegoCarFiP13cRenderObject 0x00288550). `ret 8` = two
    // stack args, matching the oracle's (int, cRenderObject*). A PRIMARY-vtable method -- unlike the
    // three above -- so `this` is the cLegoCar primary here.
    void  ManageTextureAnimation(int on, struct cRenderObject *obj);   // 0x00445a80
    // 0x00445640 (PS2 SetFeedback__8cLegoCarFf 0x00287ff0). `ret 4` = one stack arg, read as a float.
    // A PRIMARY-vtable method: `this` is the cLegoCar primary and the racer is at +0x1bc.
    void  SetFeedback(float amount);   // 0x00445640
    // 0x00443790 (PS2 SpeedBoost__8cLegoCarFf 0x002856c0). `ret 4` = one stack arg, read as a float,
    // and it is the ONLY one-argument symbol the oracle places in this span -- see the row.
    void  SpeedBoost(float amount);    // 0x00443790
    // 0x00443c00 (PS2 SpecialCameraControl__8cLegoCarFP7cCameraRi 0x00285de0). `ret 8`, returns 1.
    // NON-VIRTUAL: a primary-vtable method by `this` (it reads +0x214/+0x240/+0x244/+0x1bc off the
    // primary), but it is reached by a direct call, so no slot is claimed. The argument types are read
    // off its callee's row -- cLegoRacer::ProcessNormalRacerCamera(cCamera*, int&, float, float),
    // 0x00449750 -- which it forwards both of them to unchanged.
    int   SpecialCameraControl(struct cCamera *cam, int &mode) override;   // 0x00443c00
    // 0x00443930 (PS2 CalcWheeliePosOffset__8cLegoCarFR6VectorR10Quaternion 0x002857a0). `ret 8`.
    void  CalcWheeliePosOffset(struct Vector &out, struct Quaternion &q);   // 0x00443930
    // 0x00443830 and 0x004438b0 -- CalcWheeliePosOffset's TWO OUTLINED HELPERS. `references_to` gives
    // each EXACTLY ONE call site and both are inside 0x00443930.
    // **NAMES ATTESTED 2026-08-13, NOT INFERRED.** They were carried as invented names
    // (CalcWheelPosAverage / CalcWheelOffsetAverage) because the ADDRESSED oracle
    // (tools/ps2_symbols.json) has no entry for them -- but LR2.MAP's `.mwcats` section does:
    //     .mwcats_GetBackWheelPos__8cLegoCarFR6Vector      (Lego Car.cpp)
    //     .mwcats_GetBackWheelOffset__8cLegoCarFR6Vector   (Lego Car.cpp)
    // Both are cLegoCar methods taking ONE `Vector&`, which matches the `ret 4` arity, and the bodies
    // match the names: 0x00443830 averages the two back wheels' POSITIONS, 0x004438b0 averages their
    // +0xd4 OFFSET vectors. The addressed oracle is NOT the whole map -- check `.mwcats` before
    // inventing a name.
    void  GetBackWheelPos(struct Vector &out);      // 0x00443830
    void  GetBackWheelOffset(struct Vector &out);   // 0x004438b0
    // 0x00444530 -- DamageCar's OUTLINED TAIL, not a function the oracle names. PS2 inlines this block at
    // the end of DamageCar; MSVC outlined it, and references_to gives it exactly ONE caller, 0x00444954,
    // inside DamageCar itself.  [name inferred]
    void  DamageChassis(float dmg); // 0x00444530
};

// Fatal(const char*,...) -- Debug Handling.cpp, 0x004ab2a0 (varargs; the true LR2.MAP signature).
// Declared-only here so the call emits a masked reloc. Other TUs declare it locally too, with varying
// arity (ObjectControl.cpp `Fatal(const char*)`, UniqueBlocks.h `FatalError`); same address either way.
#include "DebugHandling.h"

// cCarShellManager -- the car's detachable-shell/brick bookkeeping, same TU as cLegoCar (Lego Car.cpp).
// Four owned pointers checked by FatalIfInitialised, in the OG's test order: +0x4, +0x0, +0x14, +0xc.
// --- cCarShellManager::AttachBrick collaborators ---------------------------------------------------
// A cLegoCarBrick receiver view: both accessors are __thiscall with NO arguments and return a pointer.
// (Do not be misled by the pushes that surround the GetInitPosition call -- see the note in AttachBrick.)
#include "LegoCarBricks.h"   // cLegoCarBrick -- the real class the former cLegoCarBrick view stood in
                            // for (GetInitPosition 0x00440060 / GetInitOrientation 0x00440070)
// (cCSMMatrix / cCSMCollisionSys retired 2026-12-11: the temp is a real Matrix, and slot 4 is
// cCollisionSystem::UpdatePosition -- see CollisionSystem.h.)
// The global itself is `pCollisionSystem` (include/CollisionSystem.h), which src/collision/
// ScInterface.cpp defines. This header used to declare its own `g_csmCollisionSys` for the SAME
// address, and a second file DEFINED that too -- so the standalone build allocated TWO
// pointers where the OG has one, and whichever TU wrote its copy, the other never saw it. Both link, so the
// unresolved count never showed it (found + fixed 2026-07-30 by the new duplicate-definition detector in
// link_gaps.py --aliases).

struct cCarShellManager {
    // ===== DATA (30.11.2026): the ctor 0x004451b0 zeroes exactly these seven dwords. Names repo-local. =====
    // RETYPED/RENAMED 2026-12-02 from the InitialiseObject / SetBricks / ShutDownObject / DetachBrick bodies
    // (names [inferred]): +0x00 and +0x04 are the count and array SetBricks fills and GenerateBoundingBox walks.
    int                       m_numObjects;  // +0x00 brick count + 1 (SetBricks); FatalIf* test it
    struct cCollisionObject **m_objects;     // +0x04 per-brick collision objects + the trailing m_shellObj
                                             //       (SetBricks allocates, DeleteBricks frees)
    struct cCollisionObject  *m_carCollObj;  // +0x08 the car's own collision object (car->m_collObj)
    struct cCollisionShell   *m_carShell;    // +0x0c the car model's shell (car->m_renderObject->m_model)
    struct cCollisionObject  *m_shellObj;    // +0x10 collision object Add()ed for m_carShell
    struct cCollisionShell   *m_shell;       // +0x14 the generated brick shell (SetShellSize reads its bounds)
    Vector                    m_boxMin;      // +0x18 local bounding-box seed (InitialiseObject: -2,0,-2)
    Vector                    m_boxMax;      // +0x24 (InitialiseObject: 2,3,2)
    float  m_shellSize;    // +0x30 bounding radius of the shell (SetShellSize); cLegoCar::CollisionCallBack
                           //       softens impulses by clamp(1/m_shellSize, 0.2, 1.0)
    // ~cCarShellManager() 0x004451d0 (PS2 __dt__16cCarShellManagerFv 0x00287ad0, the CodeWarrior
    // combined dtor+deleting-dtor). Its whole body is `FatalIfInitialised();`, which MSVC emits as a
    // TAIL CALL -- the 5-byte `jmp 0x004451e0` that earlier looked like a bare thunk. Caller 0x0043f36c
    // shows the split-out MSVC shape: `call ~dtor; push this; call operator delete`.
    cCarShellManager();                  // 0x004451b0 (PS2 0x00287aa0) -- trivial field-zeroing ctor
    ~cCarShellManager();                 // 0x004451d0
    void FatalIfInitialised() const;     // 0x004451e0 (PS2 0x00287b30) -- name ATTESTED by LR2.MAP
    // 0x00445210 -- the OPPOSITE assert (Fatals when all four are ZERO, "cCarShellManager Is Not
    // Initialised."). NAME IS [inferred]: LR2.MAP has exactly ONE FatalIf* symbol in the whole binary,
    // because CodeWarrior INLINED this one -- PS2 cCarShellManager::ShutDownObject 0x00287d50 carries
    // the identical test inline (`p[1]==0 && p[0]==0 && p[5]==0 && p[3]==0 -> Fatal`). MSVC outlined it,
    // so a source-level function does exist. NAME NOW ATTESTED (t232): the oracle's ADDRESS-LESS symbol
    // list carries `FatalIfShutdown__16cCarShellManagerCFv` against Lego Car.cpp. The old note here
    // reasoned from "the PS2 inlined it" to "no oracle name" -- inlining removes the ADDRESS, not the NAME.
    void FatalIfShutdown() const;        // 0x00445210

    // 0x004452e0 (0xb bytes) -- `operator delete(this->f(0x4))`, __thiscall. PS2 inlines it as
    // `__dla__FPv(p[1])` inside ShutDownObject, which is why it has no ADDRESSED oracle entry -- but the
    // ADDRESS-LESS symbol list still NAMES it `DeleteBricks__16cCarShellManagerFv` (Lego Car.cpp).
    void DeleteBricks();                 // 0x004452e0 [DONE base — Lego Car.cpp]

    // 0x00445240 (0x92 bytes, `ret 8`) -- allocates the array DeleteBricks releases. PS2 inlines it into
    // InitialiseObject (0x00287b80), so it has no ADDRESSED oracle entry; the ADDRESS-LESS symbol list
    // names it `SetBricks__16cCarShellManagerFPP13cLegoCarBricki` (Lego Car.cpp) -- an exact signature
    // match. Its single caller is 0x0044539a inside the PC's InitialiseObject 0x004452f0.
    // [name ATTESTED t232; the ledger row has carried SetBricks since 45x, the C++ name lagged]
    void SetBricks(cLegoCarBrick **bricks, int count);

    void InitialiseObject(cLegoCar *car);  // 0x004452f0 (PS2 0x00287b80)
    void ShutDownObject();               // 0x004453f0 (PS2 0x00287d50)
    void DetachBrick(int idx);           // 0x00445450 (PS2 0x00287df0)
    void AttachBrick(int idx, cLegoCarBrick *brick);   // 0x004454b0 (PS2 0x00287e70)
    void SetShellSize();                 // 0x00445560 (PS2 0x00287f60)
};

// COMPILE-TIME EXTENT GUARD (spine-apply-legocar-csea-lay3): Table A tiles the retail extent exactly,
// so any later edit that shifts a field or mis-sizes _ownGap must break the build HERE instead of
// silently mis-annotating the class again. The extent is not a guess: GetObjectSize 0x00440950 is
// `mov eax,0x2d0; ret` (row DONE, pc_size 0x6). A wrong size makes the enumerator negative, which
// MSVC6 rejects -- a hard error, not a warning.
enum { legocar_size_is_0x2d0 = (sizeof(cLegoCar) == 0x2d0) ? 1 : -1 };
// The enum above can never fail (an enumerator of -1 is legal); these typedefs DO fail the build.
LR2_CHECK(sizeof(cLegoCar) == 0x2d0);
LR2_CHECK((unsigned)&((cLegoCar *)0)->racer == 0x1bc);

// Compiler-emitted vtables: address claims only (reloc_target_check); no code reads them.
extern int cLegoCar_vt;    // 0x00531604 primary vtable
extern int cLegoCar_vt2;   // 0x005315b4 secondary vtable (@+0x58)

// The boost decay rate UpdateObject reads from memory (defined in LegoCar.cpp).
extern const float g_boostDecayRate;   // 0x00531580 (= 0.1f)

#endif // LEGOCAR_H
