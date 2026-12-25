// MagnaTrack.cpp — cMagnaTrack (the magnet/tractor "magna track" pull effect attached to a game object).
// PS2 oracle: MagnaTrack.cpp / cMagnaTrack (LR2.MAP). PC cluster ~0x0044cbxx. Not cObject-derived: a small
// value object holding a decay timer, a derived strength and the object it acts on.

#ifndef LR2_MAGNATRACK_H
#define LR2_MAGNATRACK_H

#include "Maths.h"   // Vector -- Reset() seeds a member with Vector(0,1,0)

// The tracked object is the owning cLegoRacer (which embeds this at +0xf8): Update reads its m_flags (+0xd8,
// bit 2 = magna track active) and m_surfaceFX.m_surfaceId (+0xf4; surface 100 re-arms the effect).
struct cLegoRacer;

struct cMagnaTrack {
    float         m_timer;     // +0x00  decays to 0; non-zero means the effect is running
    float         m_strength;  // +0x04  derived from the timer, clamped to 1.0
    cLegoRacer   *m_target;    // +0x08
    // +0x0c  A direction, seeded to (0,1,0) by Reset(). EVIDENCE: Reset builds a temporary Vector on the
    // stack from the immediates 0 / 0x3f800000 / 0 and memberwise-copies it to this+0xc. The ctor does NOT
    // touch it -- it zeroes only 0x00/0x04/0x08 -- so the member exists but is uninitialised at construction.
    // Named m_up from the (0,1,0) seed; the oracle does not attest field names.  [name inferred]
    Vector        m_up;

    static const float m_MaxTimer;      // LR2.MAP (MagnaTrack.cpp), types [inferred]
    static const float m_MaxTimerInv;

    cMagnaTrack();   // 0x0044cb80 (PS2 __11cMagnaTrackFv       @0x352770)
    void Reset();    // 0x0044cb90 (PS2 Reset__11cMagnaTrackFv  @0x352790)
    void Update();   // 0x0044cbe0 (PS2 Update__11cMagnaTrackFv @0x3527b0)
};

#endif // LR2_MAGNATRACK_H
