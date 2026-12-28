// Lego Bricks.cpp - cLegoBrickObject. PS2 twin Lego Bricks.cpp / cLegoBrickObject. Backend base.

#include "LegoBricks.h"
#include "Renderer.h"
#include "Object.h"         // cObject::IsVisible 0x004aa540 (ORACLE-ATTESTED)
#include "RenderObject.h"   // cRenderObject::SetPosition 0x004a9d90 + m_model / m_fadeAmount
#include "Models.h"         // cModel (m_detailLevels / m_detailCount, RenderDirectly 0x004a7510) + cDetailLevel
#include "RenderGroup.h"    // cRenderGroup (0x3c stride, draw flags f6)
#include "MathsConstants.h"


// Draw every group of the model as a wireframe, or no longer. Name [inferred]; Render expands it twice.
static inline void SetWireframe(cModel *model, int on)
{
    for (int i = 0; i < model->m_detailCount; i++) {
        int numGroups = model->m_detailLevels[i].groupCount;
        cRenderGroup *group = model->m_detailLevels[i].groups;
        for (int j = 0; j < numGroups; j++, group++) {
            group->SetFlag1(on);
            group->SetFlag2(on);
        }
    }
}

// cLegoBrickObject::Render()  (OG 0x00403bf0, 0x113 -- pc_size CORRECTED in 28k from a wrong 0x15d;
// vtable 0x0052f368 slot 12) -- the WIREFRAME-FADE pass. Decoded 28k, written 28l.
//
// THE GUARD IS NOT INFERRED: bit 0x100 of m_stateFlags is the "wireframe fading" bit, because the
// sibling EndFadingWireframeEffect (0x00403f90) in this same TU clears exactly 0xfffffeff.
//
// SHAPES PINNED FROM --dump-og:
//  (1) THE RENDER OBJECT IS RE-READ. It is loaded once for the null test, then loaded AGAIN from
//      +0x48 after IsVisible returns (`mov ebp,[ebx+72]`) -- never cached in a local.
//  (2) THE SAME LOOP RUNS BEFORE AND AFTER THE DRAW, once to set two bits of every group's flags and once to clear them
//      (SetWireframe above): retail merges the two bit fields into `or 6` and `and 0xfff9`.
//  (3) THE MIDDLE IS A WHOLE-STRUCT ASSIGNMENT WITH ONE FIELD OVERWRITTEN: `Vector t = vecE0;` emits
//      all three dword stores, then `t.y = fF0;` immediately overwrites [esp+20]. The dead store is
//      the OG's, not an accident.
//  (4) renderObj+0xc0 IS A FLOAT, not a pointer: the two masked 10-byte stores hold 0x00000000 and
//      0x3f000000, READ OUT OF THE IMAGE -- i.e. 0.0f then 0.5f. VC6 stores float literals as
//      integer immediates, which is exactly that encoding.
void cLegoBrickObject::Render()
{
    if (m_renderObject == 0)
        return;
    if (!IsVisible()) {
        gpRenderer->RenderUnseen(*m_renderObject);      // port
        return;
    }

    cRenderObject *ro = m_renderObject;
    if (m_stateFlags & 0x100) {
        cModel *model = ro->m_model;
        SetWireframe(model, 1);
        ro->m_fadeAmount = 0.0f;
        ro->SetPosition(m_wireframeStart);
        model->RenderDirectly(*ro);

        Vector end = m_wireframeStart;
        end.y = m_wireframeY;
        SetWireframe(model, 0);
        ro->m_fadeAmount = 0.5f;
        ro->SetPosition(end);
        ro->Render();
    } else {
        ro->m_fadeAmount = 0.0f;
        ro->Render();
    }
}

