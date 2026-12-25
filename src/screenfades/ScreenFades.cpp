// Screen Fades.cpp -- cEffectScreenFades (the full-screen fade effect). PS2 twin Screen Fades.cpp.
// Backend base. See include/ScreenFades.h, which records why this is its own TU rather than part of
// Foyer.cpp (status.json's previous `src`) or SecondaryEffectsManager.cpp (its PC-image neighbour).

#include "ScreenFades.h"
#include "Overlay.h"        // cOverlay::SetVisibility 0x004b2e20 / SetAlpha 0x004b3050 (both byte-DONE)
#include "MathsConstants.h"

// Named constants of this file: retail keeps each at an address of its own, plain numbers are shared. Names [inferred].
static const float g_pt75_533014 = 0.75f;   // 0x00533014

// The default fade duration used when the caller passes 0. Copied through a GP register by the OG
// (`mov eax,[0x00533014] / mov [esi+0xc],eax`), which is VC6's float-to-float copy idiom, not an int.

// PAL 0x00344a00. The PC shares this state reset at 0x0040b340.
void cEffectScreenFades::Initialise()
{
    m_state = 0;
}

// 0x00478be0, PAL 0x00344a10
void cEffectScreenFades::Shutdown()
{
    ReturnOverlay();
}

// cEffectScreenFades::ScreenFade(int, float)  (OG 0x00478dd0, 0x124 bytes; PS2 0x00344b80, 736B)
// -- drive the full-screen fade.
//
// A REAL JUMP-TABLE SWITCH, unlike the last one this loop met: the OG bounds-checks with `cmp eax,3 / ja`
// and dispatches through `jmp [eax*4 + 0x00478ef4]`, so cases 0..3 are dense and the table is genuine
// (contrast cLegoRacer2Application::WindowProcessor, where a surviving range test meant the source was NOT
// a switch). The table sits immediately after the body and is excluded from pc_size.
//
// Arms 2 and 3 are identical apart from the alpha (0xff vs 0) and the state (2 vs 3), and each ends with
// its own copy of the reciprocal computation plus its own epilogue -- MSVC duplicates both per arm rather
// than merging them.
//
// The overlay pointer is RE-READ for each call (`mov ecx,[esi+4]` twice per arm), so it is not cached.
void cEffectScreenFades::ScreenFade(int mode, float time)
{
    switch (mode) {
    case 0:
        ReturnOverlay();
        m_state = 0;
        break;

    case 1:
        GetOverlay();
        m_overlay->SetVisibility(1);
        m_overlay->SetAlpha(0xff);
        m_state = 0;
        break;

    case 2:
        GetOverlay();
        m_overlay->SetVisibility(1);
        m_overlay->SetAlpha(0xff);
        m_state = 2;
        m_elapsed = 0.0f;
        if (time == 0.0f)
            m_time = g_pt75_533014;
        else
            m_time = time;
        m_rate = 1.0f / m_time;
        break;

    case 3:
        GetOverlay();
        m_overlay->SetVisibility(1);
        m_overlay->SetAlpha(0);
        m_state = 3;
        m_elapsed = 0.0f;
        if (time == 0.0f)
            m_time = g_pt75_533014;
        else
            m_time = time;
        m_rate = 1.0f / m_time;
        break;
    }
}

#include "ArrayConstruct.h"   // ArrayConstruct 0x00401020 / TrivialElementCtor 0x00409190

