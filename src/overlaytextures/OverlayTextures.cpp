// Overlay Textures.cpp — cOverlayTextureManager (PC reconstruction). PS2 oracle: Overlay Textures.cpp.
// See include/OverlayTextures.h for layout/anchors. Backend base.

#include "OverlayTextures.h"
#include "MathsConstants.h"
#include "MiniFigConstants.h"

#include "FileName.h"                    // sFileName (128-byte path buffer) — GetPlayerFaceFileName out-param
#include <string.h>                     // strcpy; strlen -- VC6 /Oi inlines it as the OG repne scasb (PS2 0x343e90 calls strlen)
#include "Bodyparts.h"      // cBodypartManager
#include "CharacterInfo.h"  // sCharacterInfo
#include "RaceData.h"   // sRaceData *gpRaceData @0x0053e3c0 (canonical, PS2-attested layout)
#include "GameControl.h"   // gTheGameManager -- owns the sub-manager pointers (split-variable fix)
#include "GameData.h"   // gpGameData->m_language
#include <stdio.h>
#include <iterator>      // std::size

// cOverlayTextureManager::cOverlayTextureManager()  (OG 0x00434240, 0x60 bytes; PS2 0x00340d10) — m_loaded is cleared
// before the compiler-generated construction of m_tex (cTextureRect's default ctor), so it is in the initialiser
// list; the body marks every record and both player faces empty.
cOverlayTextureManager::cOverlayTextureManager()
    : m_loaded(0)
{
    int i;
    for (i = 0; i < 0x118; i++)
        m_tex[i].m_handle = -1;
    for (i = 0; i < 2; i++)
        m_playerFace[i] = -1;
}

// cOverlayTextureManager::~cOverlayTextureManager()  (PS2 0x00340d90) -- empty; LR2.MAP lists it here, between the
// constructor and LoadHUDTextures. The PC linker folded it into the shared empty function.
cOverlayTextureManager::~cOverlayTextureManager()
{
}

// cOverlayTextureManager::LoadHUDTextures(int)  (0x004342a0, PS2 0x00340de0) -- once (flag 1): the HUD's own graphics (one
// picture, 14 parts), the digits, the gold brick, the weapon and timer icons, and the map of this track.
void cOverlayTextureManager::LoadHUDTextures(int mode)
{
    (void)mode;   // DEAD: pushed by the caller at 0x00432ee9, never read here; needed for `ret 4`

    // STATIC, not stack: the OG pushes their absolute addresses (push 0x56be90 @0x00434a99,
    // mov edi,0x56bfb0 @0x00434a7a). PS2 attests both as LOCAL .bss objects OF THIS FUNCTION:
    //   LR2.MAP:24117 `  0048B770 00000100 .bss    EntireName$1630	(Overlay Textures.cpp)`
    //   LR2.MAP:24118 `  0048B870 00000018 .bss    MapName$1631	(Overlay Textures.cpp)`
    // TODO: the PC sizes are UNATTESTED (both sit past the 0x00554000 file-backed limit -> read() is None).
    // On PC they are 0x120 apart (0x0056bfb0 - 0x0056be90), which matches neither 0x100 nor 0x18, so these are
    // the PS2 PER-SYMBOL sizes, NOT a PC-attested layout; they are not assumed to be adjacent.
    static char EntireName[0x100];   // TODO: PC size unattested
    static char MapName[0x18];       // TODO: PC size unattested
    int h;
    if ((m_loaded & 1) == 0) {
        m_loaded |= 1;
// ONE load; the returned handle is stored into all 14 records below (OG: a single call at
// 0x004342c8, then 14 stores of EAX). The .tga name appears once; the UVs differ per record.
        h = gpRenderer->LoadTexture("Game Data\\HUD\\HUD Graphics 1.tga", 0, -1, 1, 1);
        m_tex[0].m_handle = h;
        Fn434d90(0, 0, 70, 74, 0, 1.0f / 256.0f, 1.0f / 256.0f);
        m_tex[1].m_handle = h;
        Fn434d90(70, 0, 140, 74, 1, 1.0f / 256.0f, 1.0f / 256.0f);
        m_tex[2].m_handle = h;
        Fn434d90(0, 77, 72, 149, 2, 1.0f / 256.0f, 1.0f / 256.0f);
        m_tex[3].m_handle = h;
        Fn434d90(72, 76, 144, 148, 3, 1.0f / 256.0f, 1.0f / 256.0f);
        m_tex[4].m_handle = h;
        Fn434d90(0, 149, 75, 225, 4, 1.0f / 256.0f, 1.0f / 256.0f);
        m_tex[5].m_handle = h;
        Fn434d90(76, 149, 151, 224, 5, 1.0f / 256.0f, 1.0f / 256.0f);
        m_tex[29].m_handle = h;
        Fn434d90(27, 237, 38, 248, 29, 1.0f / 256.0f, 1.0f / 256.0f);
        m_tex[21].m_handle = h;
        Fn434d90(151, 0, 200, 52, 21, 1.0f / 256.0f, 1.0f / 256.0f);
        m_tex[22].m_handle = h;
        Fn434d90(204, 1, 253, 53, 22, 1.0f / 256.0f, 1.0f / 256.0f);
        m_tex[23].m_handle = h;
        Fn434d90(148, 53, 197, 105, 23, 1.0f / 256.0f, 1.0f / 256.0f);
        m_tex[24].m_handle = h;
        Fn434d90(202, 54, 251, 106, 24, 1.0f / 256.0f, 1.0f / 256.0f);
        m_tex[25].m_handle = h;
        Fn434d90(147, 108, 196, 160, 25, 1.0f / 256.0f, 1.0f / 256.0f);
        m_tex[26].m_handle = h;
        Fn434d90(205, 106, 254, 158, 26, 1.0f / 256.0f, 1.0f / 256.0f);
        m_tex[27].m_handle = h;
        Fn434d90(167, 172, 248, 246, 27, 1.0f / 256.0f, 1.0f / 256.0f);

        h = gpRenderer->LoadTexture("Game Data\\Fonts\\numbers1.tga", 0, -1, 1, 1);
        m_tex[31].m_handle = h;
        Fn434d90(4, 6, 60, 56, 31, 1.0f / 256.0f, 1.0f / 64.0f);
        h = gpRenderer->LoadTexture("Game Data\\Fonts\\numbers1.tga", 0, -1, 1, 1);
        m_tex[32].m_handle = h;
        Fn434d90(66, 6, 122, 56, 32, 1.0f / 256.0f, 1.0f / 64.0f);
        h = gpRenderer->LoadTexture("Game Data\\Fonts\\numbers1.tga", 0, -1, 1, 1);
        m_tex[33].m_handle = h;
        Fn434d90(124, 6, 180, 56, 33, 1.0f / 256.0f, 1.0f / 64.0f);
        h = gpRenderer->LoadTexture("Game Data\\Fonts\\numbers1.tga", 0, -1, 1, 1);
        m_tex[34].m_handle = h;
        Fn434d90(184, 6, 240, 56, 34, 1.0f / 256.0f, 1.0f / 64.0f);

        h = gpRenderer->LoadTexture("Game Data\\Fonts\\numbers2.tga", 0, -1, 1, 1);
        m_tex[35].m_handle = h;
        Fn434d90(8, 6, 66, 54, 35, 1.0f / 256.0f, 1.0f / 64.0f);
        h = gpRenderer->LoadTexture("Game Data\\Fonts\\numbers2.tga", 0, -1, 1, 1);
        m_tex[36].m_handle = h;
        Fn434d90(70, 6, 126, 56, 36, 1.0f / 256.0f, 1.0f / 64.0f);
        h = gpRenderer->LoadTexture("Game Data\\Fonts\\numbers2.tga", 0, -1, 1, 1);
        m_tex[37].m_handle = h;
        Fn434d90(129, 6, 185, 56, 37, 1.0f / 256.0f, 1.0f / 64.0f);
        h = gpRenderer->LoadTexture("Game Data\\Fonts\\numbers2.tga", 0, -1, 1, 1);
        m_tex[38].m_handle = h;
        Fn434d90(190, 6, 246, 56, 38, 1.0f / 256.0f, 1.0f / 64.0f);

        h = gpRenderer->LoadTexture("Game Data\\Fonts\\numbers3.tga", 0, -1, 1, 1);
        m_tex[39].m_handle = h;
        Fn434d90(5, 6, 61, 56, 39, 1.0f / 128.0f, 1.0f / 64.0f);
        h = gpRenderer->LoadTexture("Game Data\\Fonts\\numbers3.tga", 0, -1, 1, 1);
        m_tex[30].m_handle = h;
        Fn434d90(66, 6, 122, 56, 30, 1.0f / 128.0f, 1.0f / 64.0f);

        m_tex[6].m_handle = gpRenderer->LoadTexture("Game Data\\HUD\\Pause menu system\\pa gold brick icon.tga", 0, -1, 1, 1);
        m_tex[6].Fn434b00();

        m_tex[7].m_handle = gpRenderer->LoadTexture("Game Data\\HUD\\Weapon icon targas\\no weapon.tga", 0, -1, 1, 1);
        m_tex[7].Fn434b00();

        m_tex[8].m_handle = gpRenderer->LoadTexture("Game Data\\HUD\\Weapon icon targas\\nemesis.tga", 0, -1, 1, 1);
        m_tex[8].Fn434b00();

        m_tex[9].m_handle = gpRenderer->LoadTexture("Game Data\\HUD\\Weapon icon targas\\shockwave.tga", 0, -1, 1, 1);
        m_tex[9].Fn434b00();

        m_tex[10].m_handle = gpRenderer->LoadTexture("Game Data\\HUD\\Weapon icon targas\\bloodhound.tga", 0, -1, 1, 1);
        m_tex[10].Fn434b00();

        m_tex[11].m_handle = gpRenderer->LoadTexture("Game Data\\HUD\\Weapon icon targas\\corkscrew.tga", 0, -1, 1, 1);
        m_tex[11].Fn434b00();

        m_tex[12].m_handle = gpRenderer->LoadTexture("Game Data\\HUD\\Weapon icon targas\\slizer disc.tga", 0, -1, 1, 1);
        m_tex[12].Fn434b00();

        m_tex[13].m_handle = gpRenderer->LoadTexture("Game Data\\HUD\\Weapon icon targas\\thunderball.tga", 0, -1, 1, 1);
        m_tex[13].Fn434b00();

        m_tex[14].m_handle = gpRenderer->LoadTexture("Game Data\\HUD\\Weapon icon targas\\stealth.tga", 0, -1, 1, 1);
        m_tex[14].Fn434b00();

        m_tex[15].m_handle = gpRenderer->LoadTexture("Game Data\\HUD\\Weapon icon targas\\timer 01.tga", 0, -1, 1, 1);
        m_tex[15].Fn434b00();

        m_tex[16].m_handle = gpRenderer->LoadTexture("Game Data\\HUD\\Weapon icon targas\\timer 02.tga", 0, -1, 1, 1);
        m_tex[16].Fn434b00();

        m_tex[17].m_handle = gpRenderer->LoadTexture("Game Data\\HUD\\Weapon icon targas\\timer 03.tga", 0, -1, 1, 1);
        m_tex[17].Fn434b00();

        m_tex[18].m_handle = gpRenderer->LoadTexture("Game Data\\HUD\\Weapon icon targas\\timer 04.tga", 0, -1, 1, 1);
        m_tex[18].Fn434b00();

        m_tex[19].m_handle = gpRenderer->LoadTexture("Game Data\\HUD\\Weapon icon targas\\timer 05.tga", 0, -1, 1, 1);
        m_tex[19].Fn434b00();

        m_tex[20].m_handle = gpRenderer->LoadTexture("Game Data\\HUD\\Weapon icon targas\\timer 06.tga", 0, -1, 1, 1);
        m_tex[20].Fn434b00();

        // The map of the track. PS2 copies the name in every case and reads gpRaceData again for the track number.
        if (gpRaceData->m_gameMode != 3) {
            switch (gpRaceData->m_world) {
                case 1:  strcpy(MapName, "arctic");    break;   // 0x0053e784
                case 2:  strcpy(MapName, "adventure"); break;   // 0x0054014c
                case 3:  strcpy(MapName, "mars");      break;   // 0x0053e774
                case 4:  strcpy(MapName, "carcraze");  break;   // 0x0053e768
                default: strcpy(MapName, "sandy");     break;   // 0x0053e760
            }
            snprintf(EntireName, std::size(EntireName), "Game Data\\HUD\\Maps\\%s%d.tga", MapName, gpRaceData->m_track);
        } else {
            snprintf(EntireName, std::size(EntireName), "Game Data\\HUD\\Bonus Games\\Map.tga");   // 0x0054010c, 2 args
        }
        m_tex[28].m_handle = gpRenderer->LoadTexture(EntireName, 0, -1, 1, 1);
        m_tex[28].Fn434b00();
    }
}

