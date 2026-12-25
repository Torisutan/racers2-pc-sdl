// Unimplemented.cpp — trap stubs for the partitioner's not-yet-reconstructed OG functions.
//
// This file exists so the partitioner TU can LINK. Every definition here corresponds to a real OG
// function that has been identified (address + signature) but whose body has not been reconstructed;
// each traps if called. It is a work-list, not engine code: as a body lands in its real TU, delete
// the stub here. When this file is empty, the partitioner is closed.
//
// Nothing in here is byte-matchable and none of it should ever be blessed as a golden.

#include "Partitioner.h"
#include "PartitionerInfo.h"
#include "PartitionerMobile.h"
#include "PartitionerStatic.h"
#include "CollisionSystem.h"
#include "Maths.h"

// Reaching any stub means a not-yet-reconstructed OG function was called. int 3 keeps this
// dependency-free (no CRT, no Win32) so the file links in any configuration.
static void Unimplemented()
{
    __asm { int 3 }
}

// --- the pi pool slot ---------------------------------------------------------------------------
//
// 0x0053708c (dword 0x40490fdb = 3.14159274f). This is DATA, not one of the trap stubs this file
// otherwise holds, and it is the only definition of the symbol tree-wide.
//
// NOT a global and NOT owned by maths.cpp -- the "maths.cpp" attribution that used to sit here had no
// evidentiary support. pi1 measured the OG: 277 anonymous per-compiland .const pool pi slots (max 13
// referrers each, every referrer set confined to one compiland), LR2.MAP names no engine pi object, and
// this slot's SOLE referrer is scPartitioner.cpp's file-scope $E1 at 0x004f5490. One shared
// `extern const float PI` is OUR reconstruction shape for what the OG expressed as private pool
// constants; it stays here because the gTwoPi (scPartitioner.cpp:18) / gWheelTwoPi (src/car/Wheel.cpp:22)
// dynamic initializers and every 0x0053708c pool read link against it.
// Source: docs/evidence/_audit/pi-symbol-provenance-pi1-2026-10-17.md
// 2026-11-30: REMOVED. PI is now defined per-TU in include/Maths.h (`const float PI`, internal linkage),
// which reproduces the per-compiland slots above; this file no longer owns a shared copy.

// --- definitions that moved home (2026-10-17, dupdef1 adjudication) -----------------------------
//
// Eight definitions here were `int 3` traps that collided with a REAL definition elsewhere. On a
// whole-image link the trap can win, which would have made four byte-DONE goldens resolve to `int 3`.
// `build_link.py --dir src --recursive` measured 8 LNK2005 duplicate-definition errors before this trim;
// all 8 are gone after it (measured, not inferred). Canonical homes:
//
//   operator new(unsigned)                        0x004a4190 -> src/memory/Memory.cpp:135 (byte-DONE)
//   scPartitionerInfo(Vector const&,float)        0x004fb610 -> src/partitioner/scPartitionerInfo.cpp:85
//   scPartitionerInfo(Vector const&,Vector const&) 0x004fb550 -> src/partitioner/scPartitionerInfo.cpp:71
//   ~scPartitionerInfo()                          0x004fb680 -> src/partitioner/scPartitionerInfo.cpp:97 (byte-DONE)
//   scPartitionerInfo::CalculateBoundingSquare()  0x004fb6e0 -> src/partitioner/scPartitionerInfo.cpp:107
//   scPartitionerStatic::Intersect(scPartitionerMobile*) 0x005088b0 -> src/partitioner/scPartitionerStatic.cpp:145 (byte-DONE)
//   g_pCollisionInfo                              0x00679e30 -> src/collision/ScInterface.cpp  [home INFERRED, not attested]
//   g_pPartitioner                                0x00679e38 -> src/collision/ScInterface.cpp  (MAP-attested)
//
// Do not re-add any of them here. If a link error names one, the fix belongs in the owning TU, not here.

// --- scPartitionerStatic.cpp ------------------------------------------------------------------

// scPartitionerStatic::Add 0x00508740 is IMPLEMENTED in scPartitionerStatic.cpp (tick 223).
// It was stubbed here under the invented name `Insert`; the oracle name is Add.

// scPartitionerStatic::Update 0x00508890 is IMPLEMENTED in scPartitionerStatic.cpp (tick 224).

// --- scPartitionerMobile.cpp ------------------------------------------------------------------

// scTestList::scTestList(int, scInfoList*)  0x005078c0 -- DELETED 2026-10-17 (impl7): the real body
// is in src/partitioner/scPartitionerMobile.cpp (byte-DONE, golden scTestList.ctor.match). Keeping a
// stub here was a DUPLICATE DEFINITION of a byte-DONE OG address, invisible to check_dup_addr.py
// because both sides are def-marked; it would collide on a whole-image link.

// scXSpanList::scXSpanList(scInfoList*, scNodeBuffer*)  0x00507be0 -- DELETED 2026-10-17 (impl7):
// real body in src/partitioner/scPartitionerMobile.cpp (byte-DONE, golden scXSpanList.ctor.match).

// scZSpanList::scZSpanList(scInfoList*, scNodeBuffer*)  0x00507cb0 -- DELETED 2026-10-17 (impl7):
// real body in src/partitioner/scPartitionerMobile.cpp (byte-DONE, golden scZSpanList.ctor.match).

// scPartitionerMobile::scPartitionerMobile(int, scNodeBuffer*, scInfoList*)  0x00507d10 -- DELETED
// 2026-10-17 (impl7): real body in src/partitioner/scPartitionerMobile.cpp (byte-DONE, golden
// scPartitionerMobile.ctor.match). Same duplicate-definition class as the three ctors above; found by
// the address-keyed scan, NOT by check_dup_addr.py and NOT in leafscout1's finding 2 (it listed 3).

// scPartitionerMobile::Intersect()  0x00507d60 -- DELETED 2026-10-17 (impl7): real body in
// src/partitioner/scPartitionerMobile.cpp (byte-DONE, golden _Intersect_scPartitionerMobile__QAEXXZ.match).
