#ifndef LR2_GENMOBILE_H
#define LR2_GENMOBILE_H
#include "LayoutCheck.h"

#include "RenderObject.h"   // cRenderObject spine (ShutDown 0x004a9b40 / Initialise 0x004a9880)

#include "Object.h"   // cObject spine -- the real base methods (InitialiseObject 0x004a2f10 / ShutDownObject 0x004a2fe0)

#include "MobilePhysics.h"   // cMobilePhysics -- the embedded physics sub-object @+0x58; InitMobilePhysics/
                            // StandardPreparePhysics/StandardUpdatePhysics are the attested base step methods

// GenMobile.cpp — cGeneralMobile, the shared physics/mobile game-object base (a cObject subclass with a
// secondary cMobilePhysics subobject @+0x58). Primary vtable 0x005362b4, secondary 0x00536264.
// Many game objects derive from it (cLegoCarBrick, cWheel, cBonusPickup, weapons, ...). PS2 oracle:
// GenMobile.cpp (~cGeneralMobile 0x00303680). Its scalar-deleting-dtor 0x00473b10 is ICF-folded and
// shared by ~8 thin-subclass vtable slot-0s whose own destructor is just ~cGeneralMobile.

void operator delete(void *p);                        // 0x004a41b0

// The embedded mobile-physics sub-object (@+0x58) is a cMobilePhysics (see MobilePhysics.h); its base step
// methods (InitMobilePhysics / StandardPreparePhysics / StandardUpdatePhysics) are the attested names the
// forwarders below call. (Was a local `cGMPhysics` fiction view; promoted to cMobilePhysics 2026-08-01.)
// **CONVERTED 2026-08-06 from a flat method-view to the real MULTIPLE-INHERITANCE shape.** Retail is
// `cGeneralMobile : cObject, cMobilePhysics` -- cObject's subobject at +0 (polymorphic, vptr@+0, size
// 0x58) and the physics subobject's vptr at exactly +0x58. Every derived ctor confirms it by storing two
// vtables at those offsets (e.g. cWeaponSlizer 0x0048b850 -> 0x00533c34 @+0 and 0x00533be4 @+0x58). This
// is what makes MSVC emit the `@88@` adjustor thunks LR2.MAP attests.
//
// THE SECONDARY BASE WAS FIRST MODELLED AS `cGeneralMobileFadable` AND THAT WAS WRONG -- corrected the
// same day. The offset was right, the class was not. LR2.MAP settles it: cObject's own constructor takes
// one of these (__ct__7cObjectF8eObjTypeP12sInitCObjectP12cAtomPhysics), and the nine method names that
// show up as non-dtor `@88@` thunks are cAtomPhysics/cMobilePhysics methods, 9 for 9. cGeneralMobileFadable
// declares only Render() plus a dtor and carries a `@88@__dt__` of its OWN, so it is a class WITH a base
// at +0x58 -- a member of the primary chain, not the base. Byte-neutral correction: only the offset
// reaches codegen (both vtable stores are masked relocs), so nothing re-matched or regressed.
//
// SAFE TO CONVERT: nothing derived from cGeneralMobile in C++ -- all 25 consumers CAST to it and call the
// non-virtual method views below, which compile to the same direct calls either way. Verified by re-gating
// all four dependent dirs (src/car, src/genmobile, src/skeleton, src/weapons) before and after.
//
// The non-virtual method views are RETAINED deliberately: subclass code chains these bodies with a direct
// `mov ecx,this; call`, never a vcall, so they must stay callable by name.
#include "InitGeneralMobile.h"   // sInitGeneralMobile -- the ctors' PS2-attested parameter
struct cGeneralMobile : cObject, cMobilePhysics {
    // DECLARED-ONLY ON PURPOSE. Both bases declare a virtual destructor, so without this one the two are
    // ambiguous in every derived class. More importantly it is what makes a derived destructor tail-jump:
    // a subclass dtor must end in ONE `e9 rel32` to 0x004bcea0, and it only does that if this dtor is an
    // unresolved extern (masked reloc). Give it a body -- or leave it implicit -- and MSVC inlines the whole
    // base chain (cObject::~cObject is inline `{ RealDtor(); }`) straight into the subclass dtor instead.
    // SAME ENTITY as `RealDtor()` below (both are PC 0x004bcea0); the owner TU defines it under the
    // non-virtual name, which is what subclasses that chain it by direct call link against.
    // ADDED 2026-08-27 (tick 44a) WITH EXPLICIT USER APPROVAL. Declared-only, like the dtor above:
    // the base ctor is PC 0x004bce10 (no status.json row -- untracked), attested as the call target of
    // cGeneralMobileFadable::cGeneralMobileFadable 0x0043f8d0, which pushes (init, type) and calls it.
    // **THIS SUPPRESSES cGeneralMobile's IMPLICIT DEFAULT CTOR IN EVERY DEPENDENT TU** -- that is the
    // known cost of the change and why its whole closure is re-gated. Any derived ctor must now carry
    // an explicit mem-initializer.
    // 16.12.2026: the parameter is the PS2-attested sInitGeneralMobile* (was `void *`); body in GenMobile.cpp.
    cGeneralMobile(eObjType type, sInitGeneralMobile *init);   // 0x004bce10 (PS2 0x003035b0)
    virtual ~cGeneralMobile();                        // ??1 body, declared-only (masked reloc). Slot 0 of this class's PRIMARY vtable 0x005362b4 holds the ??_G 0x00473b10 (ScalarDeletingDtor, declared below), which calls this body; the ??1 address is not a table entry (it occurs nowhere in backed .rdata/.data).
    void  InitialiseObject();                         // 0x004bced0  init render-obj + physics + cObject base (slot 4)
    int   UpdatePhysics();                            // 0x004bcf10  forward to the physics sub-object (@+0x58)
    int   PreparePhysics();                           // 0x004bcf20  forward to the physics sub-object (@+0x58)
    void  ShutDownObject();                           // 0x004bcef0  base teardown (declared-only; masked call)
    // 0x004bcf30 -- ATTESTED cGeneralMobile::RelinkToOcclusion(cOcclusionDeterminer*) by THREE independent
    // strands, none of them the body: (1) LR2.MAP lists RelinkToOcclusion__14cGeneralMobileFP20cOcclusion-
    // Determiner in GenMobile.cpp, and the PC layout of that TU matches the PS2 order ONE-FOR-ONE --
    // InitialiseObject 0x004bced0/0x00303720, ShutDownObject 0x004bcef0/0x00303760, UpdatePhysics
    // 0x004bcf10/0x00303790, PreparePhysics 0x004bcf20/0x003037A0, [THIS] 0x004bcf30/0x003037B0,
    // Fadable::Render 0x004bcf60/0x003037D0; (2) it is `ret 4`, i.e. exactly one pointer arg; (3) its callee
    // 0x004d40a0 sits in the cOcclusionDeterminer address block (that class's dtor 0x004d34d0 is byte-DONE
    // there), so the argument really is a cOcclusionDeterminer. It occupies slot 19 of every
    // Fadable-derived vtable.
    void  RelinkToOcclusion(struct cOcclusionDeterminer *det);   // 0x004bcf30
    void  RealDtor();                                 // 0x004bcea0  ~cGeneralMobile()
    void *ScalarDeletingDtor(char flags);             // 0x00473b10  ??_G scalar deleting dtor (ICF-shared)
};