// cLegoBrickObject::Activate()  (OG 0x00403d10, 0x3d; PS2 0xb0) -- the exact complement of
// cLegoBrickObject::Deactivate (0x00403d50, banked byte-identical in src/brick/BrickBuilder.cpp): clear the
// placement counter @+0xdc, SET flag bits 4|5 @+0xb4, then clear the two hide/sleep bits (3 and 2) @+8.
// Deactivate clears bit 4 and SETS those same two bits, so the pair is symmetric field-for-field.
//
// NAME PINNED BY A SIX-DEEP ONE-TO-ONE ORACLE BRACKET. LR2.MAP's Lego Bricks.cpp lists consecutively
// UpdateObject / Render / Activate / Deactivate / SelectBrick / DeselectBrick, and the PC addresses run
// 0x00403a50 / 0x00403bf0 / THIS 0x00403d10 / 0x00403d50 / 0x00403da0 / 0x00403db0 in exactly that order.
// Activate is the only unrowed row in the run, and `c3` (no stack argument) fits its signature.
//
// **THE NEVER-TAKEN RE-TEST IS WRITTEN LITERALLY, AND HERE IT IS THE LIVE BRANCH.** Deactivate's note
// records this construct as a documented non-floor: after the bit is forced, the source re-tests it and
// conditionally ORs 0x02000000. In Deactivate the bit is SET, so the inner block is dead; here the bit is
// CLEARED, so `(f & 8) == 0` is always true and the OR always runs -- same source shape, opposite polarity,
// and both stores are real. THE ASYMMETRY IS ALSO THE OG's: the bit-3 block carries the re-test and the
// 0x02000000 follow-up, the bit-2 block does NOT.
//
// The flag word is CACHED in a local across the first block (one load, two stores) and RE-LOADED for the
// second, exactly as Deactivate does. The +0xb4 / +0xdc / +8 offsets stay folded into the addressing mode.
void cLegoBrickObject::Activate()
{
    m_coveredCount = 0;
    m_stateFlags |= 0x30;

    m_State.SetSleepingRender(0);
    m_State.SetSleepingUpdate(0);
}

// cLegoBrickObject::SelectBrick()  (OG 0x00403da0, 15 bytes; PS2 0x002c1720) -- mark the brick selected by
// setting bit 0x20 in the state-flags word @+0xb4.
void cLegoBrickObject::SelectBrick()
{
    m_stateFlags |= 0x20;
}

// cLegoBrickObject::DeselectBrick()  (OG 0x00403db0, 0x4a bytes, ends 0x00403dfa then SIX `90`;
// PS2 0x002c1730) -- clear the selected bit @+0xb4, then flip the object's visibility flag @+8 one way or
// the other depending on whether bit 0x10 of the state word survived.
//
// **THIS IS THE 32e REDUNDANT FLAG CONSTRUCT, TWICE, MIRRORED -- and both halves are written literally.**
// The else-arm is 32e's SET form verbatim (`or al,8` / `test al,8` / store / `jnz` / `or eax,0x2000000` /
// store). The if-arm is its CLEAR twin: `and al,0xf7` / `test al,8` / store / `jnz` / `or eax,0x2000000` /
// store. In both the flag is written and IMMEDIATELY RE-TESTED, with the 0x2000000 set on a branch that
// cannot be taken; the inner test keeps its redundant mask and `(f & 0xfffffff7) | 8` folds to a bare
// `or al,8` because the mask is the exact complement.
//
// **THE ONE PROBE: THE INNER RE-TEST IS `== 0` IN BOTH ARMS, EVEN THOUGH THE OUTER TESTS ARE OPPOSITE.**
// Writing the if-arm's inner test as `!= 0` -- the "mirror" the arm's own outer condition suggests --
// emitted `jz` where the OG has `jnz`: ONE control-flow instruction wrong out of 27 (96.3 / 85.7 CF).
// The dead 0x2000000 branch is always the "bit came out CLEAR" branch, whichever way the flag was moved.
//
// BRANCH-ARM ORDER IS FALL-THROUGH: `test al,0x10` / `jz` sends the CLEARED case to the far arm, so the
// if-arm is the bit-SET case.
//
// TWO PIECES OF SCHEDULING, NOT SOURCE ORDER: `mov al,dl` copies the low byte of the NEW +0xb4 value so the
// `test al,0x10` can run before eax is reloaded, and `mov eax,[ecx+8]` is hoisted BETWEEN that test and its
// branch. Writing the plain source reproduces both.
void cLegoBrickObject::DeselectBrick()
{
    m_stateFlags &= ~0x20;
    if (m_stateFlags & 0x10)
        m_State.SetSleepingRender(0);
    else
        m_State.SetSleepingRender(1);
}

