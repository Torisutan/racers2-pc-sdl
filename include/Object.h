#ifndef LR2_OBJECT_H
#define LR2_OBJECT_H
#include "LayoutCheck.h"

// Object Control.cpp — cObject, the engine game-object grand-base. PS2 oracle: Object Control.cpp
// owns cObject::cObject / ~cObject / InitialiseObject / ShutDownObject / StoreSubFrameState /
// LinkToParent / etc. (LR2.MAP). PC cObject cluster ~0x004a2dd0-0x004a37f0.
//
// SPINE HEADER (consumer view). `cObject` previously had NINE definitions across the tree
// (BonusAIObject.h, BonusGames.h, BonusVortex.h, EngineLinking.cpp, EnsureObjectsLinked.cpp,
// FoyerCtor.cpp, NPCText.cpp, NPCTextCtor.cpp, ObjectControl.cpp) in three incompatible styles:
// a polymorphic base padded to 0x58 (foyer/npctext), a 4-slot polymorphic base (the bonus headers),
// a bare DontUnlinkMe() stub (engine), and a non-virtual explicit-vtable owner model reconstructing
// the base dtor by hand (ObjectControl.cpp). This header is the ONE definition every CONSUMER shares.
// ObjectControl.cpp (the owner that reconstructs the base ctor/dtor with a hand-managed vtable) keeps
// its own richer named-field model for now — a deliberate second definition, not resolved here.
//
// EVERY fact below is retail/PS2 evidence, not inference:
//   * ctor signature      cObject::cObject(eObjType,sInitCObject*,cAtomPhysics*)   PS2 0x00215d50
//                         (LR2.MAP demangle; PC FUN_004a2e20)
//   * virtual ~cObject()  PS2 0x00216170 / PC 0x004a2ed0 (RealDtor; the base-dtor tail-call target of
//                         ~50 subclass dtors). Scalar-deleting ??_G at PC 0x004534e0.
//   * InitialiseObject()  PS2 0x00216220 / PC 0x004a2f10   (retail vtable slot 4)
//   * ShutDownObject()    PS2 0x00216380 / PC 0x004a2fe0   (retail vtable slot 7)
//   * StoreSubFrameState  PS2 0x002163e0 / PC 0x004a3010   (retail vtable slot 1)
//   * DontUnlinkMe()      PS2 0x00216530 / PC 0x00479030   (ICF-folded empty stub)
//   * size 0x58           three independent TUs (FoyerCtor.cpp cFoyerManager, NPCTextCtor.cpp
//                         cNPCTextManager, and Object Control.cpp's own +0x54 last field) agree.
//   * retail vtable @ PC 0x00535240 read directly: 20 slots (0x50 bytes) then PI (0x40490fdb) —
//         slot 0 = 0x004534e0 (??_G),   slot 1 = 0x004a3010 (StoreSubFrameState),
//         slot 4 = 0x004a2f10 (InitialiseObject), slot 7 = 0x004a2fe0 (ShutDownObject).
//     Only slots 0..3 are modelled here (the ones any consumer reaches); derived classes declare
//     their own new virtuals from slot 4 up, exactly as the retail derived vtables are laid out.

// eObjType — the 1-dword cObject type tag passed BY VALUE to the base ctor. Its ctor stores
// id = category << 8 (PC FUN_00401410; e.g. cBonusGameManager passes eObjType(9) => 0x900).
struct eObjType {
    int id;
    eObjType(int category);          // FUN_00401410 (extern): id = category << 8
    // No copy ctor. Callers pass the plain category (`cObject(9, init, 0)`): MSVC then builds the tag in the
    // outgoing argument slot. A ctor that hands its own tag on pushes the dword (0x0043f8d0, 0x0042f140).
};

#include "ObjectControlWord.h"  // cObjectControl
#include "TerrainOcclusion.h"   // cOcclusionLink (embedded at +0x4c)
#include "InitCObject.h"   // sInitCObject (moved to its own header 27.11.2026; text unchanged)

