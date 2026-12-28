// GenMobile.cpp — cGeneralMobile (PC reconstruction). PS2 oracle: GenMobile.cpp.
// See include/GenMobile.h for layout/anchors. Backend: base.

#include "GenMobile.h"
#include "Renderer.h"
#include "InitGeneralMobile.h"
#include "MathsConstants.h"

// gTheReplayChecker (PC 0x0067a090; LR2.MAP GenMobile.cpp .bss, 0x138) -- the file-scope replay checker. Its
// load-time initializer (0x004bcdd0 -> 0x004bcde0 ctor call, 0x004bcdf0 atexit of 0x004bce00 dtor call) is
// compiler-generated from this definition.
cGeneralMobileReplayChecker gTheReplayChecker;

// cGeneralMobileReplayChecker::cGeneralMobileReplayChecker()  (OG 0x004bcdb0, 0x1c; PS2 0x00303500)
cGeneralMobileReplayChecker::cGeneralMobileReplayChecker()
{
    SetMobileReplayCheckerMode(0);
    m_unk04 = 0;
    m_unk10 = 0;
}

// cGeneralMobileReplayChecker::~cGeneralMobileReplayChecker()  (PS2 0x00303540) -- empty; on PC the
// out-of-line `ret` folds with every other empty member (0x00479030).
cGeneralMobileReplayChecker::~cGeneralMobileReplayChecker()
{
}

// PS2 0x00303590. Empty on PS2 and PC.
void cGeneralMobileReplayChecker::SetMobileReplayCheckerMode(int /*mode*/)
{
}

// PS2 0x003035a0. Empty on PS2 and PC.
void cGeneralMobileReplayChecker::DoMobileReplayCheck(int /*frame*/, int /*stage*/)
{
}

// cGeneralMobile::cGeneralMobile(eObjType, sInitGeneralMobile*)  (OG 0x004bce10, 0x8c; PS2 0x003035b0)
// cObject gets the whole record and the physics subobject (the `this ? this+0x58 : 0` conversion), the
// cMobilePhysics base gets init+0x34; then the model is created at the body's own position/orientation.
// The PS2 twin dispatches GetPosition/GetQuaternion through the +0x58 vtable; the PC inlines both header
// accessors (`test [esi+0xa4]` twice), arguments evaluated right to left (quaternion first).
// Plain `this`: cMobilePhysics : cAtomPhysics (rebased 17.12.2026), so the implicit derived->base conversion
// is the null-guarded +0x58 adjust.
cGeneralMobile::cGeneralMobile(eObjType type, sInitGeneralMobile *init)
    : cObject(type, init, this), cMobilePhysics(this, &init->mobilePhysics)
{
    CreateRenderObject(init->modelFile, GetPosition(), GetQuaternion(), (int)init->renderFlag);
}

// cGeneralMobile::~cGeneralMobile()  (OG 0x004bcea0, 0x30 bytes) — MI base dtor. Install cGeneralMobile's
// own vtables (primary 0x005362b4 @+0, secondary derived 0x00536264 @+0x58), run the fade-out helper
// (0x004aa530, this in ecx), then RESTORE the base secondary interface vtable (0x00531c3c @+0x58, shared by
// cCamera/cTerrain2 too) via the branchless `this ? this+0x58 : 0` null-guard, then CALL the cObject base
// dtor 0x004a2ed0 (not a tail-jmp — esi/edi are restored after). VC6 keeps it out-of-line.
// **FULLY COMPILER-GENERATED as of 2026-08-06.** The vtables (primary 0x005362b4 @+0, secondary 0x00536264
// @+0x58) and the branchless `this ? this+0x58 : 0` cFadableBase_vt58 restore used to be written by hand
// here; cGeneralMobile is a real `: cObject, cMobilePhysics`, so MSVC emits all of it from the class shape.
// The body is just the fade-out helper. Defined under the VIRTUAL name (this IS ~cGeneralMobile, PC
// 0x004bcea0) so that MSVC also emits ??_G 0x00473b10 and the adjustor{88} thunk 0x0048da40. The HEADER's
// `virtual ~cGeneralMobile();` stays declared-only -- that is what keeps every subclass dtor tail-jmping.
cGeneralMobile::~cGeneralMobile()
{
    ((cObject *)this)->DeleteRenderObject();   // 0x004aa530 -- attested cObject::DeleteRenderObject
}

