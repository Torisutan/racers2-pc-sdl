// Lego Car Bricks.cpp - cLegoCarBrick. PS2 twin Lego Car Bricks.cpp / cLegoCarBrick. Anchored by GetObjectSize = `mov eax,0x1c0; ret`
// (unique @0x0043f910, single vtable ref -> no ICF fold). GetObjectSize sweep. See [[legoweapons-subsystem]].

#ifndef LEGOCARBRICKS_H
#define LEGOCARBRICKS_H
#include "LayoutCheck.h"

#include "GenMobile.h"   // cGeneralMobileFadable -- the real base (ctor 0x0043f8d0)
#include "InitGeneralMobile.h"   // sInitGeneralMobile -- sInitLegoCarBrick's base

// cLegoCarBrick : cGeneralMobile (primary vtable 0x005308d0 @+0) + cGeneralMobileFadable secondary
// interface (vtable 0x00530880 @+0x58). Multiple inheritance (PS2 @88@ physics thunks). Named
//
// **VTABLE OWNERSHIP CONFIRMED 2026-08-06 -- and a WARNING I ADDED HERE ON 2026-08-05 WAS WRONG, now removed.**
// That warning claimed 'primary vtable 0x005308d0 is NOT SUPPORTED'. It is supported, by the strongest evidence
// available: **cLegoCarBrick's own CONSTRUCTOR 0x0043f8d0 installs it** -- the ctor calls the cGeneralMobile base
// ctor 0x004bce10, sets +0x180=0 / +0x184=1 / +0x188=0 (the exact field triple status.json records for this
// class), then stores 0x005308d0 at +0 and 0x00530880 at +0x58. A class's own ctor installing a vtable is
// definitive. (0x00440980/0x00440960 store the same pair, but they are cLegoCar's destructors: Lego Car.cpp.)
//
// WHY THE WARNING WAS WRONG (worth keeping, it cost several passes): it came from VTABLE-SLOT ARITHMETIC --
// taking a tracked method's slot and subtracting a fixed offset (ShutDownObject -0x1c, GetObjectSize -0x50) to
// derive the vtable base. That arithmetic is NOT reliable here: across this codebase GetObjectSize has been
// observed at +0x50, +0x54 AND +0x58, and a method can also be referenced from ANOTHER class's vtable via ICF
// folding, which is what made 0x0053150c look like this class's base. **A ctor's vtable store beats slot
// arithmetic every time.**
// "LegoBrick%d", made by cCarBrickManager, flies onto the car during assembly. Base dtor
// cGeneralMobile::~ = 0x004bcea0 (stores base vtables, calls cObject base 0x004a2ed0).
void operator delete(void *p);                            // 0x004a41b0
// gTheGameManager::RemoveFromShieldAnimator (0x0045e960); the global manager object lives AT 0x005543f8.
#include "GameControl.h"   // cGameManager + gTheGameManager @0x005543f8 (OBJECT, not a pointer)
// The shield-active check reached via *(*(this->f18c+0x58)+0x1bc): returns 1 when the shield animator runs.

