// Car.cpp — cCar. PS2 twin Car.cpp / cCar. Anchored by GetObjectSize = `mov eax,0x1b8; ret` (unique @0x004c7c90,
// single vtable ref -> no ICF fold). GetObjectSize sweep. See [[legoweapons-subsystem]].

#ifndef CAR_H
#define CAR_H
#include "LayoutCheck.h"

#include "GenMobile.h"   // cGeneralMobileFadable -- the ATTESTED base
#include "InitGeneralMobile.h" // sInitCar extends the mobile spawn descriptor

// sInitCar -- name attested by the PS2 constructor symbol
// __ct__4cCarFP8sInitCar (Car.cpp). cCar::InitialiseObject reads the five configuration words at
// +0xf0..+0x100 from the same spawn descriptor pointer stored in cObject::m_objInit (+0x44 on PC,
// +0x40 on PS2). The fields' meanings are inferred from their destinations in cCar.
// BASE sInitGeneralMobile (0xf0), 08.12.2026: PS2 __ct__4cCarFP8sInitCar 0x220c10 hands the record unadjusted
// to cGeneralMobile(eObjType, sInitGeneralMobile*), and the five words start exactly at its end.
struct sInitCar : sInitGeneralMobile {
    float m_f0;                         // +0xf0 -> cCar::m_driveLimit
    float m_f4;                         // +0xf4 -> cCar::m_driveScale
    float m_f8;                         // +0xf8 -> cCar::m_steeringScale
    float m_fc;                         // +0xfc -> cCar::m_cfg19c
    float m_f100;                       // +0x100 -> cCar::m_brakeScale

    // [inferred] cLegoCar::CreateALegoCar 0x00443360 copies a finished sInitGeneralMobile in (0x3c dwords), then stores
    // the five words.
    sInitCar(const sInitGeneralMobile &mobile, float driveLimit, float driveScale, float steeringScale, float fc,
             float brakeScale)
        : sInitGeneralMobile(mobile), m_f0(driveLimit), m_f4(driveScale), m_f8(steeringScale), m_fc(fc),
          m_f100(brakeScale) {}
};
LR2_CHECK((unsigned)&((sInitCar *)0)->m_f0 == 0xf0);
LR2_CHECK((unsigned)&((sInitCar *)0)->m_fc == 0xfc);
LR2_CHECK((unsigned)&((sInitCar *)0)->m_f100 == 0x100);

// **`cCar : cGeneralMobileFadable`, ATTESTED 2026-08-07 by DECODING THE CTOR 0x004c7c60** (a vtable proves
// only ancestry; the ctor's base call proves the direct base):
//   `push 9` -> the eObjType tag, built into a stack temp by 0x00401410 and taken BY VALUE;
//   `call 0x0043f8d0` = cGeneralMobileFadable::cGeneralMobileFadable -- the DIRECT base;
//   then `mov [esi],0x005366d0` / `mov [esi+0x58],0x00536680` -- primary and secondary vtables, 0x50 apart.
// Cross-checked: slot 20 of 0x005366d0 is 0x004c7c90 = cCar::GetObjectSize (byte-matched, and verified to
// occur EXACTLY ONCE in .rdata). sizeof = 0x1b8, which is what that GetObjectSize returns.
//
// cCar is the MISSING LINK found in tick 24: the real chain is `cLegoCar : cCar : cGeneralMobileFadable`,
// not the direct Fadable base the vtable alone suggested. cCar's own fields start at +0x18c.
struct cCar : cGeneralMobileFadable {
    cCar(sInitCar *init);                     // 0x004c7c60 -- defined in the .cpp to emit the vtable
    virtual int CanBePutToSleep() { return 0; }   // PC 0x00403910, PAL 0x00221370
    // VIRTUAL since 02.12.2026: primary slot 20 (cObject declares 0..19, cGeneralMobile/Fadable add none).
    // Declared so that RequestKillMotion lands at slot 21, where cLegoNormalRacer::KillPlayerMotion
    // 0x00447b70 vcalls it (`call [eax+0x54]`). cLegoCar's same-signature members become the overrides.
    virtual int GetObjectSize() { return 0x1b8; }              // 0x004c7c90 (PS2 cCar::GetObjectSize) -- return 0x1b8
    // 0x004c7cb0 (PS2 InitialiseObject__4cCarFv 0x00220CC0), primary vtable slot 4. NON-VIRTUAL named view
    // on purpose: cObject spells slot 4 as `InitialiseObject`, so this name does not collide and stays a direct call.
    void  InitialiseObject();
    int   UpdateObject(float dt);             // 0x004c7d20 (PS2 0x00220d30), primary vtable slot 6
    // 0x004c7ca0 (PS2 RequestKillMotion__4cCarFf), primary vtable SLOT 21. Attested by slot
    // correspondence: slot 21 of cLegoCar's vtable 0x00531604 holds 0x004449e0, which is byte-matched and
    // oracle-named cLegoCar::RequestKillMotion(float) -- so slot 21 is RequestKillMotion, and cCar's
    // occupant of that slot is the base version. Stores the requested time into +0x1b0, one of the six
    // fields InitialiseObject above clears. Non-virtual named view, same convention as GetObjectSize.
    virtual void RequestKillMotion(float when);   // slot 21 (vtable +0x54); virtual since 02.12.2026
    // 0x004c80d0 (PS2 ZeroKineticEnergy__4cCarFv 0x00221250, oracle-attested in Car.cpp). An OVERRIDE of
    // cMobilePhysics slot 19 (secondary-only virtual, named 30.11.2026), so its body receives `this` = the
    // +0x58 subobject. cLegoCar::ZeroKineticEnergy 0x004449a0 calls it as an explicitly qualified base call
    // (direct call, `this` passed through unchanged).
    void  ZeroKineticEnergy();