// cOverlayTextureManager::RemoveHUDTextures(int)  (OG 0x00434b20, 0x91 bytes) — if loaded (flag 1), free the
// HUD texture set: single @+4, then 10 @+0x310 (last first), single @+0x7c, then 14 @+0x90 (forward), single
// @+0x234. All stride 0x14. The int arg is unused (RET 4).
void cOverlayTextureManager::RemoveHUDTextures(int mode)
{
    (void)mode;
    if (m_loaded & 1) {
        m_loaded &= ~1u;
        gpRenderer->UnloadTexture(m_tex[0].m_handle, 1);
        for (int i = 39; i >= 30; i--)
            gpRenderer->UnloadTexture(m_tex[i].m_handle, 1);
        gpRenderer->UnloadTexture(m_tex[6].m_handle, 1);
        for (int j = 7; j <= 20; j++)
            gpRenderer->UnloadTexture(m_tex[j].m_handle, 1);
        gpRenderer->UnloadTexture(m_tex[0x1c].m_handle, 1);
    }
}

// cOverlayTextureManager::LoadTextBoxTextures()  (0x00434bc0, PS2 0x00341960) -- once (flag 2): the nine parts of the text
// box and its arrow.
void cOverlayTextureManager::LoadTextBoxTextures()
{
    if ((m_loaded & 2) == 0) {
        m_loaded |= 2;
        int handle = gpRenderer->LoadTexture("Game Data\\HUD\\Text Box\\text box.tga", 0, -1, 1, 1);
        m_tex[40].m_handle = handle;
        Fn434d90(5, 5, 27, 27, 40, 1.0f / 64.0f, 1.0f / 64.0f);
        m_tex[41].m_handle = handle;
        Fn434d90(36, 5, 58, 27, 41, 1.0f / 64.0f, 1.0f / 64.0f);
        m_tex[42].m_handle = handle;
        Fn434d90(36, 36, 58, 58, 42, 1.0f / 64.0f, 1.0f / 64.0f);
        m_tex[43].m_handle = handle;
        Fn434d90(5, 36, 27, 58, 43, 1.0f / 64.0f, 1.0f / 64.0f);
        m_tex[44].m_handle = handle;
        Fn434d90(30, 5, 33, 27, 44, 1.0f / 64.0f, 1.0f / 64.0f);
        m_tex[45].m_handle = handle;
        Fn434d90(36, 30, 58, 33, 45, 1.0f / 64.0f, 1.0f / 64.0f);
        m_tex[46].m_handle = handle;
        Fn434d90(30, 36, 33, 58, 46, 1.0f / 64.0f, 1.0f / 64.0f);
        m_tex[47].m_handle = handle;
        Fn434d90(5, 30, 27, 33, 47, 1.0f / 64.0f, 1.0f / 64.0f);
        m_tex[48].m_handle = handle;
        Fn434d90(21, 21, 42, 42, 48, 1.0f / 64.0f, 1.0f / 64.0f);
        m_tex[49].m_handle = gpRenderer->LoadTexture("Game Data\\HUD\\Text Box\\text box arrow.tga", 0, -1, 1, 1);
        Fn434e00(49);
    }
}

// cOverlayTextureManager::RemoveTextBoxTextures()  (OG 0x00434e30, 0x37 bytes) — if loaded (flag 2), free the
// two text-box texture handles @+0x324 (index 0xc9) and @+0x3d8 (index 0xf6).
void cOverlayTextureManager::RemoveTextBoxTextures()
{
    if (m_loaded & 2) {
        m_loaded &= ~2u;
        gpRenderer->UnloadTexture(m_tex[0x28].m_handle, 1);
        gpRenderer->UnloadTexture(m_tex[0x31].m_handle, 1);
    }
}

// cOverlayTextureManager::GetWorldCharacterFaceMask(int)  (OG 0x00434e70, 0x40 bytes) — dense jump-table
// switch mapping a world id (0..4) to the bitmask of which character-face slots that world uses; default 0x90.
// Real oracle name (.mwcats_ merged; no PS2 body). __thiscall member, `this` UNUSED but RET 4 (callee cleans
// the one int arg), so it must be a member with a dead this. All cases have the identical `return const;`
// shape, so MSVC emits the uniform `cmp eax,4; ja default; jmp [table]` jump table with no case peeling.
// og-size = 0x40 (instructions end at 0x434eb0; the 20-byte jump table + 12 nop pad are data, reloc-masked).
int cOverlayTextureManager::GetWorldCharacterFaceMask(int world)
{
    switch (world) {
    case 0: return 0xfc;
    case 1: return 0x380;
    case 2: return 0x1083;
    case 3: return 0x1c00;
    case 4: return 0xa0a;
    default: return 0x90;
    }
}

