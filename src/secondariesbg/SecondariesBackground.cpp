// Secondaries Background.cpp — cSecondaryBackGroundManager. PS2 twin Secondaries Background.cpp. Backend base.
// Found via tools/worklist.py; body-confirmed vs PS2 0x3114e0.

#include "SecondariesBackground.h"
#include "BackgroundSides.h"
#include "GameControl.h"   // gTheGameManager -- owns the sub-manager pointers (split-variable fix)
#include "MathsConstants.h"
#include "RaceData.h"   // gpRaceData (GetNextMenuBackGround)
#include "MenuCtor.h"   // cMenuManager::m_nextMenu (GetNextMenuBackGround)

// cSecondaryBackGroundManager::Initialise()  (OG 0x004267e0, 0x18 bytes; PS2 0x003114e0) — reset the
// manager's fields: @+0x2c/+0x30/+0x38 = 0, @+0x20/+0x24/+0x28 = -1 (three free handle slots). Body-confirmed.
void cSecondaryBackGroundManager::Initialise()
{
    m_mode = 0;
    m_state30 = 0;
    m_current = -1;
    m_handle24 = -1;
    m_handle28 = -1;
    m_texturesLoaded = 0;
}

// cSecondaryBackGroundManager::SetMode(int mode)  (OG 0x00426bb0, 0x1e bytes; PS2 0x00311b10) — record the
// requested background mode @+0x2c; selecting mode 0 (off) also tears down the current background and clears +0x30.
void cSecondaryBackGroundManager::SetMode(int mode)
{
    m_mode = mode;
    if (mode == 0) {
        ClearBackGround();
        m_state30 = 0;
    }
}

// cSecondaryBackGroundManager::ClearBackGround()  (OG 0x00426bd0, 0x2a bytes; PS2 0x00311b50) — free the 8 owned
// background overlay slots (@+0x00..+0x1c, each HIDDEN via cOverlay::SetVisibility(0) -- 0x004b2e20 is
// SetVisibility(int), not a Free overload; corrected 2026-07-30) then reset the primary handle (+0x20) to -1.
void cSecondaryBackGroundManager::ClearBackGround()
{
    for (int i = 0; i < 8; i++)
        if (m_overlays[i])
            m_overlays[i]->SetVisibility(0);
    m_current = -1;
}

// cSecondaryBackGroundManager::ShutDown()  (OG 0x00426800, 0x1e bytes; PS2 0x00311500) — if background textures are
// currently loaded (flag @+0x38), release them through the overlay-texture manager and clear the loaded flag.
void cSecondaryBackGroundManager::ShutDown()
{
    if (m_texturesLoaded != 0) {
        RemoveBackgroundSides();        // port
        gTheGameManager.m_overlayTextureMgr->RemoveSecondaryBackGroundTextures();
        m_texturesLoaded = 0;
    }
}

#include "FloatToInt.h"

const float BackGroundFadeTime = 0.5f;

// cSecondaryBackGroundManager::Update(float)  (OG 0x00426820, 0x206 bytes; PS2 0x00311540) -- when the wanted
// background changes, fade the new one in over the old one. Overlays 0-3 show the current background, 4-7 the old.
void cSecondaryBackGroundManager::Update(float dt)
{
    if (m_mode != 0 && m_texturesLoaded != 0) {
        if (m_mode == 2)
            m_handle24 = GetNextMenuBackGround();
        cOverlayTextureManager *textures = gTheGameManager.m_overlayTextureMgr;
        if (m_handle24 != m_current) {
            m_handle28 = m_current;
            m_current = m_handle24;
            m_state30 = 1;
            m_fadeTime = BackGroundFadeTime;
        }
        m_fadeTime -= dt;
        if (m_state30 == 1) {
            if (m_fadeTime <= 0.0f) {
                m_fadeTime = 0.0f;
                m_state30 = 0;
            }
            int i;
            if (m_handle28 != -1) {
                float alpha = BackGroundFadeTime;
                if (alpha < m_fadeTime)
                    alpha = 1.0f;
                else
                    alpha = 1.0f / alpha * m_fadeTime;
                int a = FloatToInt(alpha * 255.0f);
                int first = m_handle28 * 4 + 0xe9;
                for (i = 0; i < 4; i++) {
                    m_overlays[i + 4]->props.texture = textures->m_tex[first + i];
                    m_overlays[i + 4]->SetAlpha((unsigned char)a);
                    m_overlays[i + 4]->SetVisibility(1);
                }
            } else {
                for (i = 0; i < 4; i++)
                    m_overlays[i + 4]->SetVisibility(0);
            }
            if (m_current != -1) {
                float alpha;
                if (m_fadeTime < 0.0f) {
                    alpha = 1.0f;
                } else {
                    alpha = BackGroundFadeTime;
                    alpha = 1.0f / alpha * (BackGroundFadeTime - m_fadeTime);
                }
                int a = FloatToInt(alpha * 255.0f);
                int first = m_current * 4 + 0xe9;
                for (i = 0; i < 4; i++) {
                    m_overlays[i]->props.texture = textures->m_tex[first + i];
                    m_overlays[i]->SetAlpha((unsigned char)a);
                    m_overlays[i]->SetVisibility(1);
                }
            } else {
                for (i = 0; i < 4; i++)
                    m_overlays[i]->SetVisibility(0);
            }
        }
    }
}