// sInitCarBrickManager -- the spawn descriptor cCarBrickManager's constructor takes. **NAME ATTESTED**:
// LR2.MAP:16474 carries `cCarBrickManager::cCarBrickManager(sInitCarBrickManager*)` (Lego Car Bricks.cpp)
// and that ctor is the ONLY handle the oracle gives for this type. Layout derived in
// docs/evidence/_audit/sinitcarbrickmanager-layout-rec2-2026-10-17.md: an sInitCObject (0x34) plus two
// dwords, total **0x3C**. Both sizes were MEASURED with this toolchain, not assumed (VC6 /O2 static
// asserts in the eimp3 probe: sizeof(sInitCObject)==0x34, sizeof(sInitCarBrickManager)==0x3C).
// EXTENT 0x3C is proven by gap-free tiling of the one construction site plus a max-read bound:
// 0x00440E5B loads cLegoCar+0x294, 0x00440EB4 stores the record base at [esp+0xFC], 0x00440ED1/0x00440ED8
// store REC+0x34/REC+0x38, 0x00440EEB passes REC itself as the cObject sInitCObject* arg; the only reader
// is the ctor at 0x0043EB5C/0x0043EB62 ([EDI+0x38] then [EDI+0x34]) and nothing addresses past +0x3B.
// PS2 twin agrees: 0x0028202C/0x00282038 store the same pair, ctor 0x00292300 reads +0x38 -> +0x58 and
// +0x34 -> +0x5C. Same 0x3C derived-descriptor shape as include/LapTimer.h:43 (sInitLapTimer).
struct sInitCarBrickManager : sInitCObject {
    struct sBrickCreationWrapper *brickSource;  // +0x34  <- cLegoCar::brickSource -> manager+0x5C
    struct cLegoCar *car; // +0x38  <- the cLegoCar `this` that builds the record -> manager+0x58.
    // [inferred] signature. cLegoCar::InitialiseObject builds the names of an sInitCObject(0) on both platforms, reads the
    // brick source after them (0x00440e5b) and never uses them: a first argument, as in sInitGeneralMobile, that this
    // constructor ignores. The base is built with cObjectControl's ten zeros and the two default names, like sInitClouds.
    sInitCarBrickManager(const sInitCObject &object, sBrickCreationWrapper *source, cLegoCar *owner)
        : sInitCObject(cObjectControl(0, 0, 0, 0, 0, 0, 0, 0, 0, 0), String24("NoName"), String24(""))
    {
        brickSource = source;
        car = owner;
    }
};

// Real multiple inheritance: a cGeneralMobileFadable with its cMobilePhysics part at +0x58. The compiler makes the tables,
// the thunks and the destructor (LR2.MAP lists it as a multidef).
struct cCarBrickManager;
// sInitLegoCarBrick -- NAME PS2-attested (__ct__13cLegoCarBrickFR17sInitLegoCarBrick, PS2 0x293710 /
// PC 0x0043f870). Both ctors hand the record to the cGeneralMobile chain and then read exactly +0xf0 and
// +0xf4 into the brick's +0x18c / +0x190, so it is an sInitGeneralMobile (0xf0) plus those two words.
struct sInitLegoCarBrick : sInitGeneralMobile {
    cCarBrickManager   *manager;    // +0xf0 -> cLegoCarBrick::m_manager [inferred name]
    // +0xf4 -> cLegoCarBrick::m_placement [inferred name]: the brick's record in the car's creation (0x0043f006)
    sBrickCreationBrick *placement;

    // [inferred] cCarBrickManager::InitialiseObject 0x0043eb90 builds a sInitGeneralMobile, copies its 0x3c dwords in and
    // stores the two words.
    sInitLegoCarBrick(const sInitGeneralMobile &mobile, cCarBrickManager *m, sBrickCreationBrick *p)
        : sInitGeneralMobile(mobile), manager(m), placement(p) {}
};