// cOverlayTextureManager::LoadCharacterFaceTextures(int)  (OG 0x00434ed0, 0x994; PS2 0x00341b90) -- once (flag 4): the pictures
// with the faces of the characters of one world, four faces to a picture (three in the last), one record each from 50 on.
// The second face of picture 12 goes into record 81, a face of picture 8, instead of 95: both platforms do that. The two
// size locals are inferred from where VC6 stops expanding Fn434d90 (retail: after 38 of the 51 calls).
void cOverlayTextureManager::LoadCharacterFaceTextures(int world)
{
    if ((m_loaded & 4) == 0) {
        m_loaded |= 4;
        int mask = GetWorldCharacterFaceMask(world);
        int handle;
        float width = 256.0f, height = 256.0f;
        if (mask & 0x1) {
            handle = gpRenderer->LoadTexture("Game Data\\HUD\\Text box faces\\face frame 01.tga", 0, -1, 1, 1);
            m_tex[50].m_handle = handle;
            Fn434d90(0, 0, 127, 127, 50, 1.0f / width, 1.0f / height);
            m_tex[51].m_handle = handle;
            Fn434d90(128, 0, 255, 127, 51, 1.0f / width, 1.0f / height);
            m_tex[52].m_handle = handle;
            Fn434d90(0, 128, 127, 255, 52, 1.0f / width, 1.0f / height);
            m_tex[53].m_handle = handle;
            Fn434d90(128, 128, 255, 255, 53, 1.0f / width, 1.0f / height);
        }
        if (mask & 0x2) {
            handle = gpRenderer->LoadTexture("Game Data\\HUD\\Text box faces\\face frame 02.tga", 0, -1, 1, 1);
            m_tex[54].m_handle = handle;
            Fn434d90(0, 0, 127, 127, 54, 1.0f / width, 1.0f / height);
            m_tex[55].m_handle = handle;
            Fn434d90(128, 0, 255, 127, 55, 1.0f / width, 1.0f / height);
            m_tex[56].m_handle = handle;
            Fn434d90(0, 128, 127, 255, 56, 1.0f / width, 1.0f / height);
            m_tex[57].m_handle = handle;
            Fn434d90(128, 128, 255, 255, 57, 1.0f / width, 1.0f / height);
        }
        if (mask & 0x4) {
            handle = gpRenderer->LoadTexture("Game Data\\HUD\\Text box faces\\face frame 03.tga", 0, -1, 1, 1);
            m_tex[58].m_handle = handle;
            Fn434d90(0, 0, 127, 127, 58, 1.0f / width, 1.0f / height);
            m_tex[59].m_handle = handle;
            Fn434d90(128, 0, 255, 127, 59, 1.0f / width, 1.0f / height);
            m_tex[60].m_handle = handle;
            Fn434d90(0, 128, 127, 255, 60, 1.0f / width, 1.0f / height);
            m_tex[61].m_handle = handle;
            Fn434d90(128, 128, 255, 255, 61, 1.0f / width, 1.0f / height);
        }
        if (mask & 0x8) {
            handle = gpRenderer->LoadTexture("Game Data\\HUD\\Text box faces\\face frame 04.tga", 0, -1, 1, 1);
            m_tex[62].m_handle = handle;
            Fn434d90(0, 0, 127, 127, 62, 1.0f / width, 1.0f / height);
            m_tex[63].m_handle = handle;
            Fn434d90(128, 0, 255, 127, 63, 1.0f / width, 1.0f / height);
            m_tex[64].m_handle = handle;
            Fn434d90(0, 128, 127, 255, 64, 1.0f / width, 1.0f / height);
            m_tex[65].m_handle = handle;
            Fn434d90(128, 128, 255, 255, 65, 1.0f / width, 1.0f / height);
        }
        if (mask & 0x10) {
            handle = gpRenderer->LoadTexture("Game Data\\HUD\\Text box faces\\face frame 05.tga", 0, -1, 1, 1);
            m_tex[66].m_handle = handle;
            Fn434d90(0, 0, 127, 127, 66, 1.0f / width, 1.0f / height);
            m_tex[67].m_handle = handle;
            Fn434d90(128, 0, 255, 127, 67, 1.0f / width, 1.0f / height);
            m_tex[68].m_handle = handle;
            Fn434d90(0, 128, 127, 255, 68, 1.0f / width, 1.0f / height);
            m_tex[69].m_handle = handle;
            Fn434d90(128, 128, 255, 255, 69, 1.0f / width, 1.0f / height);
        }
        if (mask & 0x20) {
            handle = gpRenderer->LoadTexture("Game Data\\HUD\\Text box faces\\face frame 06.tga", 0, -1, 1, 1);
            m_tex[70].m_handle = handle;
            Fn434d90(0, 0, 127, 127, 70, 1.0f / width, 1.0f / height);
            m_tex[71].m_handle = handle;
            Fn434d90(128, 0, 255, 127, 71, 1.0f / width, 1.0f / height);
            m_tex[72].m_handle = handle;
            Fn434d90(0, 128, 127, 255, 72, 1.0f / width, 1.0f / height);
            m_tex[73].m_handle = handle;
            Fn434d90(128, 128, 255, 255, 73, 1.0f / width, 1.0f / height);
        }
        if (mask & 0x40) {
            handle = gpRenderer->LoadTexture("Game Data\\HUD\\Text box faces\\face frame 07.tga", 0, -1, 1, 1);
            m_tex[74].m_handle = handle;
            Fn434d90(0, 0, 127, 127, 74, 1.0f / width, 1.0f / height);
            m_tex[75].m_handle = handle;
            Fn434d90(128, 0, 255, 127, 75, 1.0f / width, 1.0f / height);
            m_tex[76].m_handle = handle;
            Fn434d90(0, 128, 127, 255, 76, 1.0f / width, 1.0f / height);
            m_tex[77].m_handle = handle;
            Fn434d90(128, 128, 255, 255, 77, 1.0f / width, 1.0f / height);
        }
        if (mask & 0x80) {
            handle = gpRenderer->LoadTexture("Game Data\\HUD\\Text box faces\\face frame 08.tga", 0, -1, 1, 1);
            m_tex[78].m_handle = handle;
            Fn434d90(0, 0, 127, 127, 78, 1.0f / width, 1.0f / height);
            m_tex[79].m_handle = handle;
            Fn434d90(128, 0, 255, 127, 79, 1.0f / width, 1.0f / height);
            m_tex[80].m_handle = handle;
            Fn434d90(0, 128, 127, 255, 80, 1.0f / width, 1.0f / height);
            m_tex[81].m_handle = handle;
            Fn434d90(128, 128, 255, 255, 81, 1.0f / width, 1.0f / height);
        }
        if (mask & 0x100) {
            handle = gpRenderer->LoadTexture("Game Data\\HUD\\Text box faces\\face frame 09.tga", 0, -1, 1, 1);
            m_tex[82].m_handle = handle;
            Fn434d90(0, 0, 127, 127, 82, 1.0f / width, 1.0f / height);
            m_tex[83].m_handle = handle;
            Fn434d90(128, 0, 255, 127, 83, 1.0f / width, 1.0f / height);
            m_tex[84].m_handle = handle;
            Fn434d90(0, 128, 127, 255, 84, 1.0f / width, 1.0f / height);
            m_tex[85].m_handle = handle;
            Fn434d90(128, 128, 255, 255, 85, 1.0f / width, 1.0f / height);
        }
        if (mask & 0x200) {
            handle = gpRenderer->LoadTexture("Game Data\\HUD\\Text box faces\\face frame 10.tga", 0, -1, 1, 1);
            m_tex[86].m_handle = handle;
            Fn434d90(0, 0, 127, 127, 86, 1.0f / width, 1.0f / height);
            m_tex[87].m_handle = handle;
            Fn434d90(128, 0, 255, 127, 87, 1.0f / width, 1.0f / height);
            m_tex[88].m_handle = handle;
            Fn434d90(0, 128, 127, 255, 88, 1.0f / width, 1.0f / height);
            m_tex[89].m_handle = handle;
            Fn434d90(128, 128, 255, 255, 89, 1.0f / width, 1.0f / height);
        }
        if (mask & 0x400) {
            handle = gpRenderer->LoadTexture("Game Data\\HUD\\Text box faces\\face frame 11.tga", 0, -1, 1, 1);
            m_tex[90].m_handle = handle;
            Fn434d90(0, 0, 127, 127, 90, 1.0f / width, 1.0f / height);
            m_tex[91].m_handle = handle;
            Fn434d90(128, 0, 255, 127, 91, 1.0f / width, 1.0f / height);
            m_tex[92].m_handle = handle;
            Fn434d90(0, 128, 127, 255, 92, 1.0f / width, 1.0f / height);
            m_tex[93].m_handle = handle;
            Fn434d90(128, 128, 255, 255, 93, 1.0f / width, 1.0f / height);
        }
        if (mask & 0x800) {
            handle = gpRenderer->LoadTexture("Game Data\\HUD\\Text box faces\\face frame 12.tga", 0, -1, 1, 1);
            m_tex[94].m_handle = handle;
            Fn434d90(0, 0, 127, 127, 94, 1.0f / width, 1.0f / height);
            m_tex[81].m_handle = handle;
            Fn434d90(128, 0, 255, 127, 81, 1.0f / width, 1.0f / height);
            m_tex[95].m_handle = handle;
            Fn434d90(0, 128, 127, 255, 95, 1.0f / width, 1.0f / height);
            m_tex[96].m_handle = handle;
            Fn434d90(128, 128, 255, 255, 96, 1.0f / width, 1.0f / height);
        }
        if (mask & 0x1000) {
            handle = gpRenderer->LoadTexture("Game Data\\HUD\\Text box faces\\face frame 13.tga", 0, -1, 1, 1);
            m_tex[97].m_handle = handle;
            Fn434d90(0, 0, 127, 127, 97, 1.0f / width, 1.0f / height);
            m_tex[98].m_handle = handle;
            Fn434d90(128, 0, 255, 127, 98, 1.0f / width, 1.0f / height);
            m_tex[99].m_handle = handle;
            Fn434d90(0, 128, 127, 255, 99, 1.0f / width, 1.0f / height);
        }
    }
}