struct cAtomPhysics;                 // opaque physics body           (attested cObject ctor param 3)

// cObject — engine game-object grand-base. Polymorphic (vptr @ +0), size 0x58. Only the retail
// vtable slots 0..3 are named; derived classes append their own virtuals from slot 4 (matching the
// retail derived vtables). Field interior is NAMED since the 27.11.2026 spine run (see the data block
// at the end of the struct); offset asserts follow the struct.
struct cObject {
    // NAME ATTESTED: LR2.MAP cObject::ObjectsNeedOccluding (Object Control.cpp .sdata, right after
    // cObjectList::MaxObjects). Armed on every object init.
    static int ObjectsNeedOccluding;   // 0x005499b8
    cObject(eObjType type, sInitCObject *init, cAtomPhysics *physics);  // FUN_004a2e20 (PS2 0x215d50)
    // Slots 0..3 exist to keep the vptr (and therefore the 0x58 layout) correct; the owner TU defines the
    // real bodies under non-virtual names (RealDtor / StoreSubFrameState). They were declared-only, which
    // left 16 unresolved reference sites. Giving them inline bodies is CODEGEN-NEUTRAL BY CONSTRUCTION: a
    // declared-only symbol still emitted the identical `call` with a masked reloc, so defining it changes
    // only what the reloc resolves to, never the instruction stream. The dtor forwards to the real body so
    // the definition is also semantically right; slots 1..3 are never called through this view.
    // ============ THE FULL 20-SLOT PRIMARY VTABLE, IN ATTESTED ORDER ============
    // DECODED 2026-08-06 from the retail vtable at 0x00535240 (cGeneralMobile's copy 0x005362b4 overrides
    // exactly slots 4, 7, 8, 9, 19). Base bodies are ICF-folded stubs, identified by `ret` form:
    // 0x004038d0 `ret` · 0x004038e0 `ret 8` · 0x004038f0 `xor eax,eax; ret 8` · 0x00403900
    // `xor eax,eax; ret 4` · 0x00403910 `xor eax,eax; ret` · 0x00403920 `mov eax,1; ret` · 0x00403930 `ret 4`.
    //
    // NAMES (07.12.2026, user-approved rename): slots 4 and 7 carry their PS2 names InitialiseObject /
    // ShutDownObject. Base calls are written as the dev did -- qualified (`cGeneralStatic::InitialiseObject()`),
    // which keeps them direct calls; the gate proved every DONE golden unchanged. Slot 6 likewise
    // carries UpdateObject.
    //   * NOT `vslotN`: three derived headers use that for their own padding; the clash is a hard C2555.
    // Slots 8/9 ARE named -- `UpdatePhysics`/`PreparePhysics` collide with nothing on cObject. They are
    // ALSO declared on cMobilePhysics (slots 11/12), and living in BOTH vtables is what forces the
    // primary-`this` convention and makes the SECONDARY slot an `@88@` adjustor thunk.
    virtual ~cObject();                  // slot  0  (real body PC 0x004a2ed0; ??_G 0x004534e0)
    virtual void StoreSubFrameState(const struct Vector &pos, const struct Quaternion &rot);  // slot  1  PC 0x004a3010 (PS2 0x2163e0)
    virtual void YouveBeenLinked() {}    // slot  2  0x004038d0 stub `ret` (post-link notify)
    virtual void YouveBeenUnlinked() {}           // slot  3  0x004038d0 stub `ret` (post-unlink notify)
    virtual void InitialiseObject();               // slot  4  0x004a2f10 (PS2 InitialiseObject__7cObjectFv 0x216220)
    virtual int  ReInitialisable() { return 1; }          // slot  5  0x00403920 `mov eax,1; ret`
    virtual int  UpdateObject(float /*dt*/) { return 0; }  // slot  6  0x00403900 `xor eax,eax; ret 4` (PS2 UpdateObject__7cObjectFf)
    virtual void ShutDownObject();                 // slot  7  0x004a2fe0 (PS2 ShutDownObject__7cObjectFv 0x216380)
    virtual int  UpdatePhysics() { return 0; }     // slot  8  0x00403910 `xor eax,eax; ret`
    virtual int  PreparePhysics() { return 0; }    // slot  9  0x00403910 `xor eax,eax; ret`
    virtual void UpdateCollision() {}                    // slot 10  0x004038d0 `ret`
    virtual void PreRenderFunc() {}                // slot 11, PAL/MAP PreRenderFunc__7cObjectFv
    // slot 12 = Render 0x004aa790 (PS2 Render__7cObjectFv 0x218be0; body in src/object/ObjectRendering.cpp).
    // Named 2026-12-11: it replaces both the old `objSlot12` placeholder and a separate non-virtual
    // `Render()` callee view of the same function; every subclass's Render() is now its override.
    virtual void Render();                         // slot 12  0x004aa790
    virtual void RenderDirectly(void * /*ctx*/) {}      // slot 13  0x00403930 `ret 4` (PS2 RenderDirectly__7cObjectFPv)
    virtual int  GetSpecialType() { return 0; }         // slot 14  0x00403910
    // slot 15 = ProcessMessage(String24&, void*). NAMED 30.11.2026: cLegoCar's primary vtable 0x00531604
    // holds 0x004439f0 (byte-matched cLegoCar::ProcessMessage, PS2 ProcessMessage__8cLegoCarFR8String24Pv)
    // at +0x3c, and every message sender (CarAI, LegoRacer, WeaponSlizer, the collision overrides) dispatches
    // vtbl+0x3c. Base body is the shared `ret 8` stub. Derived same-signature members become overrides
    // (primary chain, so `this` is unchanged); no tree code calls ProcessMessage unqualified on itself.
    virtual void ProcessMessage(struct String24 &/*msg*/, void * /*param*/) {}   // slot 15  0x004038e0 `ret 8`
    virtual int  GetCameraMode() { return 0; }         // slot 16  0x00403910
    virtual int  SpecialCameraControl(struct cCamera *, int &) { return 0; }   // slot 17  0x004038f0 `xor eax,eax; ret 8`
    virtual void LinkToOcclusion(struct cOcclusionDeterminer *det); // slot 18  0x004a30e0 (body: src/object/ObjectControl.cpp)
    // PAL multidef and PC slot 19 (ret 4); cGeneralMobile overrides this.
    virtual void RelinkToOcclusion(struct cOcclusionDeterminer *) {}
    // ========================== end of the 20-slot vtable ==========================