// cGeneralMobile::~cGeneralMobile() [scalar deleting destructor]  (OG 0x00473b10, 0x1e bytes) — the
// cGeneralMobile base's own MSVC ??_G thunk: run ~cGeneralMobile() (RealDtor 0x004bcea0), then operator
// delete(this) iff the deleting flag (hidden arg bit0) is set. ICF-folded: this single thunk sits in
// slot 0 of the cGeneralMobile vtable 0x005362b4 AND ~8 thin-subclass vtables whose destructor is trivial.
// (No hand-written body: MSVC auto-emits ??_GcGeneralMobile@@UAEPAXI@Z from the virtual destructor above.)

// cGeneralMobile::InitialiseObject()  (OG 0x004bced0, 0x1d bytes; PS2 0x00303720, vtable slot 4) — initialise
// the owned render object (@+0x48), then the embedded mobile-physics sub-object (@+0x58, passed `this`), then
// run the cObject base init.
void cGeneralMobile::InitialiseObject()
{
    ((cRenderObject *)((void *)this->cObject::m_renderObject))->Initialise();
    InitMobilePhysics((cObject *)this);   // implicit this-adjust to the @+0x58 base: no null check
    cObject::InitialiseObject();
}

// cGeneralMobile::ShutDownObject()  (OG 0x004bcef0, 0x12 bytes; PS2 0x00303760, 44B, vtable slot 7) — run the
// cObject base shutdown, then shut down the owned render object (@+0x48).
// ICF FOLD, DELIBERATE: the PC address 0x004bcef0 is shared with cGeneralStatic::ShutDownObject
// (src/genstatic/GenStatic.cpp, PS2 0x00303170). LR2.MAP attests BOTH as separate 44-byte functions in
// their own TUs (GenMobile.cpp / GenStatic.cpp); they are identical in shape, so MSVC's COMDAT folding
// collapsed them into one PC function. Two source definitions is the CORRECT model -- do not delete either
// and do not repoint one class's callers at the other.
void cGeneralMobile::ShutDownObject()
{
    cObject::ShutDownObject();
    ((cRenderObject *)((void *)this->cObject::m_renderObject))->ShutDown();
}

#include "TerrainOcclusion.h"   // cOcclusionDeterminer -- the arg type and the 0x004d40a0 callee
#include "Camera.h"

// cGeneralMobile::RelinkToOcclusion(cOcclusionDeterminer*)  (OG 0x004bcf30, 0x21 bytes; PS2
// RelinkToOcclusion__14cGeneralMobileFP20cOcclusionDeterminer 0x003037B0) -- hand this mobile's render
// info, radius and position to the occlusion determiner so it can re-bucket the object.
// DISCOVERED 2026-08-07 by the vtable walk (slot 19 of every Fadable-derived vtable, no status.json row);
// see include/GenMobile.h for the three-strand attestation of the name.
// The three arguments are pushed right-to-left, so they read (renderInfo, radius, pos) in source order.
void cGeneralMobile::RelinkToOcclusion(cOcclusionDeterminer *det)
{
    // The radius is read into a NAMED LOCAL first: the OG evaluates it BEFORE the other two arguments
    // (`fld [ecx+50h]` is the very first instruction) and passes it through the x87 stack via
    // `fstp [esp]`. Passing the member inline instead makes MSVC copy it as an integer dword
    // (`mov edx,[ecx+50h]` / `push edx`), which is a 7-instruction LOGIC divergence. Same shape as
    // cObject::LinkToOcclusion (ObjectControl.cpp), which also stages the radius in a local.
    float radius = m_occlRadius;
    det->GetOcclusionLink(cObject::m_renderObject->m_position, radius, m_occlusionLink);
}

// cGeneralMobile::UpdatePhysics()  (OG 0x004bcf10, 0x08 bytes; PS2 0x00303790, vtable slot) — tail-call the
// embedded mobile-physics sub-object (@+0x58) to integrate this frame's motion.
int cGeneralMobile::UpdatePhysics()
{
    return StandardUpdatePhysics();
}