// 08.12.2026: real base cGeneralMobileFadable (its ctor 0x0043f870 calls 0x0043f8d0 =
// cGeneralMobileFadable::cGeneralMobileFadable; PS2 0x293710 inlines it and installs
// __vt__21cGeneralMobileFadable before __vt__13cLegoCarBrick). The base owns +0x180..+0x18b.
struct cLegoCarBrick : cGeneralMobileFadable {
    // 0x0043f870 (PS2 __ct__13cLegoCarBrickFR17sInitLegoCarBrick 0x293710).
    cLegoCarBrick(sInitLegoCarBrick &init);
    // ===== OWN DATA (03.12.2026; names inferred from the PC bodies in src/car/LegoCarBricks.cpp) =====
    cCarBrickManager *m_manager;          // +0x18c  the manager that owns this brick (its +0x58 = the car)
    sBrickCreationBrick *m_placement;     // +0x190  position, block and quarter turn of this brick
    Vector m_queuedPos;                   // +0x194  latched into the physics position when mask bit 0 is set
    Vector m_queuedVel;                   // +0x1a0  latched into the velocity when mask bit 1 is set
    unsigned int m_pendingMask;           // +0x1ac
    unsigned int m_state;                 // +0x1b0  bit0 attached, bit1 attaching, bit2 physically loose, bit3 detaching
    float m_looseTime;                    // +0x1b4  DetatchBrickFromCar clears it
    float m_timer;                        // +0x1b8  attach countdown
    int   _unk1bc;                        // +0x1bc
    // 0x0043f920 (slot 4; PS2 InitialiseObject__13cLegoCarBrickFv 0x002937e0). Base init, set the 8-bit
    // state field at bits 13..20 of the flags word @+0x8 to 1, then -- unless bit 23 is set -- hook this
    // brick's render object into the shield animator when the racer can carry a shield. The mirror of
    // ShutDownObject below, which unhooks it through the same cLegoRacer::CanHaveShield chain.
    void  InitialiseObject();
    void  ShutDownObject();  // 0x0043f970 (slot 7)
    virtual int ReInitialisable() { return 0; }   // slot 5, 0x00403910 (folded)
    virtual int   GetObjectSize() { return 0x1c0; }   // 0x0043f910 (PS2 cLegoCarBrick::GetObjectSize) -- return 0x1c0
    // 0x004402b0 (PS2 CollisionEffectCallBack__13cLegoCarBrickFP14cCollisionInfo). Spawn this brick's
    // collision effect. NOTE `this` is the PHYSICS SUB-OBJECT here: the body reads its own contact party
    // as `*((cAtomPhysics **)this - 1)`, i.e. [ebx-4], which is the documented sub-object idiom.
    void  CollisionEffectCallBack(struct cCollisionInfo *info);   // 0x004402b0
    // PHASE B 2026-08-06. Both are cObject slots 8/9 = cMobilePhysics slots 11/12, so each override emits
    // an `@88@` adjustor thunk. Pair located by byte-searching .rdata for 0x004405f0/0x00440600: hit
    // 0x005314e8, minus 0x2c = 0x005314bc = cLegoCarBrick's secondary vtable, confirming slots 11/12.
    // UpdatePhysics was ALREADY an implicit override (same signature as cGeneralMobile's), so its thunk
    // came for free the moment the base pair went virtual -- no edit was needed for 0x004405f0.
    int   UpdateObject(float dt);   // 0x0043f9b0
    int   UpdatePhysics();   // 0x004401e0 (PS2 0x294170, slot 11) -- latch pending pos/vel then base
    // DECLARED-ONLY: the real body is not reconstructed; the thunk's jmp operand is a masked reloc.
    virtual int PreparePhysics();   // slot 12  -> @88@ thunk 0x00440600
    // Return types [inferred] from the one caller (cCarShellManager): the position goes to
    // cCollisionSystem::UpdatePosition as its const Vector&, the orientation is assigned to a Matrix through
    // Matrix::operator=(const Quaternion&) (0x004a4d30). LR2.MAP demangles parameters only.
    const Vector *GetInitPosition() const;                 // 0x00440060 (PS2 0x00294080) -- &m_placement->m_position
    // GetInitOrientation stays `const void *`: its body still needs the TU-local sBrickQuat element (see the cpp).
    const void *GetInitOrientation() const;                // 0x00440070 (PS2 0x00294090)
    void  ClearOverrides();                               // 0x0043ffe0 (PS2 0x00294060) -- zero override vecs
    // 0x004405d0 (PS2 ManageTextureAnimation__13cLegoCarBrickFiP8cLegoCar 0x002945b0). `ret 8`, 21 bytes.
    // NON-VIRTUAL, and that is EVIDENCED not assumed: `references_to` gives TWO sites and BOTH are
    // UNCONDITIONAL_CALL (0x0043f0c5, 0x0043f2b4) -- no DATA reference, so the address is in no vtable.
    // It just forwards this brick's render object to the car's own ManageTextureAnimation (0x00445a80).
    void  ManageTextureAnimation(int on, struct cLegoCar *car);   // 0x004405d0

};
LR2_CHECK((unsigned)&((cLegoCarBrick *)0)->m_manager == 0x18c);
LR2_CHECK((unsigned)&((cLegoCarBrick *)0)->m_state == 0x1b0);
LR2_CHECK(sizeof(cLegoCarBrick) == 0x1c0);