    // The ROOT engine-object destructor body, as a NON-VIRTUAL callee. Subclass destructors chain it
    // with a direct `mov ecx,this; call` — never a vcall — so the consumer view needs a non-virtual
    // handle on it. This is the SAME entity as `virtual ~cObject()` above (PC 0x004a2ed0); the owner TU
    // src/object/ObjectControl.cpp models cObject non-polymorphically and DEFINES it under this name
    // (?RealDtor@cObject@@QAEXXZ), which is what every chained subclass dtor here links against.
    // `virtual ~cObject()` is retained only to keep the vptr (and therefore the 0x58 layout) correct for
    // consumers; it stays declared-only. The two cObject models still differ — see the header note above.
    void RealDtor();                 // FUN_004a2ed0 (PS2 0x216170) ~cObject, non-virtual callee view
    void SetFading(int fade);        // FUN_004a3120 (PS2 0x216590) -- attested cObject::SetFading
    // FUN_004aa540. **NAME NOW ORACLE-ATTESTED** (2026-08-13): the PS2 twin of cWeaponPickup::Render calls
    // it as `IsVisible__7cObjectFv`. It was previously carried only as an INFERRED local view
    // (`cBPVisGate::ShouldRender`) in src/bonusgame/BonusGamePickups.cpp -- see the note there. Per-frame
    // visibility/LOD gate: returns non-zero when the object should be drawn. Declared-only, non-virtual.
    int  IsVisible();
    // PS2-attested (CreateRenderObject__7cObjectFRC9sFileNamePC6VectorPC10Quaternioni, Object Rendering.cpp).
    void CreateRenderObject(const struct sFileName &file, const struct Vector *pos,
                            const struct Quaternion *quat, int flags);   // 0x004aa410
    void DeleteRenderObject();      // FUN_004aa530 -- free this->m_renderObject (@+0x48); attested
    void LinkToParent(cObject *parent, int flag); // PC 0x004a3040, PAL 0x00216420
    void UnlinkFromParent(int flag);  // PC 0x004a3090, PAL 0x002164b0
    void UpdateCollObjectPosition(); // 0x004e6a30 (PS2 UpdateCollObjectPosition__7cObjectFv 0x217d90; body src/motion/ObjectMotion.cpp)
    static cObject *GetcObject(const struct String24 &name, int mode, struct cLayerMask *layer); // 0x004a37f0 (PS2 0x216dc0)
    void DontUnlinkMe();             // FUN_00479030 (PS2 0x216530; ICF-folded empty stub)