// cGeneralMobileFadable -- a THIN cGeneralMobile SUBCLASS. IDENTIFIED 2026-08-06; every fact below is
// attested, none inferred:
//   * LR2.MAP: `__vt__21cGeneralMobileFadable` and `Render__21cGeneralMobileFadableFv` in GenMobile.cpp --
//     the class declares only Render plus a destructor.
//   * Its primary vtable 0x005308d0 is EXACTLY 20 slots and differs from cGeneralMobile's 0x005362b4 in
//     only TWO entries: slot 0 (its own ??_G 0x0042f3a0) and slot 12 (0x004bcf60 = Render). That is the
//     whole class, read straight out of .rdata -- no ordering guessed.
//   * Secondary vtable 0x00530880 @+0x58; its inline dtor restores both vptrs and goes on to
//     ~cGeneralMobile 0x004bcea0; `@88@__dt__21cGeneralMobileFadableFv` thunk 0x00493440.
//   * That thunk sits at slot 18 of TEN different secondary vtables, and LR2.MAP shows
//     `.mwcats___dt__21cGeneralMobileFadableFv` emitted in 8+ TUs -- ten subclasses inherit it.
// NOTE the earlier tree note calling cGeneralMobileFadable "a class WITH a base at +0x58, i.e. primary
// chain" was right in spirit but imprecise: it is specifically a cGeneralMobile SUBCLASS.
// Render overrides cObject's virtual slot 12 (body 0x004bcf60 not reconstructed; declared only).
struct cGeneralMobileFadable : cGeneralMobile {
    // 0x0043f8d0 is the copy the linker kept from Lego Car Bricks.cpp: cCar, cSkeleton, cWheel and cLegoCarBrick
    // call it, cGreenHudArrowThing's ctor 0x0042f140 has it inline.
    cGeneralMobileFadable(eObjType type, sInitGeneralMobile *init)   // param typed 16.12.2026 (was void *)
        : cGeneralMobile(type, init), m_fadeAmount(0.0f), m_stealth(1), m_fadeCamera(0) {}
    virtual void Render();               // slot 12 = Render 0x004bcf60 (declared-only)
    // Header inline (LR2.MAP: multidef): ??_G 0x0042f3a0, ??_GcLegoWheel 0x0044b360 and ~cLegoCar 0x00440980 have it expanded.
    virtual ~cGeneralMobileFadable() {}
    // [inferred] The PC 0x0043f8d0 ctor initializes this tail. The PC and PAL car updates
    // propagate its values from the racer to the chassis and each wheel.
    // [inferred] Fade scalar propagated to the chassis and all four wheels.
    void SetFadeAmount(float amount) { m_fadeAmount = amount; }
    // [inferred] Seen only through this camera (cHUD::StartHUD 0x0042f490).
    void ShowInCameraOnly(struct cCamera *camera) { m_fadeCamera = camera; m_stealth = 0; }
    float m_fadeAmount;      // +0x180
    int   m_stealth;         // +0x184
    struct cCamera *m_fadeCamera; // +0x188 [inferred], matched against the active camera by Render
};
LR2_CHECK(sizeof(cGeneralMobileFadable) == 0x18c);