// The last 16 bricks knocked off a car. A brick pushed out of the ring is told to clean itself up. LR2.MAP
// names the object gDetachedBricksManager (0x44 bytes); the class and its members are [inferred]. The PS2
// build inlines every method.
struct cDetachedBricksManager {
    static const float m_FadeTime;    // 0x00531458  these two: LR2.MAP, unused
    static const float m_SleepTime;   // 0x0053145c
    cLegoCarBrick *m_bricks[16];            // +0x00
    int            m_next;                  // +0x40  slot the next brick goes into

    cDetachedBricksManager();               // 0x0043eab0
    void Reset();                           // 0x0043eac0
    void AddBrick(cLegoCarBrick *brick);    // 0x0043eae0
    void RemoveBrick(cLegoCarBrick *brick); // 0x0043eb10
};
extern cDetachedBricksManager gDetachedBricksManager;   // 0x0056d100

// cCarBrickManager — owns the array of cLegoCarBrick* that fly onto the car during assembly. Each brick
// carries a state-flags word @+0x1b0 (bit1 = attaching/animating, bit0 = attached, bit2/bit3 = detach state)
// and a per-brick countdown timer @+0x1b8. Manager fields: car @+0x58, brick count @+0x60, brick* array @+0x64.
// A cObject subclass (vtable PS2 0x0039c370); only the bookkeeping methods need the field view here.
struct cCarBrickManager : cObject {
    struct cLegoCar *m_car;                 // +0x58  the car being assembled
    sBrickCreationWrapper *m_brickSource;   // +0x5c  sInitCarBrickManager::brickSource; ShutDownObject walks its bricks
    int    m_brickCount;              // +0x60
    cLegoCarBrick **m_bricks;         // +0x64  (array of brick pointers)
    struct cModel *m_carModel;        // +0x68  the car's own model while the chassis model stands in for it [inferred name]
    int    _unk6c;                    // +0x6c  cleared by the ctor
    int    m_attachedCount;           // +0x70  INT count of attached bricks (`fild` in cLegoCar::FixCar
                                      //        0x00444650 / DamageCar 0x004447f0; AttatchBrickToCar bumps it)

    int    m_unk74;                   // +0x74  cleared by InitialiseObject; the object is allocated with 0x78 bytes

    // 0x0043eb40 (PS2 __ct__16cCarBrickManagerFP20sInitCarBrickManager). Called from cLegoCar::InitialiseObject.
    cCarBrickManager(struct sInitCarBrickManager *init);

    void InitialiseObject();          // 0x0043eb90 (PS2 0x00292360) [slot 4]
    void ShutDownObject();            // 0x0043f250 (PS2 0x00292d20) [slot 7]
    int  UpdateObject(float dt);      // 0x0043f430 (PS2 0x00293020) -- tick attach timers, snap+sound when due
    void DetatchAllBricks(float dt);  // 0x0043f4a0 (PS2 0x002930e0) -- detach every not-attaching/detaching brick
    int  DetatchNextBrick(float dt);  // 0x0043f4e0 (PS2 0x00293180) -- detach the first attached brick (bit0)
    int  AttatchNextBrick(float dt);  // 0x0043f520 (PS2 0x002931e0) -- attach the last brick flagged bit2, from the end
    void DetatchBrickFromCar(int idx, float dt);  // 0x0043f560 (PS2 0x00293240; declared-only)
    void AttatchBrickToCar(int idx, float dt);    // 0x0043f710 (PS2 0x00293500; declared-only)
};

#endif // LEGOCARBRICKS_H
