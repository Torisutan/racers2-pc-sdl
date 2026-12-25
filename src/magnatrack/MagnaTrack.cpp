// MagnaTrack.cpp — cMagnaTrack. PS2 twin MagnaTrack.cpp / cMagnaTrack. Backend base.

#include "MagnaTrack.h"
#include "LegoRacer.h"   // cLegoRacer -- m_flags (+0xd8) / m_surfaceFX.m_surfaceId (+0xf4)
#include "MathsConstants.h"
#include "MiniFigConstants.h"
#include "RaceStartConstants.h"

#include "MobilePhysics.h"   // cMobilePhysics::DeltaTime
// How long the effect runs once armed, and its inverse, the strength scale (worked out at load time;
// PS2 folds it away).  [inferred] names
static const float MagnaTrackTime = 1.0f;                     // 0x00531b04
static const float MagnaTrackScale = 1.0f / MagnaTrackTime;   // 0x0056ecc8

// cMagnaTrack::cMagnaTrack()  (OG 0x0044cb80, 0xd; PS2 __11cMagnaTrackFv @0x352770) -- zero the state.
//
// Zeroes m_timer/m_strength/m_target and NOTHING else -- m_up at +0xc is left uninitialised, which is why
// Reset() has to seed it. The OG zeroes via a shared register (`xor ecx,ecx` then three register stores),
// not three 6-byte immediate stores, so the three assignments must be written together as plain zeros.
cMagnaTrack::cMagnaTrack()
{
    m_timer = 0.0f;
    m_strength = 0.0f;
    m_target = 0;
}

// cMagnaTrack::Reset()  (OG 0x0044cb90, 0x43; PS2 Reset__11cMagnaTrackFv @0x352790) -- disarm and re-seed.
//
// Clears the timer and strength, then points m_up back at (0,1,0). The OG builds that Vector as a
// TEMPORARY on the stack (three immediates written to [esp],[esp+4],[esp+8], then read back through
// registers into the member) rather than storing the three constants straight to this+0xc -- that stack
// round-trip is the signature of assigning a constructed temporary, so it must be spelled as one.
void cMagnaTrack::Reset()
{
    m_timer = 0.0f;
    m_strength = 0.0f;
    m_up = Vector(0.0f, 1.0f, 0.0f);
}

// cMagnaTrack::Update()  (OG 0x0044cbe0, 0x7f; PS2 Update__11cMagnaTrackFv @0x3527b0) -- tick the effect.
//
// Whenever the tracked object reports state 100 the effect is (re-)armed: the object's 0x4 flag goes on and
// the timer is reset to a full 1.0. While the timer is running it bleeds down by the frame delta; on
// reaching zero it is clamped to zero and the object's 0x4 flag is cleared. The exposed strength is twice
// the remaining timer (scaled), clamped to 1.0 -- so it holds at full for the first half of the decay and
// then falls off linearly.
void cMagnaTrack::Update()
{
    cLegoRacer *t = m_target;
    if (t->m_surfaceFX.m_surfaceId == 100) {
        t->m_flags = t->m_flags | 4;
        m_timer = MagnaTrackTime;
    }
    if (m_timer != 0.0f) {
        m_timer = m_timer - cMobilePhysics::DeltaTime;
        if (m_timer < 0.0f) {
            m_timer = 0.0f;
            if (m_target != 0)
                m_target->m_flags = m_target->m_flags & ~4u;
        }
        // `t + t`, not `t * 2.0f`: the OG loads the timer FIRST (`fld [ecx]`) and doubles it on the
        // x87 stack. Writing the multiply makes MSVC load the constant 2.0f first instead.
        m_strength = (m_timer + m_timer) * MagnaTrackScale;
        if (m_strength > 1.0f)
            m_strength = 1.0f;
    }
}
