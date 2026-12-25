// LegoBrick Utils.cpp - the brick create/destroy free functions. PS2 twin LegoBrick Utils.cpp.
// Backend base.
//
// OPENED AT t1240. The compiland's PC TU starts at the shared-header 2*PI constant 0x00403fc0 and
// runs 0x00403fd0..0x004042a0 -- cLegoBrickUtils::CreateALegoBrick and DestroyALegoBrick --
// ending where Unique Blocks.cpp's marker opens at 0x004042d0.
//
// DestroyALegoBrick moved here from src/brick/BrickBuilder.cpp at t1240; its sole in-tree caller
// (cBrickManager's brick-list teardown) stays there and reaches it across the TU boundary, which
// is what the OG does too -- it is a __cdecl free function, not a member.
// Found by tools/audit_obj_split.py --by-owner.

#include "BrickBuilder.h"
#include "LegoBrickUtils.h"   // cLegoBrickUtils::DestroyALegoBrick
#include "LegoBricks.h"       // cLegoBrickObject (virtual ShutDownObject slot 7, virtual dtor slot 0)
#include "MathsConstants.h"

// cLegoBrickUtils::CreateALegoBrick()  (OG 0x00403fd0, 0x121 bytes; PS2 0x002c19e0) -- make one brick object at the
// origin. The model file is only a stand-in: the brick gets its real model from ChangeBrickModel.
cLegoBrickObject *cLegoBrickUtils::CreateALegoBrick()
{
    sInitLegoBrickObject init = sInitGeneralStatic(
        sInitCObject(cObjectControl(1, 0, 0, 0, 0, 0, 0, 0, 0, 0), String24("NoName"), String24("")),
        sInitAtomPhysics(Vector(0.0f, 0.0f, 0.0f), Quaternion(Vector(0.0f, 0.0f, 0.0f), 1.0f), 0.5f, 0.5f, 0),
        "game data\\Arctic\\Objects\\Models\\cwheel.md2");
    cLegoBrickObject *brick = new cLegoBrickObject(init);
    brick->InitialiseObject();
    return brick;
}

// cLegoBrickUtils::DestroyALegoBrick(cLegoBrickObject*)  (OG 0x004042a0, 0x1a bytes; __cdecl) — shut the brick
// down (vtable slot 7) then delete it (virtual dtor via `delete`, i.e. ??_G with 1). The unconditional ShutDownObject
// call precedes the null-check, matching the OG (which derefs the brick before testing it).
void cLegoBrickUtils::DestroyALegoBrick(cLegoBrickObject *brick)
{
    brick->ShutDownObject();
    delete brick;
}

// ---------------------------------------------------------------------------------------------
// cObjectControl::cObjectControl(...) MOVED HERE FROM src/car/LegoWheel.cpp AT t1298.
//
// WHY THIS TU: the marker wall places it. The 2*PI marker at 0x00403fc0 opens this compiland and
// the next opens Unique Blocks.cpp at 0x004042d0; inside that wall this body is BRACKETED by
// cLegoBrickUtils::CreateALegoBrick (0x00403fd0) below and DestroyALegoBrick (0x004042a0) above,
// both (func,global) -- out-of-line, one compiland each -- and both attesting LegoBrick Utils.cpp.
// This file's own header comment has recorded the extent 0x00403fd0..0x004042a0 since t1240, and
// 0x00404150 lies inside it; nothing joined on that sentence until now.
//
// WHY ITS OWN ATTESTATION DOES NOT OVERRIDE THAT: `__ct__14cObjectControlFiiiiUciUciii` is
// **(func,multidef)** -- a COMDAT. `found in Object Control.cpp` names the .obj the linker took
// one copy from; it is the thing being PLACED, not evidence of where this wall's TU is. Letting
// it vote is what made --wall return SPLIT until t1298 taught the sweep to silence COMDATs.
//
// NOT CLAIMED: this places the BODY, it does not say cObjectControl is this file's class. The
// class is header-defined (that is what multidef means) and every TU using it emits a copy;
// this is the copy the OG linker kept. The TU-local view below is unchanged from LegoWheel.cpp.
// ---------------------------------------------------------------------------------------------
// TU-local model of the object whose single packed state dword lives at +0x00.
//
// 2026-09-03: this carried `struct cWheelStateWord { void Fn404150(...); }` under the note "**the class
// and the method name are NOT recovered and are deliberately not guessed** ... nothing attests a real
// name". **THAT CLAIM HAD EXPIRED, AND THE FUNCTION IS A CONSTRUCTOR.** The row already carried
// `cObjectControl::cObjectControl(int,int,int,int,unsigned char,int,unsigned char,int,int,int)`, and the
// oracle mangling `__ct__14cObjectControlFiiiiUciUciii` (Object Control.cpp, multidef) decodes to exactly
// those TEN parameters -- `iiii` `Uc` `i` `Uc` `iii` -- which matches `ret 0x28` (40 bytes = ten dwords).
// **THE TWO `Uc` PARAMETERS LAND EXACTLY ON THE TWO 8-BIT FIELDS** the body masks with 0xff (p5 and p7),
// the other eight being the 1-bit flags: an independent corroboration the address alone could not give.
// The earlier disproof of `cLegoTyreMarks::AddSkidding` stands and is unrelated.
//
// ⚠ include/Object.h:56 describes this same ctor as a "SEVEN-argument ctor" and says "the PC never builds
// it at runtime ... TODO if that ctor is ever needed out-of-line". **BOTH ARE WRONG**: the mangling gives
// TEN arguments, and 0x00404150 IS that out-of-line body. Not corrected there in this tick -- Object.h is
// a very wide header and the fix belongs with the next edit that already pays its gate.
#include "ObjectControlWord.h"   // cObjectControl

// cObjectControl::cObjectControl(...)  (OG 0x00404150, 0x82; PS2 __ct__14cObjectControlFiiiiUciUciii) --
// store ten arguments into the control bitfields: eight 1-bit flags and two 8-bit fields.
//
// SIZE 0x82 CONFIRMED: `ret 0x28` at 0x004041cf, fourteen `90` bytes, next function at 0x004041e0.
// **`ret 0x28` is itself the parameter count** -- 40 bytes of stack args = TEN dwords, with `this` in ECX.
//
// THE BIT LAYOUT: bit 0 = p4, 1 = p1, 2 = p3, 3 = p2, 4 = p6, 5..12 = p5, 13..20 = p7, 22 = p8, 23 = p9, 25 = p10;
// 21, 24, 26..27 and 28..31 are set to 0. Plain bitfield stores in declaration order (PS2): VC6 merges them into the
// MSB-first shift chain and leaves the dead read of the old word in the prologue.
#include "ObjectControlInline.h"