// cOverlayTextureManager::RemoveCharacterFaceTextures(int world)  (OG 0x00435870, 196B; PS2 0x003425a0) —
// if the character-face group is loaded (flag bit 2 @+0), clear it and free each present face texture: the
// per-world face bitmask (GetWorldCharacterFaceMask) selects which of 13 face slots exist; for each set bit i
// (counted 13 down to 1, as on PS2) a switch maps it to the record index: 0x32 and up in steps of 4, the last one 0x61.
void cOverlayTextureManager::RemoveCharacterFaceTextures(int world)
{
    if (m_loaded & 4) {
        m_loaded &= ~4u;
        int mask = GetWorldCharacterFaceMask(world);
        for (int i = 13; i > 0; i--) {
            if (mask & (1 << (i - 1))) {
                int slot;
                switch (i) {
                case 13: slot = 0x61; break;
                case 12: slot = 0x5e; break;
                case 11: slot = 0x5a; break;
                case 10: slot = 0x56; break;
                case 9:  slot = 0x52; break;
                case 8:  slot = 0x4e; break;
                case 7:  slot = 0x4a; break;
                case 6:  slot = 0x46; break;
                case 5:  slot = 0x42; break;
                case 4:  slot = 0x3e; break;
                case 3:  slot = 0x3a; break;
                case 2:  slot = 0x36; break;
                case 1:  slot = 0x32; break;
                }
                gpRenderer->UnloadTexture(m_tex[slot].m_handle, 1);
            }
        }
    }
}

// cOverlayTextureManager::GetPlayerFaceFileName(sFileName&, int)  (OG 0x00435970, 0x27 bytes) — format the
// player-face texture path "...\Player faces %d.tga" into `out`, where the file number is (idx-100)/4 + 1
// (idx is a face index from GetPlayerFaceIndex, always >=100). Real oracle name; __thiscall member with a
// DEAD this (out=[esp+4], idx=[esp+8], RET 8). Called by LoadPlayerFace/LoadPlayerFaceTextures @0x435a54.
void cOverlayTextureManager::GetPlayerFaceFileName(sFileName &out, int idx)
{
    snprintf(out.name, std::size(out.name), "Game Data\\HUD\\Text box faces\\Player faces %d.tga", (idx - 100) / 4 + 1);
}

// cOverlayTextureManager::GetPlayerFaceIndex(const sCharacterInfo*)  (OG 0x004359a0, 0x8e bytes;
// PS2 0x00342720) — map a character's head/face selection to the slot index of its loaded face texture.
// Both selections are re-based against the bodypart manager's current bases (@+0x458 / +0x470), shifted
// by 8, and clamped to 0 when out of 0..7; the head index then goes through a fixed remap table.
// DEAD THIS: the twin never touches `this`, but the OG still ends in `ret 4` (callee-cleans the one
// stacked arg), so it is a real __thiscall member with a dead this — declaring it __cdecl emits a bare
// `ret` and cannot match. Body-confirmed vs PS2 0x342720 — PS2 computes (table[h] - 1) * 8 + 100, which is the same
// value as the OG's table[h] * 8 + 0x5c (MSVC folded the -1 into the constant).
int cOverlayTextureManager::GetPlayerFaceIndex(const sCharacterInfo *info)
{
    int remap[8] = { 7, 6, 4, 3, 2, 5, 1, 8 };
    const cBodypartManager *bodyparts = gTheGameManager.m_bodypartMgr;
    int head = info->head - bodyparts->m_numHeads + 8;
    int face = info->face - bodyparts->m_numFaceRows + 8;

    // `>= 8`, NOT `> 7`: the OG emits `cmp eax,8 / jl`; `> 7` emits `cmp eax,7 / jle`.
    if (head < 0 || head >= 8)
        head = 0;
    if (face < 0 || face >= 8)
        face = 0;

    return face + (remap[head] - 1) * 8 + 100;
}

// cOverlayTextureManager::LoadPlayerFace(int idx)  (OG 0x00435a30, 264B; PS2 LoadPlayerFace__22...Fi) — load
// one player-face texture into record `idx` and show the quarter that `idx` picks: bit 0 is the column, bit 1 the row of
// the 2x2 picture. PS2 has it folded into LoadPlayerFaceTextures 0x003427c0.
void cOverlayTextureManager::LoadPlayerFace(int idx)
{
    sFileName fn;
    GetPlayerFaceFileName(fn, idx);
    int part = idx & 3;
    unsigned char left = (unsigned char)((part & 1) * 128);
    unsigned char top = (unsigned char)(((part & 2) >> 1) * 128);
    m_tex[idx].m_handle = gpRenderer->LoadTexture(fn.name, 0, -1, 1, 1);
    unsigned char right = (unsigned char)(left + 127);
    unsigned char bottom = (unsigned char)(top + 127);
    Fn434d90(left, top, right, bottom, idx, 1.0f / 256.0f, 1.0f / 256.0f);
}

// cOverlayTextureManager::LoadPlayerFaceTextures(const sCharacterInfo*)  (OG 0x00435b40, 0x7c bytes; PS2
// LoadPlayerFaceTextures__22cOverlayTextureManagerFPC14sCharacterInfo) — when info!=0, record this character's
// face into the first free of two live-player slots (@+0x15e4/+0x15e8, -1 = empty) and LoadPlayerFace it; do
// nothing if both slots are taken. When info==0, load ALL 100..0xa3 face textures once (guarded by flag bit 3).
// PS2 0x3427c0 shape: the early-out tests come first, then a second test of info selects the work.
void cOverlayTextureManager::LoadPlayerFaceTextures(const sCharacterInfo *info)
{
    if (info) {
        if (m_playerFace[0] != -1 && m_playerFace[1] != -1)
            return;
    } else {
        if (m_loaded & 8)
            return;
        m_loaded |= 8;
    }

    if (info) {
        int idx = GetPlayerFaceIndex(info);
        if (m_playerFace[0] == -1)
            m_playerFace[0] = idx;
        else
            m_playerFace[1] = idx;
        LoadPlayerFace(idx);
    } else {
        for (int i = 100; i <= 163; i++)
            LoadPlayerFace(i);
    }
}

// cOverlayTextureManager::RemovePlayerFaceTextures(const sCharacterInfo*)  (OG 0x00435bc0, 0x7f bytes) — when
// info!=0, free the (up to 2) live player-face slots recorded @+0x15e8/+0x15e4 (indices into the handle table,
// stride 5, handle @+4), marking each spent (-1); when info==0 and loaded (flag 8), free all 64 character-face
// handles @+0xcc0 (last first).
void cOverlayTextureManager::RemovePlayerFaceTextures(const sCharacterInfo *info)
{
    if (info) {
        if (m_playerFace[0] == -1)
            return;
    } else {
        if ((m_loaded & 8) == 0)
            return;
        m_loaded &= ~8u;
    }

    if (info) {
        for (int i = 1; i >= 0; i--) {
            if (m_playerFace[i] != -1) {
                gpRenderer->UnloadTexture(m_tex[m_playerFace[i]].m_handle, 1);
                m_playerFace[i] = -1;
            }
        }
    } else {
        for (int i = 163; i >= 100; i--)
            gpRenderer->UnloadTexture(m_tex[i].m_handle, 1);
    }
}

