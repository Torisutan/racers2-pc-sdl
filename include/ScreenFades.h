#ifndef LR2_SCREENFADES_H
#define LR2_SCREENFADES_H

// Screen Fades.cpp -- cEffectScreenFades, the full-screen fade effect.
//
// OWNER ATTESTED BY LR2.MAP, and it CORRECTS status.json: every method of this class is listed in
// "Screen Fades.cpp" -- Initialise 0x00344a00 (8B), Shutdown 0x00344a10 (8B), ReturnOverlay 0x00344a20
// (0x38), Update(float) 0x00344a60 (0x11c), ScreenFade(int,float) 0x00344b80 (0x2e0), plus GetOverlay
// (address-less on PS2, i.e. inlined there). It is NOT Foyer.cpp, which is what status.json recorded as
// `src` for 0x00478dd0 and 0x00478bf0 -- that attribution came from cFoyerManager::DoScreenFade being the
// caller. Nor is it SecondaryEffectsManager.cpp, whose functions merely NEIGHBOUR this class in the PC
// image (0x00478d00, 0x00478f60+). Address neighbourhood is not ownership; the oracle is.
//
// PC cluster: GetOverlay 0x00478bf0 (0x10e), ShutDown-side helper 0x00478d00, ScreenFade 0x00478dd0 (0x124,
// the jump table that follows at 0x00478ef4 is NOT part of the recorded size -- 0x478dd0+0x124 lands exactly
// on it).

// ⚠ OPEN NAMING CONFLICT -- READ BEFORE ADDING A SECOND CALLER.
// 0x00478dd0 is ALSO declared (declared-only, no implementation, no golden) as `cFader::DoFade(int,float)`
// in include/Foyer.h, and src/events/ScriptedEventList.cpp records that a 2026-07-30 "alias collapse"
// deliberately unified cEffectScreenFades::ScreenFade and cFader::DoFade into ONE symbol -- choosing
// cFader::DoFade -- precisely to stop one function carrying two mangled names.
// That collapse picked the REPO-LOCAL name over the ORACLE one: LR2.MAP attests
// ScreenFade__18cEffectScreenFadesFif in Screen Fades.cpp, while cFader/DoFade appear nowhere in the map.
// By the project's own priority (oracle beats invention) the survivor should be THIS name, and cFader
// should become an alias -- but that is a cross-TU rename touching include/Foyer.h and its consumers, so
// it is deliberately NOT done here. `check_dup_addr.py` reports it as an advisory DUP/MISATTRIB pair
// (baseline 10 -> 12 advisories, still 0 hard errors). Resolve the rename explicitly, do not let a third
// name appear.
struct cOverlay;

// Field layout read off ScreenFade's own stores; roles beyond the first two are [inferred].
struct cEffectScreenFades {
    int       m_state;    // +0x00  0 = parked, 2 = fading FROM black, 3 = fading TO black
    cOverlay *m_overlay;  // +0x04  the full-screen quad; SetVisibility/SetAlpha are driven through it
    float     m_elapsed;  // +0x08  scaled time elapsed since the fade started [inferred]
    float     m_time;     // +0x0c  fade duration in seconds
    float     m_rate;     // +0x10  1.0f / m_time, precomputed at fade start
    float     m_speed;    // +0x14  replay-speed scale (cEventList::SetSpeed 0x0047ff90 stores it) [inferred]

    // Inlined by cSecondaryEffectsManager::InitialiseObject on both platforms.
    cEffectScreenFades() : m_state(0), m_overlay(0), m_speed(1.0f) {}
    void Initialise();          // PAL 0x00344a00, PC reset shared at 0x0040b340
    void Update(float dt);      // PC 0x00478d20, PAL 0x00344a60

    // 0x00478bf0 -- ensure m_overlay exists (create on first use). NAME IS ORACLE-BACKED:
    // GetOverlay__18cEffectScreenFadesFv is listed in Screen Fades.cpp; it is address-less there because
    // the PS2 build inlined it, while the PC build kept it out of line. Declared-only, reloc-masked.
    void GetOverlay();
    // 0x00478d00 -- ORACLE-ATTESTED as ReturnOverlay__18cEffectScreenFadesFv (PS2 0x00344A20,
    // 0x38, Screen Fades.cpp). RENAMED AT t1243: status.json had rowed it correctly all along
    // while the source called it `sEffect::ShutDown` -- and `sEffect` appears nowhere in LR2.MAP.
    // The body calls cOverlay::Free (0x004b2e00) and nulls m_overlay: it RETURNS the overlay.
    // ScreenFade(0) calls THIS directly (0x00478dd0 -> 0x00478d00 in the bytes).
    void ReturnOverlay();
    // 0x00478be0, PAL 0x00344a10. Both tail-call ReturnOverlay.
    void Shutdown();
    // 0x00478dd0 (PS2 0x00344b80) -- drive the fade. mode 0 tears down; 1 = instant opaque blackout;
    // 2 = opaque then fade FROM black; 3 = transparent then fade TO black. A zero `time` selects the
    // default duration held at 0x00533014.
    void ScreenFade(int mode, float time);
};

#endif // LR2_SCREENFADES_H