// cGeneralMobile::PreparePhysics()  (OG 0x004bcf20, 0x08 bytes; PS2 0x003037a0, vtable slot) — tail-call the
// embedded mobile-physics sub-object (@+0x58) to set up this frame's forces before integration.
int cGeneralMobile::PreparePhysics()
{
    return StandardPreparePhysics();
}

#include "RenderObject.h"     // cRenderObject::RenderShadow (0x004a9cb0, name attested this tick)

// The render object's own vtable, reached for slot 1 (+0x04). cRenderObject in include/RenderObject.h is a
// NON-polymorphic method view, and adding virtuals there would change its layout for eleven includers --
// so this is a TU-local placeholder view instead. [INFERRED slot name]

// cGeneralMobileFadable::Render()  (OG 0x004bcf60, 0xa3 bytes; PS2 Render__21cGeneralMobileFadableFv
// 0x3037d0, primary vtable slot 12) -- fade-aware draw; overrides the virtual cObject::Render.
//
// SIZE 0xa3 RE-DERIVED AND CONFIRMED CORRECT: `ret` at 0x004bd002, thirteen `90` bytes, next function at
// the 16-byte-aligned 0x004bd010.
//
// FP PRESENT BUT ACCEPTED, per the corrected filter: about ten x87 ops, all plain fld/fcomp/fstp against
// the two pooled constants, with NO FXCH, no FLD STn, no FSTP ST0 cleanup, no trig and no loop. Stack
// discipline is the discriminator, not the presence of floating point.
//
// THE RENDER OBJECT IS RE-READ AT EVERY USE. The OG loads [esi+0x48] separately for the null test, for each
// fade store and for each call -- five times in all -- so it is deliberately NOT hoisted into a local. Same
// for the fade value at +0x180, which is `fld`-ed fresh four times.
//
// BOTH ARMS ARE WRITTEN OUT IN FULL. The visible and non-visible paths differ only in the final call (the
// render object's slot 1 versus cRenderObject::RenderShadow), and the twin has them as two complete blocks
// -- the OG does not tail-merge them, so neither does the source.
void cGeneralMobileFadable::Render()
{
    if (m_renderObject != 0 && (m_stealth != 0 || gCurrentCamera == m_fadeCamera)) {
        if (((cObject *)this)->IsVisible() == 1) {
            if (m_fadeAmount > 0.0f)
                m_renderObject->m_fadeAmount = (m_fadeAmount);
            if (m_fadeAmount < 1.0f)
                m_renderObject->Render();
        } else {
            if (m_fadeAmount > 0.0f)
                m_renderObject->m_fadeAmount = (m_fadeAmount);
            if (m_fadeAmount < 1.0f)
                m_renderObject->RenderShadow();
            if (m_fadeAmount <= 0.0f)
                gpRenderer->RenderUnseen(*m_renderObject);      // port
        }
    }
}

// cRegisterGenMobile -- object-registry factory for cGeneralMobile.
#include "ClassRegistration.h"
struct cRegisterGenMobile : cClassRegistration {
    cRegisterGenMobile() : cClassRegistration("cGeneralMobile") {}   // inlined in the start-up code 0x004bd020
    void *MakeGameObj(int version, void *initData);                  // 0x004bd040
};
cRegisterGenMobile gRegisterGenMobile;   // 0x0067a070  (LR2.MAP: object,global in GenMobile.cpp)
cClassRegistration *pRegisterGenMobile = &gRegisterGenMobile;   // 0x0054a430

// cRegisterGenMobile::MakeGameObj(int, void *)  (PC 0x004bd040, PAL 0x003038e0) -- object type 9. Bit 2 of the
// control word is forced on for every object this factory spawns.
#include "InitGeneralMobile.h"
void *cRegisterGenMobile::MakeGameObj(int /*version*/, void *initData)
{
    sInitGeneralMobile *init = (sInitGeneralMobile *)initData;
    init->SetSleepingUpdate(1);
    return new cGeneralMobile(9, init);
}