// cOverlayTextureManager::LoadMenuTextures(int)  (0x00435c40, PS2 0x00342c00) -- once (flag 0x10): the pause menu's dial and
// arrows and, for the front end's menu (mode 0), the slider, the name entry icons and the word "Loading".
void cOverlayTextureManager::LoadMenuTextures(int mode)
{
    if ((m_loaded & 0x10) == 0) {
        m_loaded |= 0x10;
        m_tex[0xa4].m_handle = gpRenderer->LoadTexture("Game Data\\HUD\\Pause menu system\\pa dial.tga", 0, -1, 1, 1);
        Fn434e00(0xa4);
        m_tex[0xa5].m_handle = gpRenderer->LoadTexture("Game Data\\HUD\\Pause menu system\\pa dial pointer.tga", 0, -1, 1, 1);
        Fn434e00(0xa5);
        m_tex[0xa6].m_handle = gpRenderer->LoadTexture("Game Data\\HUD\\Pause menu system\\pa dial low.tga", 0, -1, 1, 1);
        Fn434e00(0xa6);
        m_tex[0xa7].m_handle = gpRenderer->LoadTexture("Game Data\\HUD\\Pause menu system\\pa dial high.tga", 0, -1, 1, 1);
        Fn434e00(0xa7);
        m_tex[0xa8].m_handle = gpRenderer->LoadTexture("Game Data\\HUD\\Pause menu system\\pa adjust arrow left.tga", 0, -1, 1, 1);
        Fn434d90(16, 13, 45, 50, 0xa8, 1.0f / 64.0f, 1.0f / 64.0f);
        m_tex[0xa9].m_handle = gpRenderer->LoadTexture("Game Data\\HUD\\Pause menu system\\pa adjust arrow right.tga", 0, -1, 1, 1);
        Fn434d90(17, 13, 46, 50, 0xa9, 1.0f / 64.0f, 1.0f / 64.0f);
        m_tex[0xaa].m_handle = gpRenderer->LoadTexture("Game Data\\Frontend\\Frontend bits\\Misc\\sound icon.tga", 0, -1, 1, 1);
        Fn434e00(0xaa);

        if (mode == 0) {
            m_tex[0xab].m_handle = gpRenderer->LoadTexture("Game Data\\Frontend\\Frontend bits\\Misc\\Slider Base.tga", 0, -1, 1, 1);
            Fn434d90(0, 0, 19, 63, 0xab, 1.0f / 64.0f, 1.0f / 64.0f);
            m_tex[0xac].m_handle = gpRenderer->LoadTexture("Game Data\\Frontend\\Frontend bits\\Misc\\Slider Base.tga", 0, -1, 1, 1);
            Fn434d90(30, 0, 33, 63, 0xac, 1.0f / 64.0f, 1.0f / 64.0f);
            m_tex[0xad].m_handle = gpRenderer->LoadTexture("Game Data\\Frontend\\Frontend bits\\Misc\\Slider Base.tga", 0, -1, 1, 1);
            Fn434d90(44, 0, 63, 63, 0xad, 1.0f / 64.0f, 1.0f / 64.0f);
            m_tex[0xae].m_handle = gpRenderer->LoadTexture("Game Data\\Frontend\\Frontend bits\\Misc\\Slider Inactive.tga", 0, -1, 1, 1);
            Fn434e00(0xae);
            m_tex[0xaf].m_handle = gpRenderer->LoadTexture("Game Data\\Frontend\\Frontend bits\\Misc\\space bar.tga", 0, -1, 1, 1);
            Fn434e00(0xaf);
            m_tex[0xb0].m_handle = gpRenderer->LoadTexture("Game Data\\Frontend\\Ch Builder Bits\\backspace.tga", 0, -1, 1, 1);
            Fn434e00(0xb0);
            m_tex[0xb1].m_handle = gpRenderer->LoadTexture("Game Data\\Frontend\\Ch Builder bits\\tick.tga", 0, -1, 1, 1);
            Fn434e00(0xb1);

            const char *language;
            switch (gpGameData->m_language) {
            case 0:  language = "Danish"; break;
            case 1:  language = "Dutch"; break;
            case 4:  language = "French"; break;
            case 5:  language = "German"; break;
            case 6:  language = "Italian"; break;
            case 7:  language = "Spanish"; break;
            case 8:  language = "Swedish"; break;
            default: language = "English"; break;
            }
            sFileName path;
            snprintf(path.name, std::size(path.name), "Game Data\\Frontend\\Frontend bits\\Misc\\Loading languages\\Loading word %s.tga", language);
            m_tex[0xb2].m_handle = gpRenderer->LoadTexture(path.name, 0, -1, 1, 1);
            Fn434e00(0xb2);
        }
    }
}

// cOverlayTextureManager::RemoveMenuTextures(int)  (OG 0x00436070, 0x5f bytes) — if loaded (flag 0x10), clear
// the flag then free two texture runs: when mode==0 the 8 handles @+0xdec (last first), then always
// the 7 handles @+0xd4c (last first).
void cOverlayTextureManager::RemoveMenuTextures(int mode)
{
    if (m_loaded & 0x10) {
        m_loaded &= ~0x10u;
        if (mode == 0) {
            for (int i = 0xb2; i >= 0xab; i--)
                gpRenderer->UnloadTexture(m_tex[i].m_handle, 1);
        }
        for (int i = 0xaa; i >= 0xa4; i--)
            gpRenderer->UnloadTexture(m_tex[i].m_handle, 1);
    }
}