// cEffectScreenFades::GetOverlay()  (OG 0x00478bf0, 0x10e bytes; PS2 GetOverlay__18cEffectScreenFadesFv,
// address-less in Screen Fades.cpp because the PS2 build inlined it) -- create the full-screen fade quad
// on first use: build a local sOverlayProps covering the whole screen in opaque black on layer 10, ask
// gOverlayManager for the overlay, and start it hidden.
//
// FRAME (settled from the bytes): `sub esp,0x5c; push ebx; push esi`, and the pointer handed to GetOverlay
// is `lea ecx,[esp+0x10]` -- so props sits at E-0x54 and spans exactly 0x54 bytes to E, which is what puts
// `mov [esp+0x64],0xa` (after the pending `push ecx`) on props+0x50, i.e. `layer = 10`.
//
// THE TEMPLATE IS cMenuManager::ModeInitialise (src/menu/Menu.cpp, OG 0x0041c500) -- the same
// build-props/GetOverlay/SetVisibility(0) shape with the same sPoint-temporary "dance". **NOTE: that
// function is REIMPLEMENTED, NOT byte-DONE, so this is a template, not a byte-matched idiom.**
//
// WHERE THIS ONE DIFFERS FROM ModeInitialise: the sub-object at props+0x28 is raised by the generic
// ARRAY-CTOR helper (`ArrayConstruct(&props.rest[4], 8, 2, TrivialElementCtor)` -- 2 elements of 8 bytes
// at props+0x30) rather than by the single ctor 0x0040b840, and props+0x28/+0x2c are pre-set to -1/0
// while the helper's arguments are still pending (scheduling, not source order).
//
// VALUES READ OFF THE STORES: p00 = (0,0), p08 = (1,1), p10 = (0,0), p18 = (1,1); the colour at props+0x28
// is a cBGRA temporary built BYTE-WISE as {0,0,0,0xff} and loaded back as one dword (the 28c/28e idiom);
// then props+0x2c = -1, +0x30 = 0, +0x34 = 1.0f, +0x38 = 1.0f, +0x3c = 0, +0x40 = 0, +0x44 = 7,
// +0x48 = 0, +0x4c = 0, layer = 10.
void cEffectScreenFades::GetOverlay()
{
    if (m_overlay == 0) {
        sOverlayProps props;
        props.colour = cBGRA(0, 0, 0, 0xff);
        props.corner[0] = sPoint(0.0f, 0.0f);
        props.corner[1] = sPoint(1.0f, 1.0f);
        props.texture.m_handle = -1;
        props.texture.m_uv[0].u = 0.0f;
        props.texture.m_uv[0].v = 1.0f;
        props.texture.m_uv[1].u = 1.0f;
        props.texture.m_uv[1].v = 0.0f;
        props.i44 = 7;
        props.layer = 10;

        m_overlay = gOverlayManager.GetOverlay(props);
        m_overlay->SetVisibility(0);
    }
}

// ---------------------------------------------------------------------------------------------------
// cEffectScreenFades::ReturnOverlay()  (OG 0x00478d00, 0x18 bytes; PS2
// ReturnOverlay__18cEffectScreenFadesFv 0x00344A20, 0x38) -- give the full-screen quad back: if
// m_overlay is set, cOverlay::Free it (0x004b2e00) and null the field.
//
// MOVED HERE FROM src/secondaryfx/SecondaryEffectsManager.cpp AT t1243, where it was defined as
// `sEffect::ShutDown()`. **`sEffect` IS NOT IN LR2.MAP**; this name is. And the two callers split
// exactly along the two names: ScreenFade(0) calls THIS body directly (0x00478dd0 -> 0x00478d00),
// while cSecondaryEffectsManager::ShutDownObject calls the 5-byte thunk 0x00478be0 that jmps here.
void cEffectScreenFades::ReturnOverlay()
{
    if (m_overlay != 0) {
        m_overlay->Free();
        m_overlay = 0;
    }
}

// 0x00478d20, PAL 0x00344a60
void cEffectScreenFades::Update(float dt)
{
    dt *= m_speed;
    switch (m_state) {
    case 2:
        m_elapsed += dt;
        if (m_elapsed > m_time) {
            m_state = 0;
            m_overlay->SetVisibility(0);
        } else {
            m_overlay->SetAlpha((unsigned char)(255 - (unsigned char)(m_elapsed * m_rate * 255.0f)));
        }
        break;

    case 3:
        m_elapsed += dt;
        if (m_elapsed > m_time) {
            m_state = 0;
            m_overlay->SetAlpha(255);
        } else {
            m_overlay->SetAlpha((unsigned char)(m_elapsed * m_rate * 255.0f));
        }
        break;
    }
}