    // Own data at +0x18c..+0x1b7. GetObjectSize 0x004c7c90 returns 0x1b8.
    float m_f18c;                   // +0x18c GetEngineTorque multiplier; zeroed by InitialiseObject AND by
                                    //        ZeroKineticEnergy (0x004c80d0 `[ecx+0x134]` off the subobject),
                                    //        so it is per-frame STATE, not a tuning constant. Meaning TODO.
    float m_f190;                   // +0x190 GetSteerAngle multiplier; zeroed by InitialiseObject
    float m_f194;                   // +0x194 GetBrakeTorqueMagnitude multiplier; zeroed by InitialiseObject
    float m_steeringScale;         // +0x198 scales signed steering input
    float m_cfg19c;                // +0x19c copied from init+0xfc; UpdateObject multiplies by it (0x004c7e10)
    float m_driveLimit;            // +0x1a0 speed-dependent drive limit before boosts
    float m_driveScale;            // +0x1a4 scales drive input
    float m_brakeScale;            // +0x1a8 scales brake input
    int   m_motionLock;             // +0x1ac zeroed by InitialiseObject; bit1/bit2 set+cleared by
                                    //        cLegoNormalRacer::StopPlayerMoving 0x00447b20. Name [inferred]
    int DetachWheels();              // PC 0x004c8030, PAL 0x00221140

    float m_killMotionTime;         // +0x1b0 RequestKillMotion stores its float argument here
    int   m_i1b4;                   // +0x1b4 zeroed by InitialiseObject; TODO
    // 0x004c8150 (PS2 GetCameraMode__4cCarFv 0x002212B0, size 8), primary vtable SLOT 16 -- whole body is
    // `mov eax,2; ret`. NAMED BY ELIMINATION, not by looks: the generic slot-16 default in sibling vtables
    // (cLegoCarBrick, cWheel, cWeaponBloodhound) is 0x00403910 = `xor eax,eax; ret`, so slot 16 is an int
    // getter that cCar overrides to return 2. Of cCar's remaining no-arg oracle methods, CanBePutToSleep and
    // ZeroKineticEnergy are EXCLUDED because LR2.MAP gives both an `@88@` thunk, which puts them on the
    // cMobilePhysics SECONDARY vtable, not primary slot 16. GetCameraMode is what is left, and its PS2 size
    // of 8 is exactly a constant return (li v0,2 / jr ra). cLegoCar inherits this same address at its slot 16.
    int   GetCameraMode();
    // 0x004c7fd0 (PS2 cCar::GetEngineTorque(float,float) 0x2210e0, 60B) -- f * (engine coeff(+0x18c) /
    // max(fabs(revs), 12.0f)). The clamp floors the divisor so idle/stalled revs cannot blow it up.
    float GetEngineTorque(float f, float revs);
    float GetSteerAngle(float f);             // 0x004c8010 (PS2 0x221120) -- f * steer coeff(+0x190)
    float GetBrakeTorqueMagnitude(float f);   // 0x004c8020 (PS2 0x221130) -- f * brake coeff(+0x194)
};

LR2_CHECK(sizeof(cCar) == 0x1b8);
LR2_CHECK((unsigned)&((cCar *)0)->m_f18c == 0x18c);

#include "ClassRegistration.h"   // cClassRegistration base + its ctor 0x004bd200 (declared-only)

// cRegisterCar -- object-registry factory for cCar (PS2 cRegisterCar, Car.cpp).
// ORACLE: LR2.MAP attests BOTH `__vt__12cRegisterCar` and `MakeGameObj__12cRegisterCarFiPv` in Car.cpp.
// The ctor itself has NO oracle address row (the PS2 build inlines it), so its identity comes from the
// DECODED OPERANDS of 0x004c77e0, not from a symbol: it pushes the string at 0x0054a774 which reads
// "cCar", sets ecx to the global at 0x0067b648, calls cClassRegistration::cClassRegistration 0x004bd200,
// and stores the registry vtable 0x00536670 into the object. That is the same 0x1a registration idiom
// banked nineteen times elsewhere.
struct cRegisterCar : cClassRegistration {
    cRegisterCar();                                   // 0x004c77e0  the file-scope initializer

    void *MakeGameObj(int version, void *initData);   // vtable slot 1 [declared-only; body not yet reconstructed]
};

// The registry's compiler-emitted vtable: an address claim only (reloc_target_check); no slots read.
extern int cRegisterCar_vt;   // 0x00536670

#endif // CAR_H