// cSecondaryBackGroundManager::Begin()  (OG 0x00426a30, 0x123 bytes; PS2 0x003118e0) -- load the background textures
// and lay out the eight background overlays: two sets of four, each overlay a quarter of the screen, all hidden.
void cSecondaryBackGroundManager::Begin()
{
    if (m_texturesLoaded == 0) {
        m_texturesLoaded = 1;
        gTheGameManager.m_overlayTextureMgr->LoadSecondaryBackGroundTextures();

        sOverlayProps props;
        props.corner[0] = sPoint(0.0f, 0.0f);
        props.corner[1] = sPoint(0.5f, 0.5f);
        props.i44 = 7;
        props.layer = 0;

        for (int i = 0; i < 8; i++) {
            m_overlays[i] = gOverlayManager.GetOverlay(props);
            m_overlays[i]->SetVisibility(0);
            if (i & 1)      // port: the left half has the logo
                m_overlays[i]->SetScreenHold(SCREEN_HOLD_CONTINUED);

            sPoint pos;
            pos.x = (i & 1) ? 0.5f : 0.0f;
            pos.y = (i & 2) ? 0.5f : 0.0f;
            m_overlays[i]->SetPosition(pos);
        }
    }
}

// cSecondaryBackGroundManager::End()  (OG 0x00426b60, 0x41 bytes; PS2 0x00311a90) — if a background is active
// (flag @+0x38): free the 8 overlay slots (@+0x1c..+0x00, walked backward, via cOverlay::Free), clear the flag,
// then unload the background textures through the overlay-texture manager.
void cSecondaryBackGroundManager::End()
{
    if (m_texturesLoaded != 0) {
        for (int i = 7; i >= 0; i--)
            if (m_overlays[i]) {
                m_overlays[i]->Free();
                m_overlays[i] = 0;
            }
        m_texturesLoaded = 0;
        RemoveBackgroundSides();        // port
        gTheGameManager.m_overlayTextureMgr->RemoveSecondaryBackGroundTextures();
    }
}

// cSecondaryBackGroundManager::cSecondaryBackGroundManager()  (OG 0x004267c0, 0x12 bytes; PS2 0x003114b0) — zero
// the 8 overlay-slot pointers (@+0x00..+0x1c). MSVC lowers the 8-dword clear to a rep stosd.
cSecondaryBackGroundManager::cSecondaryBackGroundManager()
{
    for (int i = 0; i < 8; i++)
        m_overlays[i] = 0;
}

// cSecondaryBackGroundManager::GetNextMenuBackGround()  (OG 0x00426c00, 0x66 bytes; PS2 0x00311bc0) -- which
// background the next menu (cMenuManager::m_nextMenu) uses: 1 in split screen (unless the next menu is 1) and
// in story mode, else per menu type; the 0x1b..0x22 menus key off the race game mode. -1 = none.
int cSecondaryBackGroundManager::GetNextMenuBackGround()
{
    int nextMenu = gTheGameManager.m_menuMgr->m_nextMenu;
    int background;
    if (gpRaceData->m_mode == 1 && nextMenu != 1) {
        background = 1;
    } else if (gpRaceData->m_storyActive) {
        background = 1;
    } else {
        switch (nextMenu) {
        case 1: background = 0; break;
        case 2: background = 0; break;
        case 3: background = 1; break;
        case 4: background = 2; break;
        case 0x18: background = 2; break;
        case 5: background = 3; break;
        case 6: background = 3; break;
        case 0x2b: background = 3; break;
        case 0x2c: background = 3; break;
        case 0x2a: background = 3; break;
        case 7: background = 3; break;
        case 8: background = 3; break;
        case 0xd: background = 3; break;
        case 0xe: background = 3; break;
        case MENU_PORT:                 // port
        case MENU_PORT_PAGES + PORT_PAGE_PICTURE:
        case MENU_PORT_PAGES + PORT_PAGE_SCREEN:
        case MENU_PORT_PAGES + PORT_PAGE_GAME:
        case 0xf: background = 3; break;
        case 0xa: background = 3; break;
        case 0xb: background = 3; break;
        case 0xc: background = 3; break;
        case 9: background = 3; break;
        case 0x10: background = 3; break;
        case 0x11: background = 3; break;
        case 0x12: background = 3; break;
        case 0x13: background = 1; break;
        case 0x14: background = 1; break;
        case 0x15: background = 1; break;
        case 0x16: background = 1; break;
        case MENU_RACE_OPTIONS:         // port
        case MENU_GARAGE:
        case 0x17: background = 1; break;
        case 0x19: background = 0; break;
        case 0x1a: background = 0; break;
        case 0x1b:
        case 0x1c:
        case 0x1d:
        case 0x1e:
        case 0x1f:
        case 0x20:
        case 0x21:
        case 0x22:
            switch (gpRaceData->m_gameMode) {
            case 0:  background = 0; break;
            case 5:  background = 2; break;
            case 4:  background = 3; break;
            case 3:  background = 3; break;
            case 2:  background = 0; break;
            case -1: background = 2; break;
            default: background = -1; break;
            }
            break;
        default: background = -1; break;
        }
    }
    return background;
}