// GenMobile.cpp. Replay checking is disabled in both retail builds, so the mode
// setter folds to the empty one-argument routine on PC.
// SIZE 0x138: LR2.MAP .bss gTheReplayChecker is 0x138 bytes, and on PC the next GenMobile.cpp object (the
// shared 2*PI constant) starts at 0x0067a1c8 = 0x0067a090 + 0x138. Every member user except the ctor
// (GenerateFilename, CheckMobile, Read/WriteOutOneUberChunk, ...) is dead-stripped on BOTH builds, so only
// the two fields the ctor zeroes are touched; their names are not recoverable.
struct cGeneralMobileReplayChecker {
    cGeneralMobileReplayChecker();              // 0x004bcdb0 (PS2 0x00303500)
    ~cGeneralMobileReplayChecker();             // empty; PC ICF-folds it into the 1-byte `ret` 0x00479030 (PS2 0x00303540)
    void SetMobileReplayCheckerMode(int mode); // PC 0x004ef550, PAL 0x00303590
    // [inferred] name. PAL 0x003035a0, called twice by cObjectList::MoveAllObjects with the frame counter and 10 or 20.
    // Empty on PC, folded into the two-argument stub 0x00489970.
    void DoMobileReplayCheck(int frame, int stage); // 0x00489970
    char  _unk00[4];      // +0x00 untouched
    int   m_unk04;        // +0x04 [inferred] zeroed by the ctor; no other user survives
    char  _unk08[8];      // +0x08 untouched
    int   m_unk10;        // +0x10 [inferred] zeroed by the ctor; no other user survives
    char  _unk14[0x124];  // +0x14 untouched (to 0x138)
    int CheckMobile(int);                                               // LR2.MAP, unused; return type [inferred]
    void DumpCheckObject(char *, cMobilePhysics *);                     // LR2.MAP, unused; return type [inferred]
    void GenerateFilename(int);                                         // LR2.MAP, unused; return type [inferred]
    void ReadInOneUberChunk(int);                                       // LR2.MAP, unused; return type [inferred]
    void RegisterMobileForChecking(cGeneralMobile *);                   // LR2.MAP, unused; return type [inferred]
    void WriteOutOneUberChunk(int);                                     // LR2.MAP, unused; return type [inferred]
};
LR2_CHECK(sizeof(cGeneralMobileReplayChecker) == 0x138);
extern cGeneralMobileReplayChecker gTheReplayChecker; // 0x0067a090 (LR2.MAP GenMobile.cpp .bss; was g_mobileReplayChecker, guessed)

// Registration pointer(s) the engine/game link pass calls GetVersionNum (vtable slot 2) through.
// NAMES ATTESTED: LR2.MAP .sdata pRegisterX; PC slot value read from the image = &gRegisterX.
struct cClassRegistration;
extern cClassRegistration *pRegisterGenMobile;   // 0x0054a430  (GenMobile.cpp)

#endif // LR2_GENMOBILE_H
