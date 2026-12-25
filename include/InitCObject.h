#ifndef LR2_INITCOBJECT_H
#define LR2_INITCOBJECT_H

// Split out of include/Object.h 27.11.2026 (cObject spine run) so the owner TU
// src/object/ObjectControl.cpp -- which keeps its own non-polymorphic cObject model and therefore cannot
// include Object.h -- can read the descriptor through real members instead of raw offsets.

#include "ObjectControlWord.h"   // cObjectControl
#include "String24.h"   // sInitCObject embeds two of them

// sInitCObject -- the object-spawn descriptor, **DEFINED 2026-08-13 (tick 13p)**. It had been
// forward-declared here as "opaque" since this header was written; the type NAME came from the PS2 twin of
// cCheckPointSupervisor::InitialiseObject, which calls
// __ct__16cLapTimerManagerFP12sInitCObject(mem, &desc). 0x34 bytes: an int head then two String24s, which
// is exactly the `sub esp,0x64` frame of that function (24 + 24 for the two String24 temporaries, 0x34 for
// the descriptor itself).
//
// THE HEAD IS A PACKED cObjectControl VALUE, and the PC never builds it at runtime. The twin calls a
// SEVEN-argument ctor -- __ct__14cObjectControlFiiiiUciUciii(&head, a,b,c,d,e,f,g) -- which VC6
// CONSTANT-FOLDS to a single immediate store: args (0,0,0,0,0,0,0) give 0 here, and (1,0,0,0,0,0,0) give 2
// in cRaceManager::InitialiseObject 0x0040ba40. It is therefore modelled as a plain int rather than
// inventing a cObjectControl class whose field split is not attested. TODO if that ctor is ever needed
// out-of-line.
//
// The 3-argument ctor is what reproduces the OG's construction order: MSVC evaluates arguments
// RIGHT-TO-LEFT, so `owner`'s String24 temporary is built first and `name`'s second, then the member
// initialisers run in DECLARATION order (head, name, owner) -- matching the OG's
// two ctor calls, then the head store, then the two `rep movsd` copies in that order.
// The head's FIELD view. The real type is cObjectControl (LR2.MAP, Object Control.cpp), but four TUs
// (ObjectControl.cpp, LegoCar.cpp, LegoBrickUtils.cpp, ScriptActor.cpp) still keep TU-local cObjectControl
// definitions, so the bitfields live here as an unnamed nested struct until those are unified (journal
// item cobjectcontrol-unify). Only the LAYER field is attested: PS2 cLegoWorld::LoadLayerMask 0x26a9f0 reads
// `(ushort & 0x1fff) >> 5`, and the PC twin 0x0049b190 reads it as an UNSIGNED bitfield (`shr ecx,5`, then
// the byte truncation through a stack slot that an 8-bit bitfield -> unsigned char conversion produces).
struct sInitCObject {
    union {
        int ctl;                          // +0x00  packed cObjectControl value (see above) -- as the ctor builds it
        struct {
            unsigned int m_bits0_1 : 2;   // bits 0..1  (bit 0 active; bit 1 unattested)
            unsigned int m_bit2    : 1;   // bit 2      cObjectControl ctor p3 (0x00404150); forced on by
                                          //            cRegisterReverbGateway::MakeGameObj (PC 0x0043cf4a,
                                          //            PS2 0x00357280 `(b&7)>>2 != 1`). Meaning [unknown].
            unsigned int m_bits3_4 : 2;   // bits 3..4  (unattested)
            unsigned int m_layer   : 8;   // bits 5..12 collision/visibility layer (cLayerMask index)
            unsigned int flags13_20 : 8;  // bits 13..20, as in cObjectControl: cHUD::InitialiseObject 0x0042e070
                                          //            stores 1 (PS2 mask 0xffe01fff)
            unsigned int m_bits21  : 11;  // bits 21..31 (unattested)
        } control;                        // +0x00  the same word, field view
    };
    String24 name;   // +0x04  the spawned object's name
    String24 owner;  // +0x1c  the owning/parent name
    // Default names [inferred]: every descriptor's start-up row that is given no name builds "NoName", then "",
    // in that order (0x00481050, 0x0048b540...). Written out as arguments they come right to left (0x0047e290).
    sInitCObject(int c, const String24 &n = String24("NoName"), const String24 &o = String24("")) : ctl(c), name(n), owner(o) {}
    sInitCObject(const cObjectControl &c, const String24 &n = String24("NoName"), const String24 &o = String24("")) : ctl(c.m_flags), name(n), owner(o) {}
};

#endif // LR2_INITCOBJECT_H