// cLegoBrickObject::EndFadingWireframeEffect()  (OG 0x00403f90, 16 bytes; PS2 0x002c19a0) -- clear the
// "wireframe fading" flag bit 0x100 in the state word @+0xb4.
void cLegoBrickObject::EndFadingWireframeEffect()
{
    m_stateFlags &= ~0x100;
}

// cLegoBrickObject::InitialiseObject()  (OG 0x004039c0, 108 bytes; PS2 0x002c10a0) -- chain the base
// static-object init, reset the brick's state (flags@+0xb4=1, +0xc8/+0xdc=0, wireframe pos@+0xb8=0),
// cache the model pointer (into +0xd4 and its duplicate +0xd8), then Deactivate the brick.
void cLegoBrickObject::InitialiseObject()
{
    cGeneralStatic::InitialiseObject();
    m_stateFlags = 1;
    field_c8 = 0;
    m_coveredCount = 0;
    m_wireframePos = Vector(0, 0, 0);
    m_model = GetModelPointer();
    m_modelDup = m_model;
    Deactivate();
}

// cLegoBrickObject::ShutDownObject()  (OG 0x00403a30, 0x15 bytes; PS2 0x002c1100) -- if a model
// duplicate was cached, write it back into the render object's model slot (m_renderObj+8), then chain
// the base cGeneralStatic::ShutDownObject (which does cObject::ShutDownObject + cRenderObject::ShutDown).
// On PS2 the base ShutDown was inlined; on PC it is a real tail-call to 0x004bcef0.
void cLegoBrickObject::ShutDownObject()
{
    if (m_modelDup)
        m_renderObject->m_model = (cModel *)m_modelDup;   // cObject::m_renderObject @+0x48 -> cRenderObject::m_model @+8
    cGeneralStatic::ShutDownObject();
}

// The two vtables for the multiply-inherited cLegoBrickObject (primary 0x0052f368 @+0, secondary
// cAtomPhysics-subobject 0x0052f318 @+0x58) are no longer named here: since 2026-08-06 the class REALLY
// derives from cGeneralStatic, so MSVC emits both stores itself in the ctor and the destructor.

// cLegoBrickObject::cLegoBrickObject(sInitLegoBrickObject&)  (OG 0x00403890, 0x36 bytes; PS2 0x002c0fa0) --
// construct the cGeneralStatic base with an eObjType(9)=0x900 tag (passed by value) and the init
// descriptor, clear the model duplicate @+0xd8, then install both vtables (primary @+0, secondary
// cAtomPhysics @+0x58).
//
// **RE-ATTEMPTED 2026-08-06 with a REAL mem-initializer.** The old note recorded this as the documented
// eObjType-byval ctor floor: the OG builds the eObjType(9) temp DIRECTLY in the outgoing argument slot
// (`push ecx` reserve; `mov ecx,esp`; `push 9`; `call`), and modelling the base ctor as a plain method
// made MSVC materialize the temp in a separate local and copy it. It also said the fix "would require
// re-homing every field onto a polymorphic cGeneralStatic base (invasive)" — which is exactly what the
// @88@ adjustor-thunk conversion does anyway, so the init-list form is now available for free.
//
// **20t: `m_modelDup` MOVED FROM THE BODY INTO THE MEM-INITIALIZER LIST.** The OG order is
// `call <base ctor>; mov [esi+0xd8],0; mov [esi],<vptr>; mov [esi+0x58],<vptr2>` -- the field store comes
// BEFORE both vptr stores. With the assignment in the body it was emitted AFTER them (20r's rule: an
// init-list member store precedes the vptr store, a body assignment follows it). The store was never
// missing, only on the wrong side.
cLegoBrickObject::cLegoBrickObject(sInitLegoBrickObject &init)
    : cGeneralStatic(9, (sInitGeneralStatic *)&init)
    , m_modelDup(0)
{
}