// cOverlayTextureManager::LoadMenuBoxTextures(int)  (OG 0x004360d0, 0xa1d; PS2 0x00343140) -- once (flag 0x20): the nine parts of
// the standard menu box in blue and, for the front end (mode 1), in red with the character builder's box and the two tab
// boxes; for the pause menu (mode 2) its own box. The two scale locals are inferred from where VC6 stops expanding Fn434e00.
void cOverlayTextureManager::LoadMenuBoxTextures(int mode)
{
    if ((m_loaded & 0x20) == 0) {
        m_loaded |= 0x20;
        int blue;
        float perWidth = 1.0f / 128.0f, perHeight = 1.0f / 128.0f;
        blue = gpRenderer->LoadTexture("Game Data\\Frontend\\Frontend bits\\Menu Boxes\\Standard\\Menu Box Blue.tga", 0, -1, 1, 1);
        m_tex[0xb3].m_handle = blue;
        Fn434d90(0, 0, 63, 63, 0xb3, perWidth, perHeight);
        m_tex[0xb4].m_handle = blue;
        Fn434d90(64, 0, 127, 63, 0xb4, perWidth, perHeight);
        m_tex[0xb5].m_handle = blue;
        Fn434d90(64, 64, 127, 127, 0xb5, perWidth, perHeight);
        m_tex[0xb6].m_handle = blue;
        Fn434d90(0, 64, 63, 127, 0xb6, perWidth, perHeight);
        m_tex[0xb7].m_handle = blue;
        Fn434d90(62, 0, 65, 63, 0xb7, perWidth, perHeight);
        m_tex[0xb8].m_handle = blue;
        Fn434d90(64, 62, 127, 65, 0xb8, perWidth, perHeight);
        m_tex[0xb9].m_handle = blue;
        Fn434d90(62, 64, 65, 127, 0xb9, perWidth, perHeight);
        m_tex[0xba].m_handle = blue;
        Fn434d90(0, 62, 63, 65, 0xba, perWidth, perHeight);
        m_tex[0xbb].m_handle = blue;
        Fn434d90(62, 62, 65, 65, 0xbb, perWidth, perHeight);
        if (mode == 1) {
            int red = gpRenderer->LoadTexture("Game Data\\Frontend\\Frontend bits\\Menu Boxes\\Standard\\Menu Box Red.tga", 0, -1, 1, 1);
            m_tex[0xbc].m_handle = red;
            Fn434d90(0, 0, 63, 63, 0xbc, perWidth, perHeight);
            m_tex[0xbd].m_handle = red;
            Fn434d90(64, 0, 127, 63, 0xbd, perWidth, perHeight);
            m_tex[0xbe].m_handle = red;
            Fn434d90(64, 64, 127, 127, 0xbe, perWidth, perHeight);
            m_tex[0xbf].m_handle = red;
            Fn434d90(0, 64, 63, 127, 0xbf, perWidth, perHeight);
            m_tex[0xc0].m_handle = red;
            Fn434d90(62, 0, 65, 63, 0xc0, perWidth, perHeight);
            m_tex[0xc1].m_handle = red;
            Fn434d90(64, 62, 127, 65, 0xc1, perWidth, perHeight);
            m_tex[0xc2].m_handle = red;
            Fn434d90(62, 64, 65, 127, 0xc2, perWidth, perHeight);
            m_tex[0xc3].m_handle = red;
            Fn434d90(0, 62, 63, 65, 0xc3, perWidth, perHeight);
            m_tex[0xc4].m_handle = red;
            Fn434d90(62, 62, 65, 65, 0xc4, perWidth, perHeight);
            m_tex[0xce].m_handle = gpRenderer->LoadTexture("Game Data\\Frontend\\Ch Builder Bits\\ch top left.tga", 0, -1, 1, 1);
            Fn434e00(0xce);
            m_tex[0xcf].m_handle = gpRenderer->LoadTexture("Game Data\\Frontend\\Ch Builder Bits\\ch top right.tga", 0, -1, 1, 1);
            Fn434e00(0xcf);
            m_tex[0xd0].m_handle = gpRenderer->LoadTexture("Game Data\\Frontend\\Ch Builder Bits\\ch bottom right.tga", 0, -1, 1, 1);
            Fn434e00(0xd0);
            m_tex[0xd1].m_handle = gpRenderer->LoadTexture("Game Data\\Frontend\\Ch Builder Bits\\ch bottom left.tga", 0, -1, 1, 1);
            Fn434e00(0xd1);
            m_tex[0xd2].m_handle = gpRenderer->LoadTexture("Game Data\\Frontend\\Ch Builder Bits\\ch top mid.tga", 0, -1, 1, 1);
            Fn434e00(0xd2);
            m_tex[0xd3].m_handle = gpRenderer->LoadTexture("Game Data\\Frontend\\Ch Builder Bits\\ch right.tga", 0, -1, 1, 1);
            Fn434e00(0xd3);
            m_tex[0xd4].m_handle = gpRenderer->LoadTexture("Game Data\\Frontend\\Ch Builder Bits\\ch bottom mid.tga", 0, -1, 1, 1);
            Fn434e00(0xd4);
            m_tex[0xd5].m_handle = gpRenderer->LoadTexture("Game Data\\Frontend\\Ch Builder Bits\\ch left.tga", 0, -1, 1, 1);
            Fn434e00(0xd5);
            m_tex[0xd6].m_handle = gpRenderer->LoadTexture("Game Data\\Frontend\\Ch Builder Bits\\ch middle.tga", 0, -1, 1, 1);
            Fn434e00(0xd6);
            m_tex[0xd7].m_handle = gpRenderer->LoadTexture("Game Data\\Frontend\\Frontend bits\\Menu Boxes\\Tabs\\Blue Top left.tga", 0, -1, 1, 1);
            Fn434e00(0xd7);
            m_tex[0xd8].m_handle = gpRenderer->LoadTexture("Game Data\\Frontend\\Frontend bits\\Menu Boxes\\Tabs\\Blue Top right.tga", 0, -1, 1, 1);
            Fn434e00(0xd8);
            m_tex[0xd9].m_handle = gpRenderer->LoadTexture("Game Data\\Frontend\\Frontend bits\\Menu Boxes\\Tabs\\Blue Bottom right.tga", 0, -1, 1, 1);
            Fn434e00(0xd9);
            m_tex[0xda].m_handle = gpRenderer->LoadTexture("Game Data\\Frontend\\Frontend bits\\Menu Boxes\\Tabs\\Blue Bottom left.tga", 0, -1, 1, 1);
            Fn434e00(0xda);
            m_tex[0xdb].m_handle = gpRenderer->LoadTexture("Game Data\\Frontend\\Frontend bits\\Menu Boxes\\Tabs\\Blue Top.tga", 0, -1, 1, 1);
            Fn434e00(0xdb);
            m_tex[0xdc].m_handle = gpRenderer->LoadTexture("Game Data\\Frontend\\Frontend bits\\Menu Boxes\\Tabs\\Blue Right.tga", 0, -1, 1, 1);
            Fn434e00(0xdc);
            m_tex[0xdd].m_handle = gpRenderer->LoadTexture("Game Data\\Frontend\\Frontend bits\\Menu Boxes\\Tabs\\Blue Bottom.tga", 0, -1, 1, 1);
            Fn434e00(0xdd);
            m_tex[0xde].m_handle = gpRenderer->LoadTexture("Game Data\\Frontend\\Frontend bits\\Menu Boxes\\Tabs\\Blue Left.tga", 0, -1, 1, 1);
            Fn434e00(0xde);
            m_tex[0xdf].m_handle = gpRenderer->LoadTexture("Game Data\\Frontend\\Frontend bits\\Menu Boxes\\Tabs\\Blue Middle.tga", 0, -1, 1, 1);
            Fn434e00(0xdf);
            m_tex[0xe0].m_handle = gpRenderer->LoadTexture("Game Data\\Frontend\\Frontend bits\\Menu Boxes\\Tabs\\Red Top left.tga", 0, -1, 1, 1);
            Fn434e00(0xe0);
            m_tex[0xe1].m_handle = gpRenderer->LoadTexture("Game Data\\Frontend\\Frontend bits\\Menu Boxes\\Tabs\\Red Top right.tga", 0, -1, 1, 1);
            Fn434e00(0xe1);
            m_tex[0xe2].m_handle = gpRenderer->LoadTexture("Game Data\\Frontend\\Frontend bits\\Menu Boxes\\Tabs\\Red Bottom right.tga", 0, -1, 1, 1);
            Fn434e00(0xe2);
            m_tex[0xe3].m_handle = gpRenderer->LoadTexture("Game Data\\Frontend\\Frontend bits\\Menu Boxes\\Tabs\\Red Bottom left.tga", 0, -1, 1, 1);
            Fn434e00(0xe3);
            m_tex[0xe4].m_handle = gpRenderer->LoadTexture("Game Data\\Frontend\\Frontend bits\\Menu Boxes\\Tabs\\Red Top.tga", 0, -1, 1, 1);
            Fn434e00(0xe4);
            m_tex[0xe5].m_handle = gpRenderer->LoadTexture("Game Data\\Frontend\\Frontend bits\\Menu Boxes\\Tabs\\Red Right.tga", 0, -1, 1, 1);
            Fn434e00(0xe5);
            m_tex[0xe6].m_handle = gpRenderer->LoadTexture("Game Data\\Frontend\\Frontend bits\\Menu Boxes\\Tabs\\Red Bottom.tga", 0, -1, 1, 1);
            Fn434e00(0xe6);
            m_tex[0xe7].m_handle = gpRenderer->LoadTexture("Game Data\\Frontend\\Frontend bits\\Menu Boxes\\Tabs\\Red Left.tga", 0, -1, 1, 1);
            Fn434e00(0xe7);
            m_tex[0xe8].m_handle = gpRenderer->LoadTexture("Game Data\\Frontend\\Frontend bits\\Menu Boxes\\Tabs\\Red Middle.tga", 0, -1, 1, 1);
            Fn434e00(0xe8);
        } else if (mode == 2) {
            m_tex[0xc5].m_handle = gpRenderer->LoadTexture("Game Data\\Frontend\\Frontend bits\\Menu Boxes\\Pause\\Top left.tga", 0, -1, 1, 1);
            Fn434e00(0xc5);
            m_tex[0xc6].m_handle = gpRenderer->LoadTexture("Game Data\\Frontend\\Frontend bits\\Menu Boxes\\Pause\\Top right.tga", 0, -1, 1, 1);
            Fn434e00(0xc6);
            m_tex[0xc7].m_handle = gpRenderer->LoadTexture("Game Data\\Frontend\\Frontend bits\\Menu Boxes\\Pause\\Bottom right.tga", 0, -1, 1, 1);
            Fn434e00(0xc7);
            m_tex[0xc8].m_handle = gpRenderer->LoadTexture("Game Data\\Frontend\\Frontend bits\\Menu Boxes\\Pause\\Bottom left.tga", 0, -1, 1, 1);
            Fn434e00(0xc8);
            m_tex[0xc9].m_handle = gpRenderer->LoadTexture("Game Data\\Frontend\\Frontend bits\\Menu Boxes\\Pause\\Top.tga", 0, -1, 1, 1);
            Fn434e00(0xc9);
            m_tex[0xca].m_handle = gpRenderer->LoadTexture("Game Data\\Frontend\\Frontend bits\\Menu Boxes\\Pause\\Right.tga", 0, -1, 1, 1);
            Fn434e00(0xca);
            m_tex[0xcb].m_handle = gpRenderer->LoadTexture("Game Data\\Frontend\\Frontend bits\\Menu Boxes\\Pause\\Bottom.tga", 0, -1, 1, 1);
            Fn434e00(0xcb);
            m_tex[0xcc].m_handle = gpRenderer->LoadTexture("Game Data\\Frontend\\Frontend bits\\Menu Boxes\\Pause\\Left.tga", 0, -1, 1, 1);
            Fn434e00(0xcc);
            m_tex[0xcd].m_handle = gpRenderer->LoadTexture("Game Data\\Frontend\\Frontend bits\\Menu Boxes\\Pause\\Middle.tga", 0, -1, 1, 1);
            Fn434e00(0xcd);
        }
    }
}