    // ===== DATA MEMBERS (spine run 27.11.2026; was one `_pad04[0x54]` blob) =====
    // Offsets read directly from the PC ctor FUN_004a2e20 (every store below) and its PS2 twin
    // __ct__7cObjectF8eObjTypeP12sInitCObjectP12cAtomPhysics 0x00215d50, whose layout is the PC one
    // shifted by -4 (PS2 keeps the vptr LAST, at +0x54). Member NAMES are repo-local (the PS2 ELF carries
    // no member names); they describe the attested use. The owner TU src/object/ObjectControl.cpp still
    // carries its own non-polymorphic model with the same offsets.
    int            m_objType;        // +0x04  eObjType id (category<<8 | order); `>>8` = object type
    cObjectControl m_State;          // +0x08
    cObjectControl BackupState;      // +0x0c  the control word as InitialiseObject found it
    String24       m_objName;        // +0x10  own name (GetcObject key)
    String24       m_objParentName;  // +0x28  parent name (InitialiseObject auto-links when non-empty)
    cObject       *m_objParent;      // +0x40  parent link (LinkToParent / UnlinkFromParent)
    sInitCObject  *m_objInit;        // +0x44  spawn descriptor the object was built from (0 if none)
    struct cRenderObject *m_renderObject; // +0x48  render object (DeleteRenderObject frees it)
    cOcclusionLink m_occlusionLink;  // +0x4c  PS2 GetOcclusionLink(..., cOcclusionLink&) gets this+0x48 (PS2
                                     //        layout -4); ctor level -1, shift 0, index 0 [member name inferred]
    float          m_occlRadius;     // +0x50  cached occlusion radius (ctor 0x4f000000 = 2^31)
    cAtomPhysics  *m_physics;        // +0x54  physics body (ctor param 3); last field, size 0x58

    // [inferred] name and inline form: IsVisible 0x004aa540 loads the radius before the depth it is added to,
    // as an inlined getter does.
    float GetRadius() const { return m_occlRadius; }
};

// Compile-time layout checks (VC6-safe negative-array form). sizeof is the attested 0x58.
LR2_CHECK(sizeof(cObject) == 0x58);
LR2_CHECK(sizeof(String24) == 0x18);
LR2_CHECK((unsigned)&((cObject *)0)->m_objName == 0x10);
LR2_CHECK((unsigned)&((cObject *)0)->m_objParent == 0x40);
LR2_CHECK((unsigned)&((cObject *)0)->m_renderObject == 0x48);
LR2_CHECK((unsigned)&((cObject *)0)->m_physics == 0x54);

#endif // LR2_OBJECT_H