// cLegoBrickObject::~cLegoBrickObject()  (OG 0x004039a0, 0x12 bytes; PS2 0x002c1030) -- restore both
// vtables (primary 0x0052f368 @+0, secondary 0x0052f318 @+0x58) then tail-jmp the cGeneralStatic base dtor
// 0x004a3db0. The body is EMPTY on purpose: all 0x12 bytes are compiler-generated from the class shape, and
// MSVC derives ??_G (0x00403980) and the adjustor{88} thunk (0x00403fa0) from this one definition.
// VC6 keeps it out-of-line so ??_G emits a real masked-reloc CALL.
cLegoBrickObject::~cLegoBrickObject()
{
}


// ⭐ MOVED HERE FROM src/brick/BrickBuilder.cpp AT t1240: 0x00403d50 sits in the middle of this
// compiland's run (0x00403890..0x00403fa0) with a byte-DONE Lego Bricks.cpp row on either side
// (0x00403d10 Activate, 0x00403da0 SelectBrick), and LR2.MAP owns it to Lego Bricks.cpp.
// cLegoBrickObject::Deactivate()  (OG 0x00403d50, 0x43 bytes) — deactivate this placed brick: clear the "active"
// bit (bit4 @+0xb4), raise the two hide/sleep flags (bits 3 and 2 @+8) if not already set, then deselect it.
// SIZE 0x43 RE-DERIVED AND CONFIRMED: the tail `jmp` to DeselectBrick sits at 0x00403d8e (5 bytes), then
// thirteen `90` bytes, next function cLegoBrickObject::SelectBrick at the 16-byte-aligned 0x00403da0.
//
// *** THE "DEAD `or eax,0x2000000` BLOCK" FLOOR WAS NEVER A FLOOR. *** This function's own note used to say
// the OG's unreachable block came from a flag-set macro that "no source form reproduces". It reproduces
// exactly when the never-taken RE-TEST is written LITERALLY -- established at ticks 13l/13n/13t and proved
// on this precise construct at 13v (cCarDisplay::DestroyCar, byte-matched first try). The old body here
// stopped at `|= 8` and simply omitted the inner `if`, so VC6 had nothing to emit.
//
// NOTE THE ASYMMETRY, and it is in the OG, not an accident: the bit-3 block carries the re-test and the
// 0x2000000 follow-up, the bit-2 block does NOT. Write each exactly as the listing has it.
//
// The value is CACHED in a local across the first block (the OG loads `[ecx+8]` once into EAX and stores
// twice) and RE-LOADED for the second -- same shape cBrickManager::DeactivateCurrentBrick above already uses.
// The +0xb4 / +8 offsets stay FOLDED into the addressing mode (the base is `this`), so the inline-cast form
// is right here; a materialised pointer is only needed when the base is itself a load (13q, 13u, 13v).
void cLegoBrickObject::Deactivate()
{
    m_stateFlags &= ~0x10;

    m_State.SetSleepingRender(1);
    m_State.SetSleepingUpdate(1);
    DeselectBrick();
}

// How long the placement preview takes to fall into place, in seconds. Name [inferred].
static const float WireframeFallTime = 0.3f;   // 0x0052f314