// cOverlayTextureManager::RemoveMenuBoxTextures(int)  (OG 0x00436af0, 0x31b bytes) — if loaded (flag 0x20),
// free the menu-box textures. mode==1: the 27-handle set [0x489..0x407] then [0x3ad]; mode==2: the 8-handle set
// [0x402..0x3df] then [0x3da]. The last-handle free is a SHARED call site after the branch; the [0x380] base
// texture is always freed last (a mode other than 1/2 skips straight to it). Early-returns when not loaded.
void cOverlayTextureManager::RemoveMenuBoxTextures(int mode)
{
    if ((m_loaded & 0x20) == 0)
        return;
    m_loaded &= ~0x20u;
    if (mode == 1) {
        gpRenderer->UnloadTexture(m_tex[0xe8].m_handle, 1);
        gpRenderer->UnloadTexture(m_tex[0xe7].m_handle, 1);
        gpRenderer->UnloadTexture(m_tex[0xe6].m_handle, 1);
        gpRenderer->UnloadTexture(m_tex[0xe5].m_handle, 1);
        gpRenderer->UnloadTexture(m_tex[0xe4].m_handle, 1);
        gpRenderer->UnloadTexture(m_tex[0xe3].m_handle, 1);
        gpRenderer->UnloadTexture(m_tex[0xe2].m_handle, 1);
        gpRenderer->UnloadTexture(m_tex[0xe1].m_handle, 1);
        gpRenderer->UnloadTexture(m_tex[0xe0].m_handle, 1);
        gpRenderer->UnloadTexture(m_tex[0xdf].m_handle, 1);
        gpRenderer->UnloadTexture(m_tex[0xde].m_handle, 1);
        gpRenderer->UnloadTexture(m_tex[0xdd].m_handle, 1);
        gpRenderer->UnloadTexture(m_tex[0xdc].m_handle, 1);
        gpRenderer->UnloadTexture(m_tex[0xdb].m_handle, 1);
        gpRenderer->UnloadTexture(m_tex[0xda].m_handle, 1);
        gpRenderer->UnloadTexture(m_tex[0xd9].m_handle, 1);
        gpRenderer->UnloadTexture(m_tex[0xd8].m_handle, 1);
        gpRenderer->UnloadTexture(m_tex[0xd7].m_handle, 1);
        gpRenderer->UnloadTexture(m_tex[0xd6].m_handle, 1);
        gpRenderer->UnloadTexture(m_tex[0xd5].m_handle, 1);
        gpRenderer->UnloadTexture(m_tex[0xd4].m_handle, 1);
        gpRenderer->UnloadTexture(m_tex[0xd3].m_handle, 1);
        gpRenderer->UnloadTexture(m_tex[0xd2].m_handle, 1);
        gpRenderer->UnloadTexture(m_tex[0xd1].m_handle, 1);
        gpRenderer->UnloadTexture(m_tex[0xd0].m_handle, 1);
        gpRenderer->UnloadTexture(m_tex[0xcf].m_handle, 1);
        gpRenderer->UnloadTexture(m_tex[0xce].m_handle, 1);
        gpRenderer->UnloadTexture(m_tex[0xbc].m_handle, 1);
    } else if (mode == 2) {
        gpRenderer->UnloadTexture(m_tex[0xcd].m_handle, 1);
        gpRenderer->UnloadTexture(m_tex[0xcc].m_handle, 1);
        gpRenderer->UnloadTexture(m_tex[0xcb].m_handle, 1);
        gpRenderer->UnloadTexture(m_tex[0xca].m_handle, 1);
        gpRenderer->UnloadTexture(m_tex[0xc9].m_handle, 1);
        gpRenderer->UnloadTexture(m_tex[0xc8].m_handle, 1);
        gpRenderer->UnloadTexture(m_tex[0xc7].m_handle, 1);
        gpRenderer->UnloadTexture(m_tex[0xc6].m_handle, 1);
        gpRenderer->UnloadTexture(m_tex[0xc5].m_handle, 1);
    }
    gpRenderer->UnloadTexture(m_tex[0xb3].m_handle, 1);
}

// cOverlayTextureManager::LoadSecondaryBackGroundTextures()  (0x00436e10, PS2 0x00343e90) -- once (flag 0x40): the menu
// background in four colours, each in four parts numbered in the file name.
void cOverlayTextureManager::LoadSecondaryBackGroundTextures()
{
    if ((m_loaded & 0x40) == 0) {
        m_loaded |= 0x40;
        sFileName fn;
        const char *colours[4] = { "Blue", "Red", "Yellow", "Orange" };
        int slot = 0xe9;
        for (int c = 0; c < 4; c++) {
            snprintf(fn.name, std::size(fn.name), "Game Data\\Frontend\\Background\\%s\\Back%s1.tga", "PC", colours[c]);
            int len = (int)strlen(fn.name);
            for (int n = 0; n < 4; n++) {
                fn.name[len - 5] = (char)('1' + n);
                m_tex[slot].m_handle = gpRenderer->LoadTexture(fn.name, 0, -1, 1, 1);
                Fn434e00(slot);
                slot++;
            }
        }
    }
}

// cOverlayTextureManager::RemoveSecondaryBackGroundTextures()  (OG 0x00436f20, 0x30 bytes) — if loaded
// (flag 0x40), free the group's 16 texture handles (first to last, as on PS2).
void cOverlayTextureManager::RemoveSecondaryBackGroundTextures()
{
    if (m_loaded & 0x40) {
        m_loaded &= ~0x40u;
        for (int i = 0xe9; i <= 0xf8; i++)
            gpRenderer->UnloadTexture(m_tex[i].m_handle, 1);
    }
}