// cLegoBrickObject::StartFadingWireframeEffect(const Vector &, const Vector &, int)  (OG 0x00403e00, 0x96 bytes;
// PS2 0x002c1820)
void cLegoBrickObject::StartFadingWireframeEffect(const Vector &from, const Vector &to, int snapped)
{
    m_stateFlags |= 0x100;
    m_wireframeStart = from;
    m_wireframeStart.y += m_wireframePos.y;
    m_wireframeY = m_wireframeStart.y;
    m_wireframeTargetY = to.y + m_wireframePos.y;
    m_wireframeFlag = snapped;
    m_wireframeCount = -1;
    m_wireframeTime = WireframeFallTime;
    m_wireframeRate = (m_wireframeTargetY - m_wireframeY) * (1.0f / WireframeFallTime);
}

// cLegoBrickObject::SetNewWireframeEffectPos(const Vector &, const Vector &, int)  (OG 0x00403ea0, 0xe8 bytes; PS2
// 0x002c18b0) -- retarget the running effect; near its end it starts over, the other way round.
void cLegoBrickObject::SetNewWireframeEffectPos(const Vector &from, const Vector &to, int snapped)
{
    float rate;

    m_wireframeStart = from;
    float startY = m_wireframeStart.y + m_wireframePos.y;
    m_wireframeStart.y = startY;
    m_wireframeTargetY = to.y + m_wireframePos.y;
    m_wireframeFlag = snapped;
    if (m_wireframeTime > WireframeFallTime * 0.1f) {
        rate = 1.0f / m_wireframeTime;
    } else {
        m_wireframeTime = WireframeFallTime;
        rate = 1.0f / WireframeFallTime;
        m_wireframeCount--;
        if (m_wireframeCount < -1)
            m_wireframeCount = 1;
    }
    if (m_wireframeCount == 1)
        m_wireframeRate = (startY - m_wireframeY) * rate;
    else
        m_wireframeRate = (m_wireframeTargetY - m_wireframeY) * rate;
}

#include <math.h>   // fabs

// cLegoBrickObject::UpdateObject(float)  (OG 0x00403a50, 0x19a bytes; PS2 0x002c1120) -- hide the brick while
// flag 0x80 is set, run the wireframe fall (bounce between the start and the target height, WireframeFallTime per
// leg, m_wireframeCount legs) and keep the render object on the brick's model.
int cLegoBrickObject::UpdateObject(float dt)
{
    if (m_stateFlags & 0x80)
        m_State.SetSleepingRender(1);
    else
        m_State.SetSleepingRender(0);

    if (m_stateFlags & 0x100) {
        int snapped = m_wireframeFlag;
        if (snapped && fabs(m_wireframeY - m_wireframeTargetY) < 0.01f) {
            m_wireframeCount = 1;
            m_wireframeTime = WireframeFallTime;
        } else {
            float step = dt;
            if (step > m_wireframeTime)
                step = m_wireframeTime;
            m_wireframeTime -= step;
            if (m_wireframeCount) {
                m_wireframeY += step * m_wireframeRate;
                float target = (m_wireframeCount == 1) ? m_wireframeStart.y : m_wireframeTargetY;
                if ((target - m_wireframeY) * m_wireframeRate < 0.0f)
                    m_wireframeY = target;
            }
            if (m_wireframeTime < 0.01f) {
                m_wireframeCount--;
                if (m_wireframeCount < -1)
                    m_wireframeCount = 1;
                m_wireframeTime = WireframeFallTime;
                if (m_wireframeCount && !snapped) {
                    float target = (m_wireframeCount == 1) ? m_wireframeStart.y : m_wireframeTargetY;
                    m_wireframeRate = (target - m_wireframeY) * (1.0f / WireframeFallTime);
                }
            }
        }
    }

    if (m_renderObject->m_model != m_model)
        m_renderObject->m_model = (cModel *)m_model;
    return 1;
}