// cOverlayTextureManager::LoadSecondaryCircularThingTextures()  (0x00436f50, PS2 0x00344020) -- once (flag 0x80): the 19
// icons of the circular menu.
void cOverlayTextureManager::LoadSecondaryCircularThingTextures()
{
    if ((m_loaded & 0x80) == 0) {
        m_loaded |= 0x80;
        m_tex[0xf9].m_handle = gpRenderer->LoadTexture("Game Data\\Frontend\\Frontend bits\\Circular Thing\\circular thing.tga", 0, -1, 1, 1);
        Fn434e00(0xf9);
        m_tex[0xfa].m_handle = gpRenderer->LoadTexture("Game Data\\Frontend\\Frontend bits\\Circular Thing\\one player icon.tga", 0, -1, 1, 1);
        Fn434e00(0xfa);
        m_tex[0xfb].m_handle = gpRenderer->LoadTexture("Game Data\\Frontend\\Frontend bits\\Circular Thing\\two player icon.tga", 0, -1, 1, 1);
        Fn434e00(0xfb);
        m_tex[0xfc].m_handle = gpRenderer->LoadTexture("Game Data\\Frontend\\Frontend bits\\Circular Thing\\builder icon.tga", 0, -1, 1, 1);
        Fn434e00(0xfc);
        m_tex[0xfd].m_handle = gpRenderer->LoadTexture("Game Data\\Frontend\\Frontend bits\\Circular Thing\\options logo.tga", 0, -1, 1, 1);
        Fn434e00(0xfd);
        m_tex[0xfe].m_handle = gpRenderer->LoadTexture("Game Data\\Frontend\\Frontend bits\\Circular Thing\\load and save icon.tga", 0, -1, 1, 1);
        Fn434e00(0xfe);
        m_tex[0xff].m_handle = gpRenderer->LoadTexture("Game Data\\Frontend\\Frontend bits\\Circular Thing\\Mode Icon Adventure.tga", 0, -1, 1, 1);
        Fn434e00(0xff);
        m_tex[0x100].m_handle = gpRenderer->LoadTexture("Game Data\\Frontend\\Frontend bits\\Circular Thing\\Mode Icon Arcade.tga", 0, -1, 1, 1);
        Fn434e00(0x100);
        m_tex[0x101].m_handle = gpRenderer->LoadTexture("Game Data\\Frontend\\Frontend bits\\Circular Thing\\Mode Icon Best Times.tga", 0, -1, 1, 1);
        Fn434e00(0x101);
        m_tex[0x102].m_handle = gpRenderer->LoadTexture("Game Data\\Frontend\\Frontend bits\\Circular Thing\\Mode Icon Time Attack.tga", 0, -1, 1, 1);
        Fn434e00(0x102);
        m_tex[0x103].m_handle = gpRenderer->LoadTexture("Game Data\\Frontend\\Frontend bits\\Circular Thing\\Mode Icon Bonus Games.tga", 0, -1, 1, 1);
        Fn434e00(0x103);
        m_tex[0x104].m_handle = gpRenderer->LoadTexture("Game Data\\Frontend\\Frontend bits\\Circular Thing\\Mode Icon Battle.tga", 0, -1, 1, 1);
        Fn434e00(0x104);
        m_tex[0x105].m_handle = gpRenderer->LoadTexture("Game Data\\Frontend\\Frontend bits\\Circular Thing\\Mode Icon League.tga", 0, -1, 1, 1);
        Fn434e00(0x105);
        m_tex[0x106].m_handle = gpRenderer->LoadTexture("Game Data\\Frontend\\Frontend bits\\Circular Thing\\World Icon Sandy Bay.tga", 0, -1, 1, 1);
        Fn434e00(0x106);
        m_tex[0x107].m_handle = gpRenderer->LoadTexture("Game Data\\Frontend\\Frontend bits\\Circular Thing\\World Icon Arctic.tga", 0, -1, 1, 1);
        Fn434e00(0x107);
        m_tex[0x108].m_handle = gpRenderer->LoadTexture("Game Data\\Frontend\\Frontend bits\\Circular Thing\\World Icon Adventurers.tga", 0, -1, 1, 1);
        Fn434e00(0x108);
        m_tex[0x109].m_handle = gpRenderer->LoadTexture("Game Data\\Frontend\\Frontend bits\\Circular Thing\\World Icon LOM.tga", 0, -1, 1, 1);
        Fn434e00(0x109);
        m_tex[0x10a].m_handle = gpRenderer->LoadTexture("Game Data\\Frontend\\Frontend bits\\Circular Thing\\World Icon Xalax.tga", 0, -1, 1, 1);
        Fn434e00(0x10a);
        m_tex[0x10b].m_handle = gpRenderer->LoadTexture("Game Data\\Frontend\\Frontend bits\\Circular Thing\\Exit Icon.tga", 0, -1, 1, 1);
        Fn434e00(0x10b);
    }
}

// cOverlayTextureManager::RemoveSecondaryCircularThingTextures()  (OG 0x00437350, 0x30 bytes) — if loaded
// (flag 0x80), free the group's 19 texture handles (last to first, as on PS2).
void cOverlayTextureManager::RemoveSecondaryCircularThingTextures()
{
    if (m_loaded & 0x80) {
        m_loaded &= ~0x80u;
        for (int i = 0x10b; i >= 0xf9; i--)
            gpRenderer->UnloadTexture(m_tex[i].m_handle, 1);
    }
}

// cOverlayTextureManager::LoadMouseCursorTextures()  (0x00437380, PS2 0x003444f0) -- once (flag 0x100): the two mouse
// cursors, both in one picture.
void cOverlayTextureManager::LoadMouseCursorTextures()
{
    if ((m_loaded & 0x100) == 0) {
        m_loaded |= 0x100;
        int handle = gpRenderer->LoadTexture("Game Data\\Frontend\\Frontend bits\\Misc\\Cursors.tga", 0, -1, 1, 1);
        m_tex[0x10c].m_handle = handle;
        Fn434d90(9, 0, 59, 63, 0x10c, 1.0f / 128.0f, 1.0f / 64.0f);
        m_tex[0x10d].m_handle = handle;
        Fn434d90(72, 0, 122, 63, 0x10d, 1.0f / 128.0f, 1.0f / 64.0f);
    }
}

// cOverlayTextureManager::RemoveMouseCursorTextures()  (OG 0x00437400, 0x21 bytes) — if loaded (flag 0x100),
// clear the flag and free the cursor texture handle (@+0x1508) via the renderer.
void cOverlayTextureManager::RemoveMouseCursorTextures()
{
    if (m_loaded & 0x100) {
        m_loaded &= ~0x100u;
        gpRenderer->UnloadTexture(m_tex[0x10d].m_handle, 1);
    }
}

// cOverlayTextureManager::LoadLoadingScreenTextures(int)  (OG 0x00437430, 0x301 bytes, then the two jump tables; PS2
// 0x003445e0) -- once (flag 0x200): the world's background in four quarters, the loading bar's three parts, the word
// "Loading" in the player's language and the two equaliser bricks.
void cOverlayTextureManager::LoadLoadingScreenTextures(int world)
{
    if ((m_loaded & 0x200) == 0) {
        m_loaded |= 0x200;
        sFileName path;
        const char *worldName;
        switch (world) {
        case 0:  worldName = "Sandy bay"; break;
        case 1:  worldName = "Arctic"; break;
        case 2:  worldName = "Dino Valley"; break;
        case 3:  worldName = "Mars"; break;
        case 4:  worldName = "xalax"; break;
        default: worldName = "Frontend"; break;
        }

        snprintf(path.name, std::size(path.name), "Game Data\\Frontend\\Frontend bits\\Loading Screens\\Backgrounds\\%s\\Loading %s 01.tga", "PC", worldName);
        int len = (int)strlen(path.name);
        for (int i = 0; i < 4; i++) {
            path.name[len - 5] = (char)('1' + i);
            m_tex[0x10e + i].m_handle = gpRenderer->LoadTexture(path.name, 0, -1, 1, 1);
            Fn434e00(0x10e + i);
        }

        snprintf(path.name, std::size(path.name), "Game Data\\Frontend\\Frontend bits\\Loading Screens\\Loading bar %s.tga", worldName);
        m_tex[0x112].m_handle = gpRenderer->LoadTexture(path.name, 0, -1, 1, 1);
        Fn434d90(0, 0, 30, 63, 0x112, 1.0f / 64.0f, 1.0f / 64.0f);
        m_tex[0x113].m_handle = gpRenderer->LoadTexture(path.name, 0, -1, 1, 1);
        Fn434d90(31, 0, 32, 63, 0x113, 1.0f / 64.0f, 1.0f / 64.0f);
        m_tex[0x114].m_handle = gpRenderer->LoadTexture(path.name, 0, -1, 1, 1);
        Fn434d90(33, 0, 63, 63, 0x114, 1.0f / 64.0f, 1.0f / 64.0f);

        const char *language;
        switch (gpGameData->m_language) {
        case 0:  language = "Danish"; break;
        case 1:  language = "Dutch"; break;
        case 4:  language = "French"; break;
        case 5:  language = "German"; break;
        case 6:  language = "Italian"; break;
        case 7:  language = "Spanish"; break;
        case 8:  language = "Swedish"; break;
        default: language = "English"; break;
        }
        snprintf(path.name, std::size(path.name), "Game Data\\Frontend\\Frontend bits\\Loading Screens\\Loading languages\\Loading word %s.tga", language);
        m_tex[0x115].m_handle = gpRenderer->LoadTexture(path.name, 0, -1, 1, 1);
        Fn434e00(0x115);

        snprintf(path.name, std::size(path.name), "Game Data\\Frontend\\Frontend bits\\Loading Screens\\equaliser %s.tga", worldName);
        m_tex[0x116].m_handle = gpRenderer->LoadTexture(path.name, 0, -1, 1, 1);
        Fn434d90(0, 6, 63, 18, 0x116, 1.0f / 64.0f, 1.0f / 64.0f);
        m_tex[0x117].m_handle = gpRenderer->LoadTexture(path.name, 0, -1, 1, 1);
        Fn434d90(0, 18, 63, 20, 0x117, 1.0f / 64.0f, 1.0f / 64.0f);
    }
}

// cOverlayTextureManager::RemoveLoadingScreenTextures(int)  (OG 0x00437770, 0x34 bytes) — if loaded (flag
// 0x200), free the group's 10 texture handles (last to first, as on PS2). The int arg is
// unused (present in the ABI => RET 4).
void cOverlayTextureManager::RemoveLoadingScreenTextures(int mode)
{
    (void)mode;
    if (m_loaded & 0x200) {
        m_loaded &= ~0x200u;
        for (int i = 0x117; i >= 0x10e; i--)
            gpRenderer->UnloadTexture(m_tex[i].m_handle, 1);
    }
}
