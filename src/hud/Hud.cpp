// hud.cpp — cHUD (in-race heads-up display, one per player, named "HUD %d"). PS2 twin hud.cpp / cHUD.
// Backend base. Re-homed 2026-07-12 from the src/unknown/tu_0042e060.cpp placeholder (was cUnk530788):
// vtable 0x00530788 is cHUD::__vt, so FUN_0042e060 is ~cHUD (its own placeholder note predicted this).
//
// PC anchor (Ghidra): cObject-derived game object, ctor 0x0042dfa0 = cHUD::cHUD(sInitHUD*) (installs vtable
// 0x00530788, size 0x208, created per-racer by cHUDManager setup 0x00432f80 via the "HUD %d" name-format).
// NOTE: the PC DX8 HUD implementation diverges heavily from the PS2 one (see memory camera-hud-scout) — only
// the destructor pair is reconstructed here so far.

#include "PlaceText.h"
#include "Localisation.h"
#include <iterator>
#include "FloatToInt.h"   // FloatToInt (attested header inline)
#include "PortableMaths.h"
#include "RenderObject.h"
#include "Models.h"
#include "RenderGroup.h"
#include "Hud.h"
#include "Font.h"       // cLegoFontManager + g_legoFontMgr @0x005544c4 (m_fonts[4] font-slot array)
#include "CheckPoint.h" // cCheckPointObjectInfo (cHUD+0x68, cLegoRacer+0x120): lap, flags, lap timer
#include "LegoRacer.h"  // cLegoRacer (cHUD+0x64): m_checkPointInfo +0x120, m_mobile +0x1e8
#include "LapTimer.h"   // cTimerText(float, unsigned char) @0x004c1650 -- formats a time as "MM:SS.CC"
#include "GameData.h"   // gpGameData @0x0053e3bc + gpRaceData @0x0053e3c0
#include "BattleManager.h"   // cBattleManager::GetFightPosition (0x00406980) -- race position in battle mode
#include "StoryControl.h"   // RaceData() typed gpRaceData view; cStoryManager award members
#include "GameControl.h"   // gTheGameManager -- owns the sub-manager pointers (split-variable fix)
#include "Maths.h"
#include "MathsConstants.h"
#include "MiniFigConstants.h"
#include "RaceStartConstants.h"
#include "LegoWeapon.h"       // cLegoWeapon
#include "InitGeneralMobile.h"   // sInitGeneralMobile
#include "InitSoundEffect.h"     // sInitSoundEffect
#include "BonusGames.h"          // cBonusGameManager, sBonusGameHUDItems
#include <stdio.h>

// Checkpoint arrow: camera offsets for each split-screen layout and offsets from the checkpoint.
static const Vector CPArrowCamOffsetSingle(0.0f, 11.0f, 20.0f);       // 0x0056bb78
static const Vector CPArrowCamOffsetVertical(0.0f, 15.0f, 20.0f);     // 0x0056bbd0
static const Vector CPArrowCamOffsetHorizontal(0.0f, 5.0f, 20.0f);    // 0x0056bbe0
static const Vector CPArrowCPOffset(0.0f, 7.0f, -3.0f);               // 0x0056bd18
static const Vector CPArrowCPOffset2(0.0f, 8.0f, 0.0f);               // 0x0056bbc0

const float CPArrowMoveSpeed = 80.0f;                                 // 0x00530744  [inferred]
static const float CPArrowMoveRate = 1.0f / CPArrowMoveSpeed;         // 0x0056bc70  [inferred]
const float CPArrowBobSpeed = 10.0f;                                  // 0x00530748  [inferred]
const float CPArrowCamBobSize = 0.5f;                                 // 0x0053074c  [inferred]
const float CPArrowCPBobSize = 0.2f;                                  // 0x00530750  [inferred]
const float RageGaugeSpeed = 1.0f;                                    // 0x00530754  [inferred] full gauges per second
const float HUDFadeTime = 1.0f;                                       // 0x00530758  [inferred]
static const float HUDFadeRate = 1.0f / HUDFadeTime;                  // 0x0056bc78  [inferred]

// 0x00431ef0 -- Vector::Dot's out-of-line COMDAT copy. Dot is a header inline (include/Maths.h); cHUD::UpdateCPArrow
// (0x004310a0) is its lone caller here.

// A 20-byte position-icon record: cHUD::UpdateRacePosition copies one (indexed by finishing place) out of
// the overlay-texture manager's table @g_overlayTexMgr+0x25c into the position-icon overlay's +0x30.
// (sHudPosIcon retired 03.12.2026: the record is sOverlayTexture, cOverlay::texture / cOverlayTextureManager::m_tex.)

// cHUD::SetRecordText()  (OG 0x00430d20, 0x1b9 bytes; PS2 SetRecordText__4cHUDFv @0x0033b340) — when the
// session is in the record-attack sub-state (*(int*)(gpRaceData+8)==5), (re)build the two on-screen record
// widgets: the holder-name text @this+0xa0 and the time text @this+0xa4. Font (g_legoFontMgr slot 3), layer,
// HUD-position layout (elements 0x23/0x24/0x1e) and scale are applied to both; the best-lap record for the
// current track/mode (gpRaceData +0xc/+0x10) is fetched from cBestTimes @gpGameData+0x244, its time formatted
// via cTimerText onto the time widget and its name onto the name widget. The name scale is shrunk to fit when
// the two positions are closer than one element's width, and the name is cleared then re-shown iff time>=0.
void cHUD::SetRecordText()
{
    if (RaceData()->m_gameMode == 5) {
        cFont *font = (cFont *)gTheGameManager.m_fontMgr->m_fonts[3];
        m_texts[12]->SetFont(*font);
        m_texts[13]->SetFont(*font);
        m_texts[12]->SetLayer(4);
        m_texts[13]->SetLayer(4);
        cHUDManager *m = this->manager;
        sPoint pos1 = *m->hudPositions.GetHUDPosition(0x23);
        m = this->manager;
        sPoint pos2 = *m->hudPositions.GetHUDPosition(0x24);
        m_texts[12]->SetPosition(pos1, -1);
        m_texts[13]->SetPosition(pos2, -1);
        m = this->manager;
        float scale = m->hudPositions.GetHUDPosition(0x1e)->x;
        m_texts[12]->SetScale(scale);
        m_texts[13]->SetScale(scale);
        sBestTime rec = *gpGameData->m_bestTimes.GetBestLapTime(RaceData()->m_world, RaceData()->m_track);
        cTimerText tt(rec.time, 0x3a);
        m_texts[13]->SetText((const unsigned char *)&tt, 0xc, 0.0f);
        m_texts[12]->SetText(rec.holderName.name, 8, 0.0f);
        float thr = m_texts[12]->cachedWidth;
        float diff = pos2.x - pos1.x - 0.01f;
        if (thr > diff)
            scale = diff / thr * scale;
        m_texts[12]->SetScale(scale);
        m_texts[12]->SetText(-1, 0, 0.0f);
        if (rec.time >= 0.0f)
            m_texts[12]->SetText(rec.holderName.name, 8, 0.0f);
    }
}

// 0x0042dfa0, PAL 0x003378c0. Start with an ended HUD and empty widget slots.
cHUD::cHUD(sInitHUD *init)
    : cObject(9, init, 0), m_mode(7), m_stateTime(0), manager(init->manager),
      ownerRacer(0), trackedEntity(0), m_camera(0), m_arrow(0),
      m_arrowTime(0), m_arrowMode(0), m_arrowCheckPoint(0), m_rage(0),
      WeaponTimer(0), WeaponCountDownTimer(0), WeaponMode(-1), WeaponTimerCount(0), m_sound(0)
{
    for (int i = 0; i < 17; ++i)
        m_texts[i] = 0;
    for (int j = 0; j < OVERLAYS; ++j)
        m_overlays[j] = 0;
}

const char *BonusMapTexture = "Game Data\\HUD\\Bonus Games\\map.tga";   // 0x0053fc4c

// Port: from one digit of the place to the next, in widths of a digit
static const float PlaceDigitDistance = 0.7f;

// cHUD::InitialiseObject()  (OG 0x0042e070, 0x10c1 bytes; PS2 0x00337aa0) -- make everything one player's display can
// show, all of it hidden: the checkpoint arrow, the texts, the overlays with their places and textures, the parts of
// the race or the bonus game map, and the sound of the weapon icons.
void cHUD::InitialiseObject()
{
    cObject::InitialiseObject();
    if (manager->m_mapMode == 0 || manager->m_mapMode == 2) {
        char arrowName[32];
        snprintf(arrowName, std::size(arrowName), "%s CPArrow", m_objName.d);
        sInitGeneralMobile init(
            sInitCObject(0xe, String24(arrowName), String24("")),
            sInitMobilePhysics(sInitAtomPhysics(Vector(0.0f, 0.0f, 0.0f), Quaternion(Vector(0.0f, 0.0f, 0.0f), 1.0f),
                                                0.0f, 0.0f, 0),
                               1.0f, MatDiag(1.0f, 1.0f, 1.0f)),
            "game data\\HUD\\3D arrow\\3d arrow.md2");
        init.SetFlags13_20(1);
        m_arrow = new cGreenHudArrowThing(9, &init);
        m_arrow->InitialiseObject();
        m_arrow->m_State.SetFlag22(1);
    }

    sTextStringProps textProps;
    textProps.font = gTheGameManager.m_fontMgr->m_fonts[3];
    textProps.colour = cBGRA(255, 255, 255, 0);
    for (int i = 0; i < 17; i++)
        m_texts[i] = gOverlayManager.GetTextString(textProps, -1);

    cOverlayTextureManager *textures = gTheGameManager.m_overlayTextureMgr;
    sOverlayProps props;
    props.corner[0] = manager->GetHUDPosition(0);
    props.corner[1] = props.corner[0];
    props.corner[1] += manager->GetHUDPosition(1);
    props.texture = textures->GetTexture(1);
    props.i44 = 7;
    props.colour = cBGRA(255, 255, 255, 0);
    props.angle = 0.0f;
    props.flags = 0;
    m_overlays[0] = gOverlayManager.GetOverlay(props);
    m_overlays[0]->SetVisibility(0);
    m_overlays[0]->SetLayer(2);

    props.corner[0] = manager->GetHUDPosition(2);
    props.corner[1] = props.corner[0];
    props.corner[1] += manager->GetHUDPosition(3);
    props.texture = textures->GetTexture(3);
    props.i44 = 7;
    props.colour = cBGRA(255, 255, 255, 0);
    props.angle = 0.0f;
    props.flags = 0;
    m_overlays[1] = gOverlayManager.GetOverlay(props);
    m_overlays[1]->SetVisibility(0);
    m_overlays[1]->SetLayer(2);

    props.corner[0] = manager->GetHUDPosition(4);
    props.corner[1] = props.corner[0];
    props.corner[1] += manager->GetHUDPosition(5);
    props.texture = textures->GetTexture(5);
    props.i44 = 7;
    props.colour = cBGRA(255, 255, 255, 0);
    props.angle = 0.0f;
    props.flags = 0;
    m_overlays[2] = gOverlayManager.GetOverlay(props);
    m_overlays[2]->SetVisibility(0);
    m_overlays[2]->SetLayer(2);

    sPoint size = manager->GetHUDPosition(7);
    size.x *= 0.2f;
    props.corner[0] = manager->GetHUDPosition(6);
    props.corner[1] = props.corner[0];
    props.corner[1] += size;
    props.texture = textures->GetTexture(21);
    props.i44 = 7;
    props.colour = cBGRA(255, 255, 255, 0);
    props.angle = 0.0f;
    props.flags = 0;
    for (int i = 0; i < 6; i++) {
        m_overlays[3 + i] = gOverlayManager.GetOverlay(props);
        m_overlays[3 + i]->SetVisibility(0);
        m_overlays[3 + i]->SetLayer(2);
        props.corner[0].x += size.x;
        props.corner[1].x += size.x;
    }

    m_shownSpeed = 0;
    m_speedHold = 1.0f;
    sPoint digitSize = manager->GetHUDPosition(0x13);
    digitSize.x *= 1.0f / 3.0f;
    props.corner[0] = manager->GetHUDPosition(0x12);
    props.corner[1] = props.corner[0];
    props.corner[1] += digitSize;
    props.texture = textures->GetTexture(30);
    for (int i = 0; i < 3; i++) {
        m_overlays[10 + i] = gOverlayManager.GetOverlay(props);
        m_overlays[10 + i]->SetVisibility(0);
        m_overlays[10 + i]->SetLayer(1);
        props.corner[0].x += digitSize.x;
        props.corner[1].x += digitSize.x;
    }

    if (gpRaceData->m_storyActive) {
        props.corner[0] = manager->GetHUDPosition(8);
        props.corner[1] = props.corner[0];
        props.corner[1] += manager->GetHUDPosition(9);
        props.texture = textures->GetTexture(6);
        props.i44 = 7;
        props.colour = cBGRA(255, 255, 255, 0);
        props.angle = 0.0f;
        props.flags = 0;
        m_overlays[9] = gOverlayManager.GetOverlay(props);
        m_overlays[9]->SetVisibility(0);
        m_overlays[9]->SetLayer(2);
    }

    if (manager->m_mapMode == 0) {
        props.corner[0] = manager->GetHUDPosition(gpRaceData->m_gameMode == 3 ? 0x3b : 0x14);
        props.corner[1] = props.corner[0];
        props.corner[1] += manager->GetHUDPosition(0x15);
        props.texture = textures->GetTexture(31);
        m_overlays[13] = gOverlayManager.GetOverlay(props);
        m_overlays[13]->SetVisibility(0);
        m_overlays[13]->SetLayer(1);
        if (gpRaceData->m_numRacers >= 10) {        // port: beside it, nearer than its width because of the empty edges of the digits
            const float distance = (props.corner[1].x - props.corner[0].x) * PlaceDigitDistance;
            props.corner[0].x -= distance;
            props.corner[1].x -= distance;
            m_overlays[PLACE_TENS] = gOverlayManager.GetOverlay(props);
            m_overlays[PLACE_TENS]->SetVisibility(0);
            m_overlays[PLACE_TENS]->SetLayer(1);
        }

        props.corner[0] = manager->GetHUDPosition(0xc);
        props.corner[1] = props.corner[0];
        props.corner[1] += manager->GetHUDPosition(0xd);
        props.texture = textures->GetTexture(7);
        props.i44 = 7;
        props.colour = cBGRA(255, 255, 255, 0);
        props.angle = 0.0f;
        props.flags = 1;
        m_overlays[14] = gOverlayManager.GetOverlay(props);
        m_overlays[14]->SetVisibility(0);
        m_overlays[14]->SetLayer(2);
        m_overlays[15] = gOverlayManager.GetOverlay(props);
        m_overlays[15]->SetVisibility(0);
        m_overlays[15]->SetLayer(2);

        props.corner[0] = sPoint(0.0f, 0.0f);
        props.corner[1] = props.corner[0];
        props.corner[1] += manager->GetHUDPosition(0x11);
        props.texture = textures->GetTexture(27);
        props.i44 = 7;
        props.flags = 1;
        m_overlays[16] = gOverlayManager.GetOverlay(props);
        m_overlays[16]->SetVisibility(0);
        m_overlays[16]->SetLayer(2);

        if (gpRaceData->m_gameMode != 3) {
            props.corner[0] = manager->GetHUDPosition(0xe);
            props.corner[1] = props.corner[0];
            props.corner[1] += manager->GetHUDPosition(0xf);
        } else {
            props.corner[0] = manager->GetHUDPosition(0x41);
            props.corner[1] = props.corner[0];
            props.corner[1] += manager->GetHUDPosition(0x42);
        }
        props.colour = cBGRA(255, 255, 255, 0);
        props.texture = textures->GetTexture(28);
        props.i44 = 7;
        props.angle = 0.0f;
        props.flags = 1;
        m_overlays[17] = gOverlayManager.GetOverlay(props);
        m_overlays[17]->SetVisibility(0);
        m_overlays[17]->SetLayer(2);

        props.corner[0] = sPoint(0.0f, 0.0f);
        props.corner[1] = props.corner[0];
        props.corner[1] += manager->GetHUDPosition(0x10);
        props.texture = textures->GetTexture(29);
        props.i44 = 7;
        props.colour = cBGRA(255, 255, 255, 0);
        props.angle = 0.0f;
        props.flags = 1;
        for (int i = 0; i < MOST_RACERS; i++) {
            m_overlays[GetMapPoint(i)] = gOverlayManager.GetOverlay(props);
            m_overlays[GetMapPoint(i)]->SetVisibility(0);
            m_overlays[GetMapPoint(i)]->SetLayer(3);
        }
        props.i44 = 7;
        props.flags = 1;
        for (int i = 0; i < MOST_RACERS; i++) {
            m_overlays[GetCarSign(i)] = gOverlayManager.GetOverlay(props);
            m_overlays[GetCarSign(i)]->SetVisibility(0);
            m_overlays[GetCarSign(i)]->SetLayer(2);
        }
    }

    if (manager->m_mapMode == 1) {
        sOverlayProps mapProps;
        sBonusGameHUDItems items;
        mapProps.corner[0] = manager->GetHUDPosition(0x41);
        mapProps.corner[1] = mapProps.corner[0];
        mapProps.corner[1] += manager->GetHUDPosition(0x42);
        mapProps.flags = 0;
        mapProps.texture.m_uv[0].u = 0.0f;
        mapProps.texture.m_uv[0].v = 1.0f;
        mapProps.texture.m_uv[1].u = 1.0f;
        mapProps.texture.m_uv[1].v = 0.0f;
        int texture = gpRenderer->LoadTexture(BonusMapTexture, 0, -1, 1, 1);
        mapProps.texture.m_handle = texture;
        mapProps.i44 = 7;
        mapProps.colour = cBGRA(255, 255, 255, 0);
        m_overlays[34] = gOverlayManager.GetOverlay(mapProps);
        items.f4 = m_overlays[34];
        m_overlays[34]->SetVisibility(0);
        mapProps.i44 = 0;
        mapProps.colour = cBGRA(0xffffffff);
        for (int i = 35; i < 59; i++) {
            m_overlays[i] = gOverlayManager.GetOverlay(mapProps);
            m_overlays[i]->SetLayer(2);
            m_overlays[i]->SetVisibility(0);
        }
        m_overlays[57]->SetLayer(3);
        items.f0 = &m_overlays[36];
        items.f8 = &m_overlays[41];
        items.fc = m_overlays[57];
        items.f10 = m_overlays[58];
        items.f14 = m_overlays[35];
        items.f18 = m_texts[6];
        items.f1c = texture;
        gTheGameManager.m_bonusGameMgr->SetUpHUD(items);
    }

    cSoundInterface *sound = cSoundInterface::GetSoundSystem(1);
    String24 spinName("Power spin");
    static sFileName SFXFileSpin("Game Data\\sounds\\front end\\Powrspin.vag");   // 0x0056bc98
    static sInitSoundEffect SFXSpin(spinName, SFXFileSpin, m_objName);              // 0x0056bd38
    sound->SfxAddSound(&SFXSpin, this, 0);
    m_sound = sound->SfxGetSound(this, &spinName);
}

// 0x00430ee0. PAL 0x0033b570 selects the ranked racer or the battle-manager position.
void cHUD::UpdateRacePosition()
{
    int mode = RaceData()->m_gameMode;
    if (mode != 5) {
        int place;
        if (mode == 3) {
            cBattleManager *battle = gTheGameManager.m_battleMgr;
            place = battle->GetFightPosition(ownerRacer);
        }
        else
            place = trackedEntity->m_i3c;
        m_overlays[13]->props.texture = gTheGameManager.m_overlayTextureMgr->m_tex[30 + place % 10];   // +0x25c = record 30, the digit 0
        m_overlays[13]->SetVisibility(1);
        if (m_overlays[PLACE_TENS] != 0) {
            m_overlays[PLACE_TENS]->props.texture = gTheGameManager.m_overlayTextureMgr->m_tex[30 + place / 10];
            m_overlays[PLACE_TENS]->SetVisibility(place >= 10);
        }
        int id = this->GetSTNDTHTextID(place);
        m_texts[11]->SetText(id, 8, 0.0f);
    }
}

// cHUDManager::NotifyBonusHasBeenAwarded()  (OG 0x00433130) -- run the per-HUD upgrade re-scan on
// every HUD that is not already ended.
//
// **pc_size DETERMINED THIS TICK: the row carried 0x0 (one of the 61 genuinely unsized). Byte
// accounting gives 0x2d -- 22 instructions to a `ret` at +0x2c, then THREE `nop` padding bytes, and
// the next function begins at +0x30 = 0x00433160, which is ALREADY ROWED as
// cGreenHudArrowThing::InitialiseObject. The boundary is confirmed from both sides.**
//
// **THE BODY IS cHUDManager::ClearAllHUDs (28x) WITH ONE CALLEE CHANGED.** Same +0x58 array, same
// count @+0x60, same `mode != 7` guard, same hoisted index, same shrink-wrapped esi, same re-read of
// the count in the loop condition. Written by copying that function's shape, not by re-deriving it.
void cHUDManager::NotifyBonusHasBeenAwarded()
{
    int i = 0;
    if (m_numHUDs > 0) {
        cHUD **p = m_huds;
        do {
            if ((*p)->m_mode != 7)
                (*p)->SetUpCarUpgrades();
            i++;
            p++;
        } while (i < m_numHUDs);
    }
}

// cHUD::EndHUD()  (OG 0x0042f600, 0x11 = 6 insns; the row's own 21l note records the same body, and
// the size is CONFIRMED by byte accounting -- 6 instructions summing to 0x11, then fifteen `90`s).
// Blank the HUD, then mark it ended.
//
// **THE MODE CONSTANT IS 7, READ FROM THE BYTES (`c7 4658 07000000`) rather than from the masked
// rendering -- and it is the SAME 7 that cHUDManager::ClearAllHUDs tests against to skip HUDs already
// ended (28x). Two functions, one constant, agreeing.**
//
// SHAPES: (1) `this` is saved in a CALLEE-SAVED register across the ClearHUD call (`push esi` /
// `mov esi,ecx` ... `pop esi`), because the store needs it after the call clobbers ecx; (2) the store
// follows the call, not precedes it; (3) one exit.
void cHUD::EndHUD()
{
    ClearHUD();
    m_mode = 7;
}

// Port: the results of a network race need a name and a time for each racer, and m_texts has room for 8 names and 6 times. Retail writes the
// seventh and the eighth time behind it (docs/BUGS.md). The class keeps its size, and only the one HUD of a network race needs more.
enum { NAMES_IN_HUD = 8, TIMES_IN_HUD = 6, MORE_NAMES = MOST_RACERS - NAMES_IN_HUD, MORE_TIMES = MOST_RACERS - TIMES_IN_HUD };
static cTextString *s_moreTexts[MORE_NAMES + MORE_TIMES];

static cTextString *GetMoreText(int i, const cTextString &like)
{
    if (s_moreTexts[i] == 0) {
        sTextStringProps props = like.props;
        s_moreTexts[i] = gOverlayManager.GetTextString(props, -1);
    }
    return s_moreTexts[i];
}

// cHUD::ClearHUD()  (OG 0x00432d90, 0x6e = 44 insns, no padding -- CONFIRMED by byte accounting) --
// blank the 17 text slots @+0x70, hide the 59 overlay slots @+0xb4 (the two arrays are ADJACENT:
// 0x70 + 17*4 == 0xb4), then re-hide the map arrow object @+0x1a0.
//
// SHAPES PINNED FROM --dump-og:
//  (1) TWO DOWN-COUNTING LOOPS (`mov edi,17` / `dec edi` / `jnz`, then 59) each walking a 4-byte
//      cursor, with the entry null-checked so only the CALL is skipped, not the advance.
//  (2) **THE THREE CALLEE-SAVED POPS HAPPEN BEFORE THE TAIL BLOCK** -- the arrow-flag work uses no
//      callee-saved register, so `pop edi/esi/ebx` is emitted the moment the loops finish and all
//      THREE of the tail's exits share ONE bare `ret`.
//  (3) **THE TAIL IS THE SAME BITFIELD IDIOM cHUDManager::SetHUDArrowEnabled USES BELOW**, on the
//      same +0x1a0 object and the same `| 0x2000000`, with the enable flag folded to the constant 1.
//      Copied from that sibling rather than re-derived.
//  (4) **THE OG'S FINAL `or eax,0x2000000` ARM IS DEAD CODE**: `or al,8` immediately precedes
//      `test al,8`, so the branch is always taken and the second store can never run. That is what
//      the sibling's source shape generates once the flag is constant, and rule 18 says a latent
//      quirk in the OG is REPRODUCED, not corrected.
void cHUD::ClearHUD()
{
    for (int i = 0; i < 17; i++)
        if (m_texts[i] != 0)
            m_texts[i]->SetText(-1, 0, 0.0f);
    for (cTextString *text : s_moreTexts) {
        if (text != 0)
            text->SetText(-1, 0, 0.0f);
    }

    for (int j = 0; j < OVERLAYS; j++)
        if (m_overlays[j] != 0)
            m_overlays[j]->SetVisibility(0);

    cObject *obj = m_arrow;
    if (obj != 0)
        obj->m_State.SetSleepingRender(1);
}

// cHUD::SetOverlayCameraType(int)  (OG 0x004302c0, 0x40 bytes; PS2 SetOverlayCameraType__4cHUDFi
// @0x0033a4b0, 88 B) -- stamp the camera-type word onto every widget this HUD owns, so the whole HUD
// renders through the right camera. Walks the SAME two arrays as ClearHUD but in the opposite order:
// first the 59 overlays @+0xb4 (field at cOverlay+0x50), then the 17 text strings @+0x70 (field at
// cTextString+0x238). Both walks null-check the slot, as ClearHUD's do -- the arrays are sparse.
// The loop shape is copied from the byte-matched ClearHUD rather than re-derived.
void cHUD::SetOverlayCameraType(int type)
{
    for (int i = 0; i < OVERLAYS; i++)
        if (m_overlays[i] != 0)
            m_overlays[i]->props.cameraType = type;

    for (int j = 0; j < 17; j++)
        if (m_texts[j] != 0)
            m_texts[j]->props.scalingEnabled = type;   // the same camera-type word; cTextString::Render doubles a scale when != 0
}

// cHUDManager::ClearAllHUDs()  (OG 0x00433090, 0x2d = 22 insns, no padding -- CONFIRMED by byte
// accounting) -- walk the same sub-object array @+0x58 (count @+0x60) FORWARD and end every HUD that is
// not already ended.
//
// **THE GUARD IS SELF-EXPLAINING ONCE THE CALLEE IS KNOWN: 0x0042f600 is cHUD::EndHUD, ALREADY ROWED,
// and its recorded body sets the mode word @+0x58 to 7. So `if (mode != 7) EndHUD();` is exactly
// "skip the ones already ended" -- the constant in the `cmp` and the constant EndHUD writes are the
// same 7, which is what makes the reading certain rather than plausible.**
//
// SHAPES PINNED FROM --dump-og:
//  (1) **THE INDEX IS ZEROED ABOVE THE GUARD** (`xor edi,edi` precedes the count test), so `i` is
//      declared before the `if` -- the 28p hoisted-induction lever. The named FALSIFIER is that
//      declaring `i` inside the block would sink the `xor` below the `cmp`.
//  (2) ESI IS SHRINK-WRAPPED: the count guard's `jle` lands on `pop edi`, NOT `pop esi`, because esi
//      is pushed only inside the loop block -- the 28o unequal-pop-count signature.
//  (3) THE COUNT IS RE-READ at the bottom of every pass, not cached in a register.
//  (4) The cursor walks by 4 with a separate index (28a/28d), exactly as the two sibling loops in
//      this TU already do.
void cHUDManager::ClearAllHUDs()
{
    int i = 0;
    if (m_numHUDs > 0) {
        cHUD **p = m_huds;
        do {
            if ((*p)->m_mode != 7)
                (*p)->EndHUD();
            i++;
            p++;
        } while (i < m_numHUDs);
    }
}

// cHUDManager::ShutDownObject()  (OG 0x00433000, 0x48 bytes; PS2 0x0033e1b0, vtable slot 7) — walk the sub-object
// array @+0x58 (count @+0x60) BACKWARD, shutting each down (vtable slot 7) and scalar-deleting it (slot 0, null-
// checked); release this HUD's texture set (@+0x3d0) through the overlay-texture-manager singleton; run the base.
void cHUDManager::ShutDownObject()
{
    int i = m_numHUDs - 1;
    for (; i >= 0; i--) {
        m_huds[i]->ShutDownObject();   // cObject slot 7 = ShutDownObject (virtual)
        delete m_huds[i];          // virtual dtor: the ??_G slot-0 call, null-guarded
    }
    gTheGameManager.m_overlayTextureMgr->RemoveHUDTextures(m_mapMode);
    cObject::ShutDownObject();            // cObject::ShutDownObject 0x004a2fe0 (real base teardown)
}

// cHUD::ShutDownObject()  (OG 0x0042f3f0, 0xb0 bytes; PS2 0x003391a0, vtable slot 7) — stop the HUD sound (@+0x1fc,
// slot 15), free the 59 overlay elements (@+0xb4..+0x19c, backward, null-checked) and the 17 text strings
// (@+0x70..+0xb0, backward, unconditional), tear down the sub-object @+0x1a0 (slot 7 then slot 0), then base.
void cHUD::ShutDownObject()
{
    cSoundInterface *ss = cSoundInterface::GetSoundSystem(1);
    if (m_sound != 0) {
        ss->SfxRemoveSound(m_sound);
        m_sound = 0;
    }
    for (int i = OVERLAYS - 1; i >= 0; i--)
        if (m_overlays[i] != 0) { m_overlays[i]->Free(); m_overlays[i] = 0; }
    for (cTextString *&text : s_moreTexts) {
        if (text != 0)
            text->Free();
        text = 0;
    }
    for (int j = 16; j >= 0; j--) {
        m_texts[j]->Free();
        m_texts[j] = 0;
    }
    cObject *sub = m_arrow;
    if (sub != 0) {
        sub->ShutDownObject();
        delete m_arrow;
    }
    cObject::ShutDownObject();            // cObject::ShutDownObject 0x004a2fe0 (real base teardown)
}

// cHUD::GetSTNDTHTextID(int)  (OG 0x00432e00, 0x38 bytes; PS2 0x0033ddf0) — map a finishing place to the
// ordinal-suffix string id: 1->0x28 (st), 2->0x29 (nd), 3->0x2a (rd), 4+ ->0x27 (th), else -1. Pure int
// logic (no DX8), body-identical to the PS2 twin. `this` unused.
int cHUD::GetSTNDTHTextID(int place)
{
    int id = -1;
    if (3 < place)
        return 0x27;
    if (place == 3)
        return 0x2a;
    if (place == 2)
        return 0x29;
    if (place == 1)
        id = 0x28;
    return id;
}



// cHUD::~cHUD()  (real destructor, OG 0x0042e060, 0xa bytes) — reset vptr to cHUD's vtable, tail-call the
// core-object base dtor. VC6 keeps it out-of-line so the ??_G thunk below emits a real
// masked-reloc CALL to it (rather than inlining the vtable store).
cHUD::~cHUD()   // 30.11.2026: real dtor -- compiler-emitted vptr restore + base-dtor tail jump
{
}

// cHUDManager::cHUDManager(sInitHUDManager*)  (OG 0x00432e40, 0x3a; PS2 0x0033de40) -- base cObject of
// category 9, take the map mode from the descriptor, start with no HUDs.
cHUDManager::cHUDManager(sInitHUDManager *init)
    : cObject(9, init, 0), m_mapMode(init->mapMode)
{
    for (int i = 0; i < 2; i++)
        m_huds[i] = 0;
}

// cHUDManager::~cHUDManager()  (OG 0x00432eb0, 0x0b bytes) — restore the vtable (0x00530940) @+0 then
// tail-call (jmp) the cObject base dtor 0x004a2ed0. VC6 keeps it out-of-line so the ??_G thunk
// emits a real masked-reloc CALL.
cHUDManager::~cHUDManager()   // 30.11.2026: real dtor (see ~cHUD)
{
}

#include "Textures.h"   // cMatPropBlock / cMaterialProps -- the 0x4c prop block this builds on the stack

// cGreenHudArrowThing::cGreenHudArrowThing(eObjType, sInitGeneralMobile *)  (PC 0x0042f140)
cGreenHudArrowThing::cGreenHudArrowThing(eObjType type, sInitGeneralMobile *init)
    : cGeneralMobileFadable(type, init), m_material(-1), m_cameraRelative(0)
{
}

// cGreenHudArrowThing::InitialiseObject()  (OG 0x00433160, 0x14e bytes; vtable 0x00530830 slot 4;
// PS2 0x0033e490) — run the cGeneralMobile base init, then build a material property record on the stack
// and register it with the renderer, keeping the handle at +0x18c. That handle is exactly what the
// byte-matched sibling ShutDownObject below hands back to cRenderer::UnloadMaterial, which is what pins
// the +0x18c field and this function's purpose.
// The record is four RGBA colour components -- ambient 0, then 2.0, 0.5 and 0.75 across the board --
// followed by the scalar at +0x40 (10.0f), a zero at +0x44 and 7 at +0x48. Straight-line: no branches at
// all, and not one x87 instruction; every float reaches the stack as an integer bit pattern.
// Built on the real cMaterialProps (inline ctor) and sColour temporaries; +0x40 is the float m_unknown40
// (PS2 0x33e490 stores 0x41200000). FLOOR 45.3: VC6 here keeps the ctor's zero in EBX across the base
// call and reuses it for the 0.0f colour, where the OG zeroes with EAX and rebuilds every component
// through the sColour temporary -- no evidenced source shape changes that (int/float literals inert).
void cGreenHudArrowThing::InitialiseObject()
{
    cMaterialProps m;   // its inline ctor (blend mode, +0x54, name[0] = 0) runs before the base init
    cGeneralMobile::InitialiseObject();
    m.props.m_colour0     = sColour(0.0f, 0.0f, 0.0f, 0.0f);
    m.props.m_colour10    = sColour(2.0f, 2.0f, 2.0f, 2.0f);
    m.props.m_colour20    = sColour(0.5f, 0.5f, 0.5f, 0.5f);
    m.props.m_lightColour = sColour(0.75f, 0.75f, 0.75f, 0.75f);
    m.props.m_unknown40   = 10.0f;
    m.props.m_unknown44   = 0;
    m.props.m_blendMode   = 7;
    m_material = gpRenderer->LoadMaterial(&m, 1);
}

// cGreenHudArrowThing::ShutDownObject()  (OG 0x004332b0, 0x1e bytes; slot 7; PS2 0x0033e540) — free the
// arrow's material handle (@+0x18c) via the renderer, then tail into the cGeneralMobile base teardown.
void cGreenHudArrowThing::ShutDownObject()
{
    gpRenderer->UnloadMaterial(m_material);
    cGeneralMobile::ShutDownObject();  // cGeneralMobile::ShutDownObject PC 0x004bcef0 / PS2 0x00303760
}

#include "Camera.h"   // gCurrentCamera: m_eyePos (+0x188) / m_eyeQuat (+0x194)

#include "Secondaries.h"   // gTheGameManager.m_secondaryMgr->m_cheatDetector
#include "LegoCheats.h"    // cLegoCheatDetector::activeCheats (+0x178)
#include <math.h>

// cHUD::CalcScreenPosOfObject(cObject*,sPoint&,float&)  (OG 0x00432c30, 0x159; PS2 0x0033dad0) -- make the
// HUD's camera current, and if the object is on screen and has a body, take it into camera space. Behind or
// level with the eye -> 0. Otherwise project to 0..1 screen coordinates (x mirrored under cheat bit 0x800)
// and return the camera distance.
int cHUD::CalcScreenPosOfObject(cObject *obj, sPoint &pt, float &dist)
{
    m_camera->Use();
    if (obj->IsVisible() == 0 || obj->m_physics == 0)
        return 0;
    Vector rel = *obj->m_physics->GetPosition();
    rel -= *m_camera->GetPosition();
    Matrix inv;
    inv.Transpose(*m_camera->GetRotationMat());
    Vector v = rel;
    v *= inv;
    if (fabs(v.z) < 0.001f)
        return 0;
    float invZ = 1.0f / v.z;
    if (gTheGameManager.m_secondaryMgr->m_cheatDetector->IsCheatActive(eCheatMirrorMode))
        v.x *= -1.0f;
    pt.x = v.x * m_screenScaleX * invZ + 0.5f;
    pt.y = 0.5f - v.y * m_screenScaleY * invZ;
    float distance = rel.GetLengthSquared();
    distance = (float)sqrt(distance);
    dist = distance;
    return 1;
}

#include "RaceControl.h"   // gTheGameManager.m_raceMgr->m_checkPoints

// cHUD::StartHUD(cLegoRacer*)  (OG 0x0042f490, 0x168; PS2 0x00339320) -- attach the HUD to a racer: in a bonus
// game on the race map, find the racer's checkpoint record (none -> do nothing); take the racer's camera and
// its overlay type, point the arrow's fade test at it, reset the speedo, derive the projection scales from the
// camera's fields of view, and in a two-racer game load the record lap.
void cHUD::StartHUD(cLegoRacer *racer)
{
    if (manager->m_mapMode == 0 && gTheGameManager.m_gameMode == 4) {
        cCheckPointSupervisor *checkPoints = gTheGameManager.m_raceMgr->m_checkPoints;
        if (checkPoints == 0)
            return;
        cGeneralMobile *mobile = racer->m_mobile;
        trackedEntity = checkPoints->GetObjectInfo(mobile);
    }
    ownerRacer = racer;
    m_camera = racer->m_camera;
    SetOverlayCameraType(m_camera->m_viewer);
    if (m_arrow)
        m_arrow->ShowInCameraOnly(m_camera);
    m_shownSpeed = 0.0f;
    m_speedHold = 1.0f;
    m_screenScaleX = 0.5f / (float)Tan(m_camera->m_proj1d0 * 0.5f);
    m_screenScaleY = 0.5f / (float)Tan(m_camera->m_proj1d4 * 0.5f);
    m_mode = 0;
    m_stateTime = 0.0f;
    m_rage = ownerRacer->GetRage();
    m_arrowTime = 0;
    m_arrowMode = 0;
    if (RaceData()->m_gameMode == 5) {
        m_bestLap = gpGameData->m_bestTimes.GetBestLapTime(RaceData()->m_world, RaceData()->m_track)->time;
        m_recordTimer = -1.0f;
    }
    WeaponMode = -1;
    m_State.SetSleepingUpdate(0);
}

// cGreenHudArrowThing::Render()  (OG 0x004332d0, 0x126; PS2 0x0033e580) -- draw the arrow when it is
// unstealthed-for-this-camera and on screen. Camera-relative arrows are drawn without the z-test, moved for
// the one Render to the eye plus the camera's forward axis (column 2 of its orientation), then put back.
void cGreenHudArrowThing::Render()
{
    if ((m_stealth != 0 || gCurrentCamera == m_fadeCamera) && IsVisible() == 1) {
        if (m_cameraRelative == 1) {
            SetZTesting(0);
            Vector saved = m_renderObject->m_bbox->m_centre;
            Matrix rot;
            rot = gCurrentCamera->m_eyeQuat;
            Vector forward(rot.m[2], rot.m[5], rot.m[8]);
            Vector eye = gCurrentCamera->m_eyePos;
            eye.x += forward.x;
            eye.y += forward.y;
            eye.z += forward.z;
            m_renderObject->m_bbox->m_centre = eye;
            m_renderObject->Render();
            m_renderObject->m_bbox->m_centre = saved;
        } else {
            SetZTesting(1);
            m_renderObject->Render();
        }
    }
}

// cGreenHudArrowThing::SetZTesting(int)  (OG 0x00433400, 0x80 bytes; PS2 0x0033e6b0) — walk every mesh in the
// arrow's render model (@this+0x48 -> model @+8) and, for each vertex (stride 0x3c), set/clear the z-test flag
// bit 3 (@+6, enabled==0 -> set) and write the object's z value (@+0x18c) into the vertex's z field (@+4).
void cGreenHudArrowThing::SetZTesting(int enabled)
{
    cModel *model = m_renderObject->m_model;
    int count = model->m_detailCount;
    for (int i = 0; i < count; i++) {
        cDetailLevel *dl = &model->m_detailLevels[i];
        cRenderGroup *g = dl->groups;
        for (int n = dl->groupCount; n > 0; n--) {
            g->m_flags.m_noZTest = enabled == 0;
            g->SetMaterial(m_material);
            g++;
        }
    }
}

// cHUDManager::SetHUDArrowEnabled(cLegoRacer*, int)  (OG 0x004330c0, 0x70 bytes; PS2 0x0033e350) — find the
// per-racer HUD entry (m_huds/m_numHUDs, matched on cHUD::ownerRacer), then put its green arrow
// (cHUD::m_arrow) to render-sleep when `enabled` is 0, waking it otherwise. No-op if already in that state.
//
// BYTE-IDENTICAL 06.12.2026 (was a "loop-rotation floor" at 90.3%). Three source facts did it:
//  * the found-arm lives INSIDE the loop and returns (OG falls through to `ret` on loop exit, no re-test);
//  * the flag is a BITFIELD write, cObject::m_State.sleepRender (bit 3): the OG's `sete/and 1/shl 3/
//    and ~8/or` is the bitfield-insert sequence, and the PS2 twin does the same byte-wide;
//  * the new value is computed BEFORE the flags are read -- the shape of LR2.MAP's address-less inline
//    cObjectControl::SetSleepingRender(int) (Golden Brick.cpp), whose argument is evaluated first. The
//    `sleep` local stands for that parameter until the shared cObjectControl type carries the inline
//    (open item objcontrol-sleeprender). A non-zero wake also sets bit 25.
void cHUDManager::SetHUDArrowEnabled(cLegoRacer *racer, int enabled)
{
    for (int i = 0; i < m_numHUDs; i++) {
        if (m_huds[i]->ownerRacer == racer) {
            cObject *obj = m_huds[i]->m_arrow;
            if (obj == 0)
                return;
            obj->m_State.SetSleepingRender(enabled == 0);
            return;
        }
    }
}

#include "StoryControl.h"   // cGoldenBrickAwards (embedded in cStoryManager @+0x1df4) + g_storyMgr
#include "String24.h"       // the 24-byte scratch buffer the counter is formatted into

// Named constants of this file: retail keeps each at an address of its own, plain numbers are shared. Names [inferred].
static const float g_3pt82999992_53075c = 3.83f;   // 0x0053075c


// cHUD::UpdateGoldenBrick()  (OG 0x004321f0, 0x6f bytes; PS2 UpdateGoldenBrick__4cHUDFv 0x33cd70)
// -- refresh the golden-brick counter text as "collected/total". Does nothing outside a live session
// (gpRaceData+4 null).
//
// NAME CORROBORATED BY CALLEES rather than by the body: 0x00410cb0 is the byte-matched
// cGoldenBrickAwards::GetNumGoldenBricks and 0x004b3b70 is the byte-matched cTextString::SetText.
//
// THE AWARDS OBJECT IS COPIED BY VALUE. The OG loads the two dwords at g_storyMgr+0x1df4/+0x1df8 into a
// local 8-byte temp and calls GetNumGoldenBricks on THAT (`lea ecx,[esp+8]`), not on the manager's copy --
// cGoldenBrickAwards is a value class, so the copy must stay in the source or the two loads disappear.
// The total is the literal 0x23 (35).
void cHUD::UpdateGoldenBrick()
{
    if (RaceData()->m_storyActive == 0)
        return;

    cGoldenBrickAwards awards = gTheGameManager.m_storyMgr->m_current.m_goldenBricks;
    int n = awards.GetNumGoldenBricks();

    String24 buf;
    snprintf(buf.d, std::size(buf.d), "%d/%d", n, 0x23);
    m_texts[16]->SetText((const unsigned char *)buf.d, 0xc, 0.0f);
}

// cHUD::SetUpCarUpgrades()  (OG 0x00430090, 0x22e bytes; PS2 SetUpCarUpgrades__4cHUDFv @0x0033a190,
// 788 B) -- (re)build the three car-upgrade readouts: per upgrade type, a bonus-count text widget
// (slots +0x74/+0x78/+0x7c) and an icon overlay (slots +0xb4/+0xb8/+0xbc). Called from SetUpHUD
// 0x0042f620 while the HUD is built, and from cHUDManager::NotifyBonusHasBeenAwarded 0x00433130 when
// a bonus lands -- the two moments the readout can go stale.
//
// SHAPES: (1) cCarUpgradeAwards is a VALUE class, so the copy out of g_storyMgr+0x1dfc must stay in
// the source or the `lea ecx,<local>` receivers collapse into direct loads -- the same rule
// UpdateGoldenBrick above records for cGoldenBrickAwards. (2) BOTH 3-iteration loops dispatch on the
// index with a SWITCH, not arithmetic: the OG emits `dec eax / jz` chains, and in the second loop the
// texture index (0/2/4, plus a conditional +1) is not an affine function of the slot index anyway.
// (3) The icon copy is a 20-byte struct assignment (`rep movsd` with ecx=5) out of the overlay-texture
// manager's table at +4, indexed by texture number -- the same sHudPosIcon idiom UpdateRacePosition
// uses against the +0x25c table.
void cHUD::SetUpCarUpgrades()
{
    if (RaceData()->m_storyActive != 0) {
        cCarUpgradeAwards awards = gTheGameManager.m_storyMgr->m_current.m_carUpgrades;
        cFont *font = (cFont *)gTheGameManager.m_fontMgr->m_fonts[3];

        m_texts[1]->SetFont(*font);
        m_texts[2]->SetFont(*font);
        m_texts[3]->SetFont(*font);
        m_texts[1]->SetLayer(4);
        m_texts[2]->SetLayer(4);
        m_texts[3]->SetLayer(4);

        char buf[16];
        int i = 0;
        do {
            int slot, type;
            switch (i) {
            case 1:  slot = 2; type = 1; break;
            case 2:  slot = 3; type = 2; break;
            default: slot = 1; type = 0; break;
            }
            snprintf(buf, std::size(buf), "%d", awards.GetNumCarBonuses(type));
            m_texts[slot]->SetText((const unsigned char *)buf, 4, 0.0f);
            i++;
        } while (i < 3);

        cHUDManager *m;
        sPoint p;
        sPoint *q;

        m = this->manager;
        p = *m->hudPositions.GetHUDPosition(0);
        m = this->manager;
        q = m->hudPositions.GetHUDPosition(0x29);
        p.x += q->x;
        p.y += q->y;
        m_texts[1]->SetPosition(p, -1);

        m = this->manager;
        p = *m->hudPositions.GetHUDPosition(2);
        m = this->manager;
        q = m->hudPositions.GetHUDPosition(0x2a);
        p.x += q->x;
        p.y += q->y;
        m_texts[2]->SetPosition(p, -1);

        m = this->manager;
        p = *m->hudPositions.GetHUDPosition(4);
        m = this->manager;
        q = m->hudPositions.GetHUDPosition(0x2b);
        p.x += q->x;
        p.y += q->y;
        m_texts[3]->SetPosition(p, -1);

        int j = 0;
        do {
            int idx, tex, type;
            switch (j) {
            case 1:  idx = 1; tex = 2; type = idx; break;
            case 2:  idx = 2; tex = 4; type = idx; break;
            default: tex = 0; idx = 0; type = 0; break;
            }
            if (awards.HasCarUpgrade(type) == 0)
                tex++;
            m_overlays[idx]->props.texture = gTheGameManager.m_overlayTextureMgr->m_tex[tex];
            m_overlays[idx]->SetVisibility(1);
            j++;
        } while (j < 3);
    }
}

// cHUD::UpdateRaceTimes()  (OG 0x00430ad0, 0xad bytes; PS2 UpdateRaceTimes__4cHUDFv 0x33b040)
// -- refresh the three race-time readouts (race time, current lap, and best lap) from the lap timer
// reached through this->+0x68 -> +0x40.
//
// NAME CORROBORATED BY CALLEES, all independently byte-matched: cTimerText::cTimerText 0x004c1650,
// cTimerText::ConvertTimeToText 0x004c16a0, cHUDPositions::GetHUDPosition 0x0042dd40 and
// cTextString::SetText 0x004b3b70.
//
// TWO ORDERING FACTS, both taken from the OG rather than tidied:
//   * The if/else chain tests i==1 FIRST, then i==2, with i==0 as the trailing else -- that is the
//     emitted-block order, so it is written that way here.
//   * The destination text slot is a LITERAL PER BRANCH (5, 7, 9), not an expression: the OG does
//     `mov esi,5` / `mov esi,7` / `mov esi,9` inside each arm and indexes [this + esi*4 + 0x70].
//     Writing it as 5 + 2*i would compute where the OG loads a constant.
void cHUD::UpdateRaceTimes()
{
    cLapTimer *lap = trackedEntity->m_timer;

    cTimerText tt(0.0f, 0x3a);   // ':' separator
    manager->hudPositions.GetHUDPosition(0x1e);

    int i = 0;
    do {
        // A SWITCH, not an if/else chain: the OG dispatches with `mov eax,ebx; dec eax; jz ...`, the
        // documented decrement-and-test signature MSVC emits for a switch over small consecutive values.
        // An if/else chain emits `cmp ebx,1` instead and diverges from instruction 17 onward.
        float v;
        int slot;
        switch (i) {
        case 1:
            v = lap->m_lapTime.fraction + lap->m_lapTime.whole;
            slot = 7;
            break;
        case 2:
            // `slot = 9` is assigned in BOTH arms on purpose: the OG emits `mov esi,9` twice, once per
            // path. Hoisting it above the if emits it once and loses an instruction.
            if (lap->m_numBest == 0) {
                v = 0.0f;
                slot = 9;
            } else {
                slot = 9;
                v = *lap->m_bestTimes;
            }
            break;
        default:
            v = lap->m_raceTime.fraction + lap->m_raceTime.whole;
            slot = 5;
            break;
        }
        tt.ConvertTimeToText(v);
        m_texts[slot]->SetText((const unsigned char *)&tt, 0xc, 0.0f);
        i++;
    } while (i < 3);
}

// The object the bonus countdown is read out of. A CONFLICT IS RECORDED HERE RATHER THAN RESOLVED:
// src/car/LegoCar.cpp declares this SAME address as `cGravitySource *g_gravitySource5544b4` and vcalls its
// slot 29 (GetGravityScale); this TU only ever reads its +0x64 as a float. Both readings are consumer-local
// inferences and LR2.MAP carries no data symbol for the address, so nothing here commits to either -- it is
// declared as a neutral byte pointer, which is all the offset this function uses actually needs.
// g_bonusTimerObj5544b4: storage is a cGameManager member -- reached as gTheGameManager.<member> (split-variable fix 2026-12-04)

// cHUD::UpdateBonusTimer()  (OG 0x00430b80, 0x62 bytes; PS2 UpdateBonusTimer__4cHUDFv 0x33b150)
// -- refresh the bonus-game countdown: format the timer held at (0x005544b4)->+0x64 through a cTimerText,
// push it into the text widget at this+0x84, then re-apply that widget's scale from the HUD layout table
// (position type 0x3e).
//
// NAME CORROBORATED BY CALLEES, all independently byte-matched: cTimerText::cTimerText 0x004c1650,
// cTimerText::ConvertTimeToText 0x004c16a0, cTextString::SetText 0x004b3b70, cHUDPositions::GetHUDPosition
// 0x0042dd40 and cTextString::SetScale 0x004b3e50.
//
// This is the function whose PS2 twin pinned the cHUDPositions chain that include/Hud.h documents: the
// manager comes from this->manager (+0x60) and the layout table is ITS +0x64, which is why the OG reads
// `mov eax,[esi+0x60] / lea ecx,[eax+0x64]` rather than touching the g_hudManager global.
//
// The text-widget pointer at this+0x84 is RE-READ for the SetScale call -- the OG reloads `[esi+0x84]`
// after GetHUDPosition returns, so it is not cached in a local.
void cHUD::UpdateBonusTimer()
{
    cTimerText tt(0.0f, 0x3a);   // ':' separator
    float t = gTheGameManager.m_bonusGameMgr->f64;
    tt.ConvertTimeToText(t);
    m_texts[5]->SetText((const unsigned char *)&tt, 4, 0.0f);
    cHUDManager *m = this->manager;
    float scale = m->hudPositions.GetHUDPosition(0x3e)->x;
    m_texts[5]->SetScale(scale);
}

// The static scratch buffer the lap counter is formatted into (OG 0x0056bd24). Not a stack local: the OG
// writes through a pointer initialised straight from this address.

// cHUD::UpdateLap()  (OG 0x004309c0, 0x10c bytes; PS2 UpdateLap__4cHUDFv 0x33aec0)
// -- rebuild the lap-counter text and return the current lap. Normally "cur/total"; in the record-attack
// sub-state (*(int*)(gpRaceData+8) == 5, the same test SetRecordText uses) only the current lap is shown.
//
// HAND-ROLLED FORMATTER, no sprintf: each number is reduced to at most three digits, then emitted
// right-to-left with leading-zero suppression so the final digit always prints.
// `v % 10` and `v / 10` are written as SEPARATE expressions on purpose -- the OG computes the remainder
// with `mov ecx,10; cdq; idiv ecx` and then RECOMPUTES the quotient with the magic multiply 0x66666667,
// because loading that constant clobbers the idiv result. Folding them into one divmod loses an
// instruction group.
// PS2 0x33aec0 shape (buffer, lap, count; aggregate-initialised digits[3]; counted for-loop with a break).
// The slash and the choice of the number are two separate tests of i: VC6 joins them, which leaves `v = lap` behind
// the function's end (0x00430ac3).
int cHUD::UpdateLap()
{
    static char lapText[16];   // 0x0056bd24
    char *p = lapText;
    int lap = trackedEntity->m_lap;
    int n = 2;
    if (RaceData()->m_gameMode == 5)
        n = 1;

    // PRE-TESTED loop, not `if (n) do {...} while`: the OG guards with `cmp eax,ebx; jle`, a SIGNED
    // greater-than-zero test, and re-tests before the body.
    for (int i = 0; i < n; i++) {
        {
            int v;
            if (i != 0)
                *p++ = '/';
            if (i == 0)
                v = lap;
            else
                v = RaceData()->m_numLaps;

            int digits[3] = { 0, 0, 0 };

            int *q = digits;
            for (int k = 0; k < 3; k++, q++) {
                *q = v % 10;
                v = v / 10;
                if (v == 0)
                    break;
            }

            // The OG starts AT digits[2] and decrements the pointer at the END of the body
            // (`lea eax,[esp+0x28]` ... `sub eax,4` after the test), not one-past with a pre-decrement.
            int emitted = 0;
            int c = 2;
            int *r = &digits[2];
            do {
                if (*r != 0 || emitted != 0 || c == 0) {
                    emitted = 1;
                    *p++ = (char)(*r + '0');
                }
                c--;
                r--;
            } while (c >= 0);

        }
    }

    *p = 0;
    m_texts[10]->SetText((const unsigned char *)lapText, 0xc, 0.0f);
    return lap;
}

// The "new record" banner's on-screen dwell time (OG float @0x0053075c).

// cHUD::UpdateRecordLapDisplay(float)  (OG 0x00430bf0, 0x125 bytes; PS2 0x33b1d0)
// -- only active in the record-attack sub-state (gpRaceData+8 == 5, the same test SetRecordText uses).
// While the banner timer at +0x1c4 is non-negative it counts down by dt and, on expiry, blanks the banner
// text (+0xa8) and rebuilds the record widgets. While it is negative the racer's lap state is polled
// instead: once both flags 4 and 8 are set on the lap object, a lap time better than the stored best at
// +0x1c0 (or any time at all, when +0x1c0 is still negative) becomes the new best and raises the banner.
//
// NAME CORROBORATED BY CALLEES, all rowed: cTextString::SetFont/SetLayer/SetScale/SetPosition/SetText,
// cHUDPositions::GetHUDPosition and cHUD::SetRecordText 0x00430d20.
void cHUD::UpdateRecordLapDisplay(float dt)
{
    if (RaceData()->m_gameMode == 5) {
        // ARM ORDER IS LOAD-BEARING: the OG FALLS THROUGH into the new-record check and emits the
        // countdown block LAST. Writing the countdown as the `if` arm emits it first and misplaces the
        // whole block (75.0% skeleton with 16 instructions transposed).
        if (m_recordTimer < 0.0f) {
            cCheckPointObjectInfo *lapObj = ownerRacer->m_checkPointInfo;
            unsigned int flags = (unsigned int)lapObj->m_flags;
            if ((flags & 4) != 0 && (flags & 8) != 0) {
                float lapTime = lapObj->m_timer->m_lastLap;
                if (m_bestLap < 0.0f ||
                    lapTime < m_bestLap) {
                    m_bestLap = lapTime;
                    m_recordTimer = g_3pt82999992_53075c;

                    // The banner widget is cached in a register across all five calls in the OG.
                    cTextString *ts = m_texts[14];
                    ts->SetFont(*(cFont *)gTheGameManager.m_fontMgr->m_fonts[3]);
                    ts->SetLayer(4);
                    // Manager through a NAMED LOCAL, as SetRecordText does: the OG loads it into a
                    // register and `lea`s the +0x64 table offset (`mov eax,[esi+96]; lea ecx,[eax+100]`),
                    // where the inline chain emits `mov ecx,[esi+96]; add ecx,100`.
                    cHUDManager *m = this->manager;
                    ts->SetScale(m->hudPositions.GetHUDPosition(0x26)->x);
                    ts->SetText(0x140, 0x49, 0.0f);
                    m = this->manager;
                    ts->SetPosition(*m->hudPositions.GetHUDPosition(0x25), -1);
                }
            }
        } else {
            float t = m_recordTimer - dt;
            m_recordTimer = t;
            if (t < 0.0f) {
                m_texts[14]->SetText(-1, 0, 0.0f);
                SetRecordText();
            }
        }
    }
}

#include "MobilePhysics.h"   // cMobilePhysics::DeltaTime

// The 0x14-byte texture block a speedo digit overlay carries at +0x30. It MUST be a single POD type: the
// OG copies it with `mov ecx,5; rep movsd`, i.e. one whole-struct assignment. Writing the five dwords in a
// hand-rolled loop emits five explicit moves and cannot match.
// (sSpeedoDigitUV retired 03.12.2026: see sOverlayTexture.)

// cHUD::UpdateSpeedo()  (OG 0x00430f60, 0x135 bytes; PS2 UpdateSpeedo__4cHUDFv 0x33b650)
// -- refresh the three speedometer digit overlays from the racer's speed.
// The reading is the velocity magnitude off the physics object at [[this+0x64]+0x1e8], scaled. It is not
// applied immediately: while it differs from the displayed value at +0x1f4 a timer at +0x1f8 accumulates,
// and only once that passes the threshold does the display latch (a hysteresis that stops the digits
// flickering). The digits are then rendered least-significant first, walking the overlay pointer array
// DOWNWARD from this+0xe4.
void cHUD::UpdateSpeedo()
{
    float speed = ownerRacer->m_mobile->m_vel.GetLength() * MPS_TO_MPH;

    if (speed < m_shownSpeed)
        m_speedHold += cMobilePhysics::DeltaTime;
    else if (speed > m_shownSpeed)
        m_speedHold += cMobilePhysics::DeltaTime;
    else
        m_speedHold = 0.0f;

    if (m_speedHold > 0.15f) {
        m_speedHold = 0.0f;
        m_shownSpeed = speed;
    }

    int digit;
    if (ownerRacer->m_cameraMode < 4)
        digit = FloatToInt(m_shownSpeed);
    else
        digit = 0;

    cOverlayTextureManager *textures = gTheGameManager.m_overlayTextureMgr;
    for (int i = 2; i >= 0; i--) {
        m_overlays[10 + i]->props.texture = textures->m_tex[30 + digit % 10];
        m_overlays[10 + i]->SetVisibility(1);
        if (i <= 0)
            break;
        digit /= 10;
    }
}

#include "WeaponsManager.h"   // cWeaponsManager::DoesRacerHaveAWeapon 0x00490130 + g_weaponsManager @0x005544a4
#include "LegoWeapon.h"       // cLegoWeapon + PRIMARY-vtable slot-25 GetWeaponTarget (0x005334ec +0x64)
                              //   HOISTED above the placement new below: LegoWeapon.h reaches
                              //   CollisionSystem.h:119, which defines the SAME inline, and two bodies for
                              //   one function in one TU is C2084. Same signature, same body -- no behavior
                              //   change for the InitialiseObject placement new that follows.

#if !defined(LR2_COLLISIONSYSTEM_H)
#include <new>
#endif

// The .data buffer at 0x00553888 -- the engine's DEFAULT / "no object named" sentinel (established at tick
// 13t by cSteamPoint::InitialiseObject, which COMPARES against it). Passed here as the descriptor's owner,
// meaning "no owner".

// cHUDManager::InitialiseObject()  (OG 0x00432ec0, 0x13e bytes; PS2 0x33df60, vtable slot 4) -- base init;
// initialise the embedded cHUDPositions table at +0x64; load the HUD texture set for mode +0x3d0, and when
// that mode is 0 derive the map transform; then build ONE cHUD per screen (2 in split-screen, else 1) into
// the +0x58 array, naming each "HUD <i>", running its own InitialiseObject and flagging it 0x400000.
//
// SIZE 0x13e RE-DERIVED AND CONFIRMED CORRECT: `ret` at 0x00432ffd, two `90` bytes, next function
// cHUDManager::ShutDownObject at the 16-byte-aligned 0x00433000.
//
// THE FRAME PREDICTED THE DESCRIPTOR BEFORE THE ORACLE CONFIRMED IT. `sub esp,0xa0` = 160 =
// 4 (spilled `this`) + 24 + 24 + 0x34 (init) + **0x38** (arg), exactly, with no slack -- so the descriptor
// handed to cHUD is 0x38, one dword longer than an sInitCObject, and the `rep movsd` copies only 0xd dwords
// into it before that dword is stored separately. LR2.MAP then names it: `__ct__4cHUDFP8sInitHUD`. The extra
// member is the manager back-pointer that becomes cHUD::manager @+0x60. Second instance of the derived-
// descriptor shape after sInitLapTimer (13s).
//
// `buf` IS DECLARED INSIDE THE LOOP, deliberately: it lands on the first String24 temporary's dead slot
// (+0x14) and the loop's String24 lands on the second (+0x2c), which is what keeps the frame at 160 with no
// separate buffer slot. That is the 13r arrangement -- and the exact opposite of 13s, where hoisting `buf`
// out was required. Scope placement is a lever in both directions; the frame arithmetic decides which way.
//
// PER-CALL-SITE CHOICES, all read off the listing: the base init runs FIRST and unconditionally (no
// 0x800000 guard anywhere in this one); the slot-4 vcall goes through the pointer the ctor just returned;
// but the flag set RELOADS from the array slot and MATERIALISES the address (`mov eax,[ebp]; add eax,8`),
// so it needs a named pointer local -- the 13q form, not 13s's folded one. The loop bound is re-read from
// the spilled `this` every iteration.
void cHUDManager::InitialiseObject()
{
    cObject::InitialiseObject();          // cObject::InitialiseObject 0x004a2f10
    hudPositions.InitialiseHUDPositions();          // 0x0042d9c0 on the embedded table at +0x64
    gTheGameManager.m_overlayTextureMgr->LoadHUDTextures(m_mapMode);
    if (m_mapMode == 0)
        CalcMapParameters();                        // 0x0042d270

    sInitCObject init(6, String24("NoName"), String24(""));
    sInitHUD arg(init, this);

    if (RaceData()->m_mode == 1)
        m_numHUDs = 2;
    else
        m_numHUDs = 1;

    for (int i = 0; i < m_numHUDs; i++) {
        char buf[20];
        snprintf(buf, std::size(buf), "HUD %d", i);
        arg.name = String24(buf);
        m_huds[i] = new cHUD(&arg);
        m_huds[i]->InitialiseObject();                              // cObject slot 4 = InitialiseObject (virtual)
        m_huds[i]->m_State.SetFlag22(1);
    }
}

// cHUDManager::StartHUDOfMode7(cLegoRacer*)  (OG 0x00433050, 0x36) -- scan the HUD array (@+0x58, count
// @+0x60) for the entry whose mode word @+0x58 is 7 and call cHUD::StartHUD(racer) on it. No-op if the
// count is zero or no entry matches. **NAME IS A PLACEHOLDER** -- see Hud.h; only StartHUD is attested.
//
// TWO EPILOGUES, both `pop esi; pop ebx; ret 4`: the plain indexed `for` with an early `return` on the
// match produces exactly that (byte-identical 07.12.2026; the earlier goto/if-guard spelling floored at 73.9).
void cHUDManager::StartHUDOfMode7(cLegoRacer *racer)
{
    for (int i = 0; i < m_numHUDs; i++) {
        if (m_huds[i]->m_mode == 7) {
            m_huds[i]->StartHUD(racer);
            return;
        }
    }
}

// cHUD::UpdateTarget()  (OG 0x00432ae0, 0x147 bytes; PS2 UpdateTarget__4cHUDFv @0x33d930 -- LR2.MAP:4876
// symbol row + LR2.MAP:18622 .text row, size 0x198, owner hud.cpp) -- retarget the weapon-lock readout.
//
// Clear the target text first, unconditionally: the +0xac text widget gets SetText(-1,0,0.0f) BEFORE the
// weapon is even tested, so the clear is a statement ahead of the guard, not part of the else path.
// Then ask the weapons singleton for the racer's weapon; the answer is the RECEIVER of the virtual, not a
// racer -- `ff 52 64` @0x00432b26 reads [receiver+0x00], so it is the PRIMARY table 0x005334ec and
// 0x64/4 = slot 25 = cLegoWeapon::GetWeaponTarget(cLegoRacer*&) (LR2.MAP:3384; the base answer
// 0x00403900 is `xor eax,eax / ret 4`, arity-checked). The racer pointer is the callee's OUT param.
// The lock is then projected: CalcScreenPosOfObject(target->[0x1e8], sPoint&, float&) -- three stack args,
// both epilogues `ret 0xc` @0x00432d7c/0x00432d86 -- and on success the +0xf4 OVERLAY (SetPosition +
// SetVisibility receiver, NOT a text widget) is moved onto it and made visible.
// The ordinal block only runs for a real finishing place: target->[0x120]->[0x3c] is range-tested 1..8
// INCLUSIVE with two separate jumps (`83 fe 01 jl` / `83 fe 08 jg` @0x00432b6f/75), and an out-of-range
// place still leaves the overlay VISIBLE -- so `visible = 1` is set BEFORE the test, not inside it.
// Register facts the source has to respect (all measured, all live across calls):
//   * [this+0xf4] is loaded BEFORE the DoesRacerHaveAWeapon push (@0x00432afb) and SPILLED -- EBX is
//     re-used for the GetSTNDTHTextID result @0x00432ba2 -- then RELOADED at 0x00432c13 for the tail.
//   * [this+0xac] is loaded TWICE: once for the first SetText (@0x00432b0b) and once @0x00432b9c, after
//     which every text call reuses it. PS2 keeps one value; PC wins, so the second load must be spelled.
//   * the target pointer is re-read from its slot twice (@0x00432b31, 0x00432b62) -- it is a local whose
//     address escapes to the callee, so MSVC keeps it memory-resident.
//   * the final SetPosition pushes its `-1` BEFORE the GetHUDPosition call @0x00432c06 runs, which only
//     happens if that call is nested inside the argument list rather than staged through a temporary.
// Frame is EXACTLY the locals: cLegoRacer*(4) + cOverlay*(4) + float(4) + sPoint(8) + char[8] = 0x1c, with
// the four saved regs BELOW them, so every [esp+disp] here is literal to the local order.
//
// Two SPELLING facts that are worth their weight: each GetHUDPosition site needs its OWN materialized
// `cHUDManager *` local. Written inline as `this->manager->hudPositions.GetHUDPosition(t)`, MSVC 6 puts the
// manager in ECX and folds the +0x64 into `add ecx,64`, destroying the base; with a named local it emits the
// OG's `mov reg,[edi+60] / lea ecx,[reg+64]` instead. Two separate locals (not one) because the OG RELOADS
// [this+0x60] at both sites (0x00432b98 and 0x00432c13) -- one local shared across the calls would be kept in
// a callee-saved register and load only once.
// Likewise the projected object must be hoisted into its own local: inline, EAX takes the `mov [esp+10]`
// target reload and the [target+0x1e8] load sinks BELOW the `lea` for &pt; as a separate local, EAX is
// reserved for the arg-1 result, so the target temp lands in ECX and dies, forcing the load BETWEEN the
// `push &dist` and the `lea &pt` exactly as the OG has it at 0x00432b35.
void cHUD::UpdateTarget()
{
    cLegoRacer *target;
    cOverlay *overlay = m_overlays[16];
    float dist;
    sPoint pt;
    char buf[8];
    int visible = 0;

    cLegoWeapon *weapon = gTheGameManager.m_weaponsMgr->DoesRacerHaveAWeapon((cLegoRacer *)this->ownerRacer);
    m_texts[15]->SetText(-1, 0, 0.0f);
    if (weapon != 0) {
        if (weapon->GetWeaponTarget(target) != 0) {
            cObject *obj = target->m_mobile;
            if (CalcScreenPosOfObject(obj, pt, dist) != 0) {
                overlay->SetPosition(pt);
                visible = 1;
            }
            // A MISS HERE DOES NOT SKIP THE ORDINAL BLOCK: the jz at 0x00432b4f is a TWO-BYTE short
            // branch to 0x00432b62, which is the `mov eax,[esp+0x10]` that starts the place load -- three
            // instructions ahead, not the tail. So the projection only gates the overlay move and the
            // visibility flag; the ordinal readout runs on the target regardless. Nesting the place block
            // inside this test (the obvious reading) makes that branch a 6-byte near jump to the tail and
            // costs one instruction of the frame's worth of layout.
            int place = target->m_checkPointInfo->m_i3c;   // the racer's race position (1..8)
            if (place >= 1 && place <= MOST_RACERS) {
                snprintf(buf, std::size(buf), ": %d", place);
                int id = GetSTNDTHTextID(place);
                cTextString *txt = m_texts[15];
                cFont *font = (cFont *)gTheGameManager.m_fontMgr->m_fonts[3];
                txt->SetFont(*font);
                txt->SetLayer(4);
                cHUDManager *hudManager = this->manager;
                txt->SetScale(hudManager->hudPositions.GetHUDPosition(0x30)->x);
                txt->SetText(0x347, 8, 0.0f);
                txt->CatText((const unsigned char *)buf, 0);
                txt->CatText(id, 0);
                cHUDManager *mgr2 = this->manager;
                txt->SetPosition(*mgr2->hudPositions.GetHUDPosition(0x2f), -1);
            }
        }
    }
    overlay->SetVisibility(visible);
}

const float WeaponIconFirstInterval = 0.1f;   // 0x00530760  [inferred]
const float WeaponIconLastInterval = 0.3f;    // 0x00530764  [inferred]
const float WeaponIconSpinAlpha = 0.7f;       // 0x00530768  [inferred]
const float WeaponIconMinTime = 0.3f;         // 0x0053076c  [inferred]
const float WeaponIconFlashAlpha = 0.7f;      // 0x00530770  [inferred]
const float WeaponIconFlashScale = 1.1f;      // 0x00530774  [inferred]

// cHUD::CalcCountDownTimeForWeapon(cLegoWeapon*)  (OG 0x00432260, 0x33) -- a sixth of the weapon's effect time,
// which counts as WeaponIconMinTime at least.
float cHUD::CalcCountDownTimeForWeapon(cLegoWeapon *weapon)
{
    float time = 0.0f;
    if (weapon != 0)
        time = weapon->GetTotalWeaponEffectTime();
    if (time < WeaponIconMinTime)
        time = WeaponIconMinTime;
    return time * (1.0f / 6.0f);
}

// cHUD::CalcPulseTimeForWeapon(cLegoWeapon*)  (OG 0x004322a0, 0x69) -- half of one flash: the flash length
// closest to twice WeaponIconMinTime that fits a whole number of times into the icon time.
float cHUD::CalcPulseTimeForWeapon(cLegoWeapon *weapon)
{
    float flash = WeaponIconMinTime + WeaponIconMinTime;
    float time = CalcCountDownTimeForWeapon(weapon);
    float count = (float)FloatToInt(1.0f / flash * time);
    if (count < 1e-05f)
        return 0.0f;
    return ((time - count * flash) / count + flash) * 0.5f;
}

#include "Random.h"   // cRandomWrapper::GetRandomWrapper 0x004b99b0

// cHUD::UpdateWeaponIcon(float)  (OG 0x00432310, 0x59b bytes + jump tables; PS2 0x0033ce00) -- draw the icon of the
// racer's weapon with two overlays that fade into each other: a random run of icons while the weapon is drawn, the
// weapon itself, blocks that vanish one after the other while it runs out, then the empty icon again.
void cHUD::UpdateWeaponIcon(float dt)
{
    if (gpRaceData->m_gameMode == 5)
        return;

    cWeaponsManager *weapons = gTheGameManager.m_weaponsMgr;
    cLegoWeapon *weapon = weapons->DoesRacerHaveAWeapon(ownerRacer);
    int kind = 0;
    int phase = -1;
    if (weapon != 0) {
        kind = weapon->m_kind;
        switch (weapon->state) {
        case 2: phase = 0; break;
        case 3: phase = 1; break;
        case 5: phase = 2; break;
        case 4: phase = -1; break;
        }
    }

    int icon = -1;
    int oldIcon = -1;
    float alpha;
    float oldAlpha = 0.0f;
    float scale = 1.0f;
    float oldScale = 1.0f;
    switch (WeaponMode) {
    case 0: {
        if (NumWeaponsCycled > 10) {
            WeaponsCycleChangeTime += dt * 0.1f;
            if (WeaponsCycleChangeTime > WeaponIconLastInterval)
                WeaponsCycleChangeTime = WeaponIconLastInterval;
        }
        int stop = 0;
        if (phase != 0) {
            if (WeaponTimer > WeaponsCycleChangeTime) {
                if (LastWeaponID != kind) {
                    phase = 0;
                    stop = 1;
                }
            } else
                phase = 0;
        }
        if (phase == 0) {
            if (WeaponTimer > WeaponsCycleChangeTime) {
                WeaponTimer = 0.0f;
                NumWeaponsCycled++;
                oldIcon = LastWeaponID + 7;
                oldAlpha = WeaponIconSpinAlpha;
                if (stop) {
                    LastWeaponID = kind;
                } else {
                    int choices = 7;
                    if (LastWeaponID != 0)
                        choices--;
                    int next = ((int)((cRandomWrapper::GetRandomWrapper()->b1.Rand() >> 8) * (unsigned int)choices) >> 24) + 1;
                    if (next >= LastWeaponID && LastWeaponID != 0)
                        next++;
                    LastWeaponID = next;
                }
                icon = LastWeaponID + 7;
                alpha = 0.0f;
                if (m_sound != 0) {
                    m_sound->StopSound();
                    m_sound->StartSound();
                }
            } else {
                float part = WeaponIconSpinAlpha / WeaponsCycleChangeTime * WeaponTimer;
                alpha = part;
                oldAlpha = WeaponIconSpinAlpha - part;
                WeaponTimer += dt;
            }
        } else {
            icon = kind + 7;
            alpha = 1.0f;
            WeaponMode = 1;
            WeaponTimer = 0.0f;
        }
        break;
    }
    case 1:
        if (phase != 1) {
            WeaponMode = 2;
            WeaponTimer = 0.0f;
            WeaponTimerCount = 0;
            WeaponCountDownTimer = 0.0f;
            CountDownTime = CalcCountDownTimeForWeapon(weapon);
            PulseTime = CalcPulseTimeForWeapon(weapon);
            if (PulseTime > 0.0f)
                InvPulseTime = 1.0f / PulseTime;
        }
        alpha = 1.0f;
        break;
    case 2: {
        int flashed = 0;
        if (PulseTime * 2.0f < WeaponTimer) {
            WeaponTimer = 0.0f;
            flashed = 1;
            PulseCount++;
            if (phase != 2) {
                WeaponCountDownTimer = 0.0f;
                CountDownTime = WeaponIconMinTime;
                PulseTime = WeaponIconMinTime;
                InvPulseTime = 1.0f / WeaponIconMinTime;
            }
        }
        if (WeaponCountDownTimer <= 0.0f && WeaponTimerCount <= 6) {
            icon = WeaponTimerCount == 6 ? 7 : WeaponTimerCount + 15;
            oldIcon = WeaponTimerCount == 0 ? LastWeaponID + 7 : WeaponTimerCount + 14;
            WeaponCountDownTimer = CountDownTime;
            WeaponTimerCount++;
            PulseCount = 0;
        }
        float part = InvPulseTime * WeaponTimer * 0.5f;
        float size = part * 2.0f;
        if (size > 1.0f)
            size = 2.0f - size;
        oldScale = scale = (WeaponIconFlashScale - 1.0f) * size + 1.0f;
        if (PulseCount == 0) {
            alpha = WeaponIconFlashAlpha * part;
            oldAlpha = (1.0f - part) * WeaponIconFlashAlpha;
        } else {
            alpha = WeaponIconFlashAlpha;
            oldAlpha = 0.0f;
        }
        WeaponCountDownTimer -= dt;
        WeaponTimer += dt;
        if (WeaponTimerCount > 6 && flashed) {
            WeaponMode = 3;
            WeaponTimer = 0.0f;
            WeaponCountDownTimer = 0.0f;
        }
        break;
    }
    case 3:
        if (WeaponTimer > 0.2f) {
            WeaponMode = -1;
            WeaponTimer = 0.0f;
            alpha = 1.0f;
        } else {
            alpha = (1.0f - WeaponIconFlashAlpha) * (WeaponTimer / 0.2f) + WeaponIconFlashAlpha;
            WeaponTimer += dt;
        }
        break;
    default:
        icon = 7;
        alpha = 1.0f;
        if (phase != -1) {
            WeaponMode = 0;
            WeaponTimer = 100.0f;
            LastWeaponID = 0;
            NumWeaponsCycled = 0;
            WeaponsCycleChangeTime = WeaponIconFirstInterval;
        }
        break;
    }

    if (icon != -1)
        m_overlays[14]->props.texture = gTheGameManager.m_overlayTextureMgr->m_tex[icon];
    if (oldIcon != -1)
        m_overlays[15]->props.texture = gTheGameManager.m_overlayTextureMgr->m_tex[oldIcon];
    m_overlays[14]->SetAlpha((unsigned char)(alpha * 255.0f));
    m_overlays[15]->SetAlpha((unsigned char)(oldAlpha * 255.0f));

    cHUDManager *hudManager = manager;
    sPoint size = *hudManager->hudPositions.GetHUDPosition(13);
    sPoint oldSize = size;
    size *= scale;
    oldSize *= oldScale;
    m_overlays[14]->SetSize(size);
    m_overlays[15]->SetSize(oldSize);
}

#include "NetworkControl.h"   // cNetworkControl::FindPlayerName
#include "NPC.h"
#include "Secondaries.h"

// cHUD::UpdateNetworkRaceResultsText()  (OG 0x004307a0, 0x212 bytes; PS2 0x0033ac20) -- the results of a network
// race: each racer's name and race time, in finishing order.
void cHUD::UpdateNetworkRaceResultsText()
{
    int numRacers = gpRaceData->m_numRacers;
    sPoint namePos;
    sPoint timePos;
    cHUDManager *hudManager = manager;
    sHUDPosition *position = hudManager->hudPositions.GetHUDPosition(0x35);
    namePos.x = position->x;
    namePos.y = position->y;
    hudManager = manager;
    position = hudManager->hudPositions.GetHUDPosition(0x37);
    timePos.x = position->x;
    timePos.y = position->y;
    cCheckPointSupervisor *checkPoints = gTheGameManager.m_raceMgr->m_checkPoints;
    cFont *font = gTheGameManager.m_fontMgr->m_fonts[3];
    const float shrink = numRacers > 10 ? 10.0f / (float)numRacers : 1.0f;     // port: there is room for 10 lines

    for (int i = 0; i < numRacers; i++) {
        cCheckPointObjectInfo *info = 0;
        sPlayerName *name = 0;
        int computer = -1;
        for (int j = 0; j < numRacers; j++) {
            cLegoRacer *racer = gpRaceData->m_racers[j];
            cGeneralMobile *mobile = racer->m_mobile;
            cCheckPointObjectInfo *racerInfo = checkPoints->GetObjectInfo(mobile);
            if (racerInfo->m_i3c == i + 1) {
                cNetworkControl *network = gTheGameManager.m_networkControl;
                info = racerInfo;
                name = racer->m_networkPlayerId != -1 ? network->FindPlayerName(racer->m_networkPlayerId) : 0;
                computer = racer->m_networkPlayerId == -1 ? j : -1;
            }
        }
        if (info == 0 || (name == 0 && computer == -1))   // the port: nobody has this place, or the player has left
            continue;
        cTextString *nameText = i < NAMES_IN_HUD ? m_texts[i + 3] : GetMoreText(i - NAMES_IN_HUD, *m_texts[3]);
        cTextString *text = i < TIMES_IN_HUD ? m_texts[i + 11] : GetMoreText(MORE_NAMES + i - TIMES_IN_HUD, *m_texts[11]);
        if (nameText == 0 || text == 0)     // port: all texts are in use
            break;
        nameText->SetFont(*font);
        if (computer != -1)
            nameText->SetText(NPCInfo[gTheGameManager.m_secondaryMgr->GetRacerNPC(computer)].field_00, 1, 0.0f);
        else
            nameText->SetText(name->name, 1, 0.0f);
        if (numRacers > 8)              // after the text, which resets it, and before the position, which depends on the width
            nameText->SetScale(shrink);
        nameText->SetPosition(namePos, -1);
        nameText->SetLayer(4);
        namePos.y += 0.05f * shrink;

        cTimerText time(info->m_timer->m_raceTime.GetSeconds(), ':');
        text->SetFont(*font);
        text->SetText((const unsigned char *)&time, 5, 0.0f);
        if (numRacers > 8)
            text->SetScale(shrink);
        text->SetPosition(timePos, -1);
        text->SetLayer(4);
        timePos.y += 0.05f * shrink;
    }
}


#include "Foyer.h"
#include "Camera.h"

// cHUD::UpdateCPArrow(float)  (OG 0x004310a0, 0xe4c bytes; PS2 0x0033b840) -- the arrow that shows the way: to the next
// checkpoint, in the foyer (game mode 7) to its target and in a battle (3) to the opponent. It floats in front of the
// camera and turns with the direction; near a checkpoint that lies ahead it flies there, bobs above it, and flies back.
// OPEN residue: which operand of a few float additions is loaded first, see journal `cparrow-operand-order`.
void cHUD::UpdateCPArrow(float dt)
{
    Matrix cameraMatrix;
    Vector cameraPos;
    if (gTheGameManager.m_secondaryMgr->m_cheatDetector->IsCheatActive(eCheatTopDown)) {
        cameraMatrix = *ownerRacer->m_mobile->GetRotationMat();
        cameraPos = *ownerRacer->m_mobile->GetPosition();
    } else {
        cameraMatrix = *m_camera->GetRotationMat();
        cameraPos = *m_camera->GetPosition();
    }

    Vector direction;
    float distance;
    int checkPoint;
    Vector cpPos;
    Matrix cpMatrix;
    float radius;
    switch (gpRaceData->m_gameMode) {
    default: {
        direction = trackedEntity->GetCPDir();
        distance = trackedEntity->m_nextDistance;
        checkPoint = trackedEntity->m_nextCheckPoint;
        cCheckPoint *cp = gTheGameManager.m_raceMgr->m_checkPoints->m_checkPoints[checkPoint - 1];
        cpMatrix = *cp->GetRotationMat();
        cpPos = cp->m_polygon.centre;
        radius = cp->m_radius;
        break;
    }
    case 7: {
        cFoyerManager *foyer = gTheGameManager.m_foyerMgr;
        if (foyer->GetTargetPos(cpPos)) {
            direction = cpPos;
            direction -= *ownerRacer->m_mobile->GetPosition();
            distance = direction.GetLength();
            checkPoint = 1;
            cpMatrix = *ownerRacer->m_mobile->m_physics->GetRotationMat();
            radius = 0.0f;
            m_arrow->m_State.SetSleepingRender(0);
        } else {
            m_arrow->m_State.SetSleepingRender(1);
            return;
        }
        break;
    }
    case 3: {
        cLegoRacer *opponent = gTheGameManager.m_battleMgr->GetOpponent(ownerRacer);
        direction = *opponent->m_mobile->GetPosition();
        direction -= *ownerRacer->m_mobile->GetPosition();
        Vector unit = direction;
        distance = unit.Normalise();
        checkPoint = 1;
        cpPos = *opponent->m_mobile->GetPosition();
        cpMatrix = *opponent->m_mobile->m_physics->GetRotationMat();
        radius = opponent->m_mobile->m_renderObject->m_model->m_radius;
        break;
    }
    }

    int changed = 0;
    int mode;
    if (gTheGameManager.m_gameMode == 4 && gTheGameManager.m_raceMgr->m_state != 2) {
        mode = 0;
    } else if (gTheGameManager.m_secondaryMgr->m_cheatDetector->IsCheatActive(eCheatTopDown)) {
        mode = 0;
    } else if (distance > 100.0f) {
        mode = 0;
    } else {
        Vector forward;
        cameraMatrix.GetColumn(2, forward);
        float facing;
        float limit;
        if (distance < radius) {
            limit = 0.0f;
            Vector normal;
            cpMatrix.GetColumn(2, normal);
            if (normal.Dot(direction) < 0.0f) {
                normal.x = -normal.x;
                normal.y = -normal.y;
                normal.z = -normal.z;
            }
            facing = normal.Dot(forward);
        } else {
            limit = 0.65f;
            Vector unit = direction;            // port: retail compares with the length still in it
            unit.Normalise();
            facing = forward.Dot(unit);
        }
        mode = facing < limit ? 0 : 2;
    }
    if (m_arrowCheckPoint != checkPoint) {
        m_arrowCheckPoint = checkPoint;
        if (m_arrowMode == 2 && mode == 2)
            mode = 1;
    }
    if (m_arrowMode != mode) {
        m_arrowMode = mode ? 1 : 3;
        changed = 1;
    }

    int bobbing = 1;
    float bobSize = 0.0f;
    Vector pos;
    Vector up;
    Vector forward;
    Vector side;
    if (m_arrowMode == 0) {
        bobSize = CPArrowCamBobSize;
        switch (gpRaceData->m_viewportLayout) {
        case 2:
            pos = CPArrowCamOffsetVertical;
            break;
        case 1:
            pos = CPArrowCamOffsetHorizontal;
            break;
        case 0:
            pos = CPArrowCamOffsetSingle;
            break;
        }
        if (gTheGameManager.m_secondaryMgr->m_cheatDetector->IsCheatActive(eCheatTopDown)) {
            pos.x = cameraMatrix.Get(0, 2);
            pos.y = 0.0f;
            pos.z = cameraMatrix.Get(2, 2);
            if (gpRaceData->m_mode == 1)
                pos *= 12.0f;
            else
                pos *= 25.0f;
            pos += cameraPos;
        } else {
            pos *= cameraMatrix;
            pos += cameraPos;
        }
        if (gTheGameManager.m_secondaryMgr->m_cheatDetector->IsCheatActive(eCheatTopDown))
            up = Vector(0.0f, 1.0f, 0.0f);
        else
            cameraMatrix.GetColumn(1, up);
        float along = up.Dot(direction);
        Vector part = up;
        part *= along;
        forward = direction;
        forward -= part;
        if (forward.GetLengthSquared() > 0.001f)
            forward.Normalise();
        else
            cameraMatrix.GetColumn(2, forward);
        side.CrossProduct(up, forward);
    } else if (m_arrowMode == 2) {
        bobSize = CPArrowCPBobSize;
        if (gTheGameManager.m_gameMode == 4) {
            pos = *m_arrow->GetPosition();
        } else {
            pos = CPArrowCPOffset2;
            pos *= cpMatrix;
            pos += cpPos;
        }
        cameraMatrix.GetColumn(2, up);
        up.y = 0.0f;
        if (up.GetLengthSquared() > 0.001f)
            up.Normalise();
        else
            up = Vector(0.0f, 0.0f, 1.0f);
        forward = Vector(0.0f, -1.0f, 0.0f);
        side = Vector(up.z, 0.0f, -up.x);
    } else {
        bobbing = 0;
        Vector target = cpPos;
        Vector end;
        if (m_arrowMode == 1) {
            if (gTheGameManager.m_gameMode == 4)
                end = CPArrowCPOffset;
            else
                end = CPArrowCPOffset2;
            end *= cpMatrix;
            end += target;
        } else {
            switch (gpRaceData->m_viewportLayout) {
            case 2:
                end = CPArrowCamOffsetVertical;
                break;
            case 1:
                end = CPArrowCamOffsetHorizontal;
                break;
            case 0:
                end = CPArrowCamOffsetSingle;
                break;
            }
            end *= cameraMatrix;
            end += cameraPos;
        }
        pos = *m_arrow->GetPosition();
        if (changed) {
            Vector way = end;
            way -= pos;
            float length = way.GetLength();
            if (length > 0.001f)
                way.Normalise();
            else
                way = Vector(0.0f, 0.0f, 0.0f);
            m_arrowVelocity = way;
            m_arrowVelocity *= CPArrowMoveSpeed;
            m_arrowTime = length * CPArrowMoveRate;
        }
        Vector step = m_arrowVelocity;
        step *= dt;
        pos += step;
        m_arrowTime -= dt;
        if (m_arrowTime <= 0.0f) {
            m_arrowMode = m_arrowMode == 1 ? 2 : 0;
            m_arrowTime = 0.0f;
        }
        up = Vector(0.0f, 1.0f, 0.0f);
        forward = target;
        forward -= *m_arrow->GetPosition();
        forward.y = 0.0f;
        if (forward.GetLengthSquared() > 0.001f)
            forward.Normalise();
        else
            forward = Vector(0.0f, 0.0f, 1.0f);
        side = Vector(forward.z, 0.0f, -forward.x);
    }

    Matrix matrix;
    matrix.SetColumn(0, side);
    matrix.SetColumn(1, up);
    matrix.SetColumn(2, forward);
    Quaternion orientation;
    orientation = matrix;
    Quaternion old = *m_arrow->GetQuaternion();
    orientation.LinearInterpolatation(old, orientation, 0.9f);
    if (bobbing) {
        m_arrowTime += dt * CPArrowBobSpeed;
        Vector offset(0.0f, 0.0f, (float)Sin(m_arrowTime) * bobSize);
        Matrix rotation;
        rotation = orientation;
        offset *= rotation;
        pos += offset;
    }
    m_arrow->SetPosition(pos);
    m_arrow->SetOrientation(orientation);
    m_arrow->m_cameraRelative = m_arrowMode == 0;
}

// cHUD::UpdateRageGauge(float)  (OG 0x00431f10, 0x2d3 bytes; PS2 0x0033c920) -- move the shown rage towards the
// racer's, then draw it as five blocks: full ones, empty ones, and one split between the two textures.
void cHUD::UpdateRageGauge(float dt)
{
    if (gpRaceData->m_gameMode == 5)
        return;

    float rage = ownerRacer->m_rage;
    if (rage > m_rage) {
        m_rage += RageGaugeSpeed * dt;
        if (m_rage > rage)
            m_rage = rage;
    } else if (rage < m_rage) {
        m_rage -= RageGaugeSpeed * dt;
        if (m_rage < rage)
            m_rage = rage;
    }

    float left = m_rage;
    cHUDManager *hudManager = manager;
    sPoint position = *hudManager->hudPositions.GetHUDPosition(6);
    hudManager = manager;
    sPoint size = *hudManager->hudPositions.GetHUDPosition(7);
    size.x *= 0.2f;
    m_overlays[8]->SetVisibility(0);
    for (int i = 0; i < 5; i++) {
        if (left >= 0.2f) {
            m_overlays[3 + i]->SetSize(size);
            m_overlays[3 + i]->props.texture = gTheGameManager.m_overlayTextureMgr->m_tex[22 + i];
        } else if (left <= 0.0f) {
            m_overlays[3 + i]->SetSize(size);
            m_overlays[3 + i]->props.texture = gTheGameManager.m_overlayTextureMgr->m_tex[21];
        } else {
            float part = left * 5.0f;
            sPoint fullSize = size;
            fullSize.x = part * size.x;
            m_overlays[3 + i]->SetSize(fullSize);
            sOverlayTexture texture = gTheGameManager.m_overlayTextureMgr->m_tex[22 + i];
            texture.m_uv[1].u = (texture.m_uv[1].u - texture.m_uv[0].u) * part;
            texture.m_uv[1].u += texture.m_uv[0].u;
            m_overlays[3 + i]->props.texture = texture;

            sPoint emptyPosition = position;
            emptyPosition.x = part * size.x;
            emptyPosition.x += position.x;
            m_overlays[8]->SetPosition(emptyPosition);
            sPoint emptySize = size;
            emptySize.x = size.x - fullSize.x;
            m_overlays[8]->SetSize(emptySize);
            texture = gTheGameManager.m_overlayTextureMgr->m_tex[21];
            texture.m_uv[0].u += (texture.m_uv[1].u - texture.m_uv[0].u) * part;
            m_overlays[8]->props.texture = texture;
            m_overlays[8]->SetVisibility(1);
        }
        m_overlays[3 + i]->SetVisibility(1);
        position.x += size.x;
        left -= 0.2f;
    }
}

// How far from the camera the icon over a stealing racer stops growing and shrinking, how many times its size it has at the
// near end, and how far above the racer it stands. Names [inferred].
static const float StealIconNearDistance = 10.0f;    // 0x00530778
static const float StealIconFarDistance = 200.0f;    // 0x0053077c
static const float StealIconNearScale = 2.0f;        // 0x00530780
static const float StealIconHeight = 0.1f;           // 0x00530784

// cHUD::UpdateStealWeaponIcons()  (OG 0x004328d0, 0x205 bytes; PS2 0x0033d680) -- while this racer aims a stealth weapon,
// the weapon each other racer holds is shown above him.
void cHUD::UpdateStealWeaponIcons()
{
    int hide = 0;
    cWeaponsManager *weapons = gTheGameManager.m_weaponsMgr;
    cLegoWeapon *own = weapons->DoesRacerHaveAWeapon(ownerRacer);
    if (own == 0)
        hide = 1;
    else {
        if (own->m_kind != 7)
            hide = 1;
        if (own->state != 5 || own->f188 != 1)
            hide = 1;
    }

    for (int i = 0; i < gpRaceData->m_numRacers; i++) {
        cLegoRacer *racer = gpRaceData->m_racers[i];
        if (racer != ownerRacer) {
            int visible = 0;
            cOverlay *overlay = m_overlays[GetCarSign(i)];
            if (!hide) {
                cLegoWeapon *weapon = weapons->DoesRacerHaveAWeapon(racer);
                if (weapon != 0 && weapon->state == 3) {
                    cObject *object = racer->m_mobile;
                    sPoint position;
                    float distance;
                    if (CalcScreenPosOfObject(object, position, distance) != 0) {
                        float clamped = distance;
                        if (distance < StealIconNearDistance)
                            clamped = StealIconNearDistance;
                        else if (distance > StealIconFarDistance)
                            clamped = StealIconFarDistance;
                        float scale = StealIconNearScale * StealIconNearDistance / clamped;
                        position.y -= StealIconHeight * scale;
                        overlay->SetPosition(position);
                        cHUDManager *hudManager = manager;
                        sPoint size = *hudManager->hudPositions.GetHUDPosition(13);
                        size *= scale;
                        overlay->SetSize(size);
                        overlay->props.texture = gTheGameManager.m_overlayTextureMgr->m_tex[7 + weapon->m_kind];
                        overlay->SetAlpha(0x7f);
                        visible = 1;
                    }
                }
            }
            overlay->SetVisibility(visible);
        }
    }
}

// Port: what holds each part of the display on a screen wider than 4:3. The right part starts at 0.65 of the screen, the left one ends
// at 0.26 (game data\HUD\Positions).
void cHUD::SetScreenHolds()
{
    for (int i = 0; i < OVERLAYS; i++) {
        eScreenHold hold = SCREEN_HOLD_RIGHT;           // speed, place, map
        if (i <= 9 || i == 14 || i == 15)
            hold = SCREEN_HOLD_LEFT;                    // upgrades, rage, golden bricks, weapon
        else if (i == 16 || IsCarSign(i))
            hold = SCREEN_HOLD_OWN_MIDDLE;              // the signs over other racers
        else if (i >= 35 && i <= 40)
            hold = SCREEN_HOLD_LEFT;                    // bonus game: score, collected things
        if (m_overlays[i] != 0)
            m_overlays[i]->SetScreenHold(hold);
    }
    for (int i = 0; i < 17; i++) {
        eScreenHold hold = SCREEN_HOLD_RIGHT;           // speed, times, laps, place
        if (m_mode == 4 || i == 14)
            hold = SCREEN_HOLD_MIDDLE;                  // results, new record
        else if ((i >= 1 && i <= 3) || i == 15 || i == 16 || (i == 6 && manager->m_mapMode == 1))
            hold = SCREEN_HOLD_LEFT;                    // upgrades, place of the target, golden bricks, score of the bonus game
        if (m_texts[i] != 0)
            m_texts[i]->SetScreenHold(hold);
    }
}

// cHUD::SetUpHUD()  (OG 0x0042f620, 0xa66; PS2 0x003394e0) -- lay out every widget for the current mode: mode 1 is
// the race display, mode 4 the results shown to a racer who has finished.
void cHUD::SetUpHUD()
{
    SetScreenHolds();
    switch (m_mode) {
    case 4:
        if (manager->m_mapMode == 0 && gTheGameManager.m_gameMode == 4 && gTheGameManager.m_raceMgr->m_restartArg == 0) {
            cFont *font = gTheGameManager.m_fontMgr->m_fonts[3];
            int place = trackedEntity->m_i3c;
            int title = -1;
            int placeText = place + 0x2b;
            if (place <= 3 && place != gpRaceData->m_numRacers) {
                if (place == 1)
                    title = 0x21;
                else if (place == 2)
                    title = 0x22;
                else if (place == 3)
                    title = 0x23;
            } else
                title = 0x24;

            if (title != -1) {
                m_texts[0]->SetFont(*font);
                m_texts[0]->SetText(title, 1, 0.0f);
                m_texts[0]->SetScale(manager->GetHUDPosition(0x32).x);
                m_texts[0]->SetPosition(manager->GetHUDPosition(0x31), -1);
                m_texts[0]->SetLayer(4);
            }
            if (placeText != -1) {
                m_texts[1]->SetFont(*font);
                if (place <= 8) {
                    m_texts[1]->SetText(placeText, 1, 0.0f);
                } else {        // port: the texts of the game end there
                    unsigned short *eighth, text[64];
                    gOverlayManager.locMgr->GetString(8 + 0x2b, eighth);
                    MakePlaceText(eighth, place, text, std::size(text));
                    m_texts[1]->SetText(text, 1, 0.0f);
                }
                m_texts[1]->SetPosition(manager->GetHUDPosition(0x33), -1);
                m_texts[1]->SetLayer(4);
            }

            if (gpRaceData->m_mode != 2) {
                m_texts[3]->SetFont(*font);
                m_texts[3]->SetText(0x25, 1, 0.0f);
                m_texts[3]->SetPosition(manager->GetHUDPosition(0x34), -1);
                m_texts[3]->SetLayer(4);
                m_texts[4]->SetFont(*font);
                m_texts[4]->SetText(0x26, 1, 0.0f);
                m_texts[4]->SetPosition(manager->GetHUDPosition(0x36), -1);
                m_texts[4]->SetLayer(4);

                float scale = 0.8f;
                if (gpRaceData->m_mode != 1)
                    scale = 1.0f;
                cLapTimer *timer = trackedEntity->m_timer;
                cTimerText time(timer->m_raceTime.GetSeconds(), ':');
                m_texts[5]->SetFont(*font);
                m_texts[5]->SetScale(scale);
                m_texts[5]->SetText((const unsigned char *)&time, 0xd, 0.0f);
                m_texts[5]->SetPosition(manager->GetHUDPosition(0x35), -1);
                m_texts[5]->SetLayer(4);

                float *lapTimes = timer->m_lapTimes;
                int numLaps = timer->m_numLaps;
                if (numLaps > 9)
                    numLaps = 9;
                sPoint position = manager->GetHUDPosition(0x37);
                float lineHeight = 0.055f;
                if (gpRaceData->m_mode != 1)
                    lineHeight = 0.04f;
                for (int i = 0; i < numLaps; i++) {
                    float lapTime = lapTimes[i];
                    cTextString *text = m_texts[6 + i];
                    time.ConvertTimeToText(lapTime);
                    text->SetFont(*font);
                    text->SetScale(scale);
                    text->SetText((const unsigned char *)&time, 0xd, 0.0f);
                    text->SetPosition(position, -1);
                    text->SetLayer(4);
                    position.y += lineHeight;
                }
            } else
                UpdateNetworkRaceResultsText();
        }
        break;

    case 1: {
        cFont *font = gTheGameManager.m_fontMgr->m_fonts[3];
        m_texts[0]->SetFont(*font);
        m_texts[0]->SetLayer(4);
        m_texts[0]->SetText(0x20, 0, 0.0f);
        m_texts[0]->SetPosition(manager->GetHUDPosition(0x27), -1);
        m_texts[0]->SetScale(manager->GetHUDPosition(0x28).x);
        UpdateSpeedo();

        float scale = manager->GetHUDPosition(0x2c).x;
        m_texts[1]->SetScale(scale);
        m_texts[2]->SetScale(scale);
        m_texts[3]->SetScale(scale);
        SetUpCarUpgrades();

        if (manager->m_mapMode != 1 && gpRaceData->m_gameMode != 5) {
            for (int i = 0; i < 5; i++)
                m_overlays[3 + i]->SetVisibility(1);
            UpdateRageGauge(0.0f);
        }

        if (gpRaceData->m_storyActive != 0) {
            m_overlays[9]->SetVisibility(1);
            m_texts[16]->SetFont(*font);
            m_texts[16]->SetLayer(4);
            sPoint position = manager->GetHUDPosition(8);
            position += manager->GetHUDPosition(0x2d);
            m_texts[16]->SetPosition(position, -1);
            m_texts[16]->SetScale(manager->GetHUDPosition(0x2e).x);
            UpdateGoldenBrick();
        }

        if (manager->m_mapMode == 0 && gTheGameManager.m_gameMode == 4) {
            m_texts[4]->SetFont(*font);
            m_texts[5]->SetFont(*font);
            m_texts[6]->SetFont(*font);
            m_texts[7]->SetFont(*font);
            m_texts[8]->SetFont(*font);
            m_texts[9]->SetFont(*font);
            m_texts[4]->SetLayer(4);
            m_texts[5]->SetLayer(4);
            m_texts[6]->SetLayer(4);
            m_texts[7]->SetLayer(4);
            m_texts[8]->SetLayer(4);
            m_texts[9]->SetLayer(4);
            m_texts[4]->SetText(0x1d, 0, 0.0f);
            m_texts[6]->SetText(0x1e, 0, 0.0f);
            m_texts[8]->SetText(0x1f, 0, 0.0f);
            m_texts[4]->SetPosition(manager->GetHUDPosition(0x18), -1);
            m_texts[5]->SetPosition(manager->GetHUDPosition(0x19), -1);
            m_texts[6]->SetPosition(manager->GetHUDPosition(0x1a), -1);
            m_texts[7]->SetPosition(manager->GetHUDPosition(0x1b), -1);
            m_texts[8]->SetPosition(manager->GetHUDPosition(0x1c), -1);
            m_texts[9]->SetPosition(manager->GetHUDPosition(0x1d), -1);
            scale = manager->GetHUDPosition(0x1e).x;
            m_texts[4]->SetScale(scale);
            m_texts[5]->SetScale(scale);
            m_texts[6]->SetScale(scale);
            m_texts[7]->SetScale(scale);
            m_texts[8]->SetScale(scale);
            m_texts[9]->SetScale(scale);
            UpdateRaceTimes();
            SetRecordText();

            // The lap counter stands two spaces to the right of its caption.
            float lapScale = manager->GetHUDPosition(0x20).x;
            sPoint lapPosition = m_texts[6]->props.position;
            lapPosition.x += m_texts[6]->GetStringWidth();
            lapPosition.x += 2.0f * (lapScale * (font->spaceWidth * font->scaleX));
            m_texts[10]->SetFont(*font);
            m_texts[10]->SetLayer(4);
            m_texts[10]->SetPosition(lapPosition, -1);
            m_texts[10]->SetScale(lapScale);
            UpdateLap();

            m_texts[11]->SetFont(*font);
            m_texts[11]->SetLayer(4);
            m_texts[11]->SetPosition(manager->GetHUDPosition(0x21), -1);
            m_texts[11]->SetScale(manager->GetHUDPosition(0x22).x);
            UpdateRacePosition();

            m_overlays[17]->SetPosition(manager->GetHUDPosition(0xe));
            m_overlays[17]->SetSize(manager->MapSize);
            m_overlays[17]->SetVisibility(1);
            UpdateMap();
            for (int i = 0; i < gpRaceData->m_numRacers; i++)
                m_overlays[GetMapPoint(i)]->SetAlpha(0);

            if (gpRaceData->m_gameMode != 5) {
                m_overlays[14]->SetVisibility(1);
                m_overlays[14]->props.texture = gTheGameManager.m_overlayTextureMgr->m_tex[7];
                m_overlays[14]->SetAlpha(0xff);
                m_overlays[15]->SetVisibility(1);
                m_overlays[15]->props.texture = gTheGameManager.m_overlayTextureMgr->m_tex[7];
                m_overlays[15]->SetAlpha(0);
            }
        } else if (gTheGameManager.m_gameMode == 5) {
            m_overlays[17]->SetPosition(manager->GetHUDPosition(0x3a));
            m_overlays[17]->SetSize(manager->MapSize);
            m_overlays[17]->SetVisibility(1);
            UpdateMap();
            for (int i = 0; i < gpRaceData->m_numRacers; i++) {
                m_overlays[GetMapPoint(i)]->SetVisibility(1);
                m_overlays[GetMapPoint(i)]->SetAlpha(0);
            }

            m_overlays[14]->SetVisibility(1);
            m_overlays[14]->props.texture = gTheGameManager.m_overlayTextureMgr->m_tex[7];
            m_overlays[14]->SetAlpha(0xff);
            m_overlays[15]->SetVisibility(1);
            m_overlays[15]->props.texture = gTheGameManager.m_overlayTextureMgr->m_tex[7];
            m_overlays[15]->SetAlpha(0);

            m_texts[11]->SetFont(*font);
            m_texts[11]->SetLayer(4);
            m_texts[11]->SetPosition(manager->GetHUDPosition(0x3c), -1);
            m_texts[11]->SetScale(manager->GetHUDPosition(0x22).x);
            UpdateRacePosition();
        } else if (gTheGameManager.m_gameMode == 6) {
            m_texts[4]->SetFont(*font);
            m_texts[5]->SetFont(*font);
            m_texts[4]->SetLayer(4);
            m_texts[5]->SetLayer(4);
            m_texts[4]->SetText(0x89, 0, 0.0f);
            m_texts[4]->SetPosition(manager->GetHUDPosition(0x3f), -1);
            m_texts[5]->SetPosition(manager->GetHUDPosition(0x3d), -1);
            m_texts[4]->SetScale(manager->GetHUDPosition(0x40).x);
            m_texts[5]->SetScale(manager->GetHUDPosition(0x3e).x);
            UpdateBonusTimer();
        }
        break;
    }
    }
}

// cHUD::UpdateObject(float)  (OG 0x00430300, 0x479 bytes; PS2 0x0033a510, slot 6) -- run the display through its modes:
// wait for the start, fade in, wait for the lights, race, show the results. Returns 1 while there is something to show.
int cHUD::UpdateObject(float dt)
{
    int active = 0;

    switch (m_mode) {
    case 0: {
        cRaceManager *raceMgr = gTheGameManager.m_raceMgr;
        int ready;
        if (gTheGameManager.GetGameMode() == 4) {
            ready = 0;
            if (raceMgr->m_state == 1) {
                if (raceMgr->m_startOfRace->m_state > 2)
                    ready = 1;
            } else if (raceMgr->m_state == 2) {
                ready = 1;
            }
        } else {
            ready = 1;
        }
        if (ready) {
            m_stateTime = 0.0f;
            if (raceMgr != 0 && raceMgr->m_restartArg != 0)
                m_mode = 6;
            else
                m_mode = 1;
            SetUpHUD();
        }
        break;
    }
    case 1: {
        m_stateTime += dt;
        dt = m_stateTime * HUDFadeRate;
        if (dt >= 1.0f) {
            dt = 1.0f;
            m_stateTime = 0.0f;
            m_mode = 2;
            if (m_arrow != 0)
                m_arrow->m_State.SetSleepingRender(0);
        }
        int i;
        for (i = 0; i < 17; i++) {
            if (m_texts[i] != 0)
                m_texts[i]->SetAlpha((unsigned char)FloatToInt(dt * 255.0f));
        }
        for (i = 0; i < OVERLAYS; i++) {
            if (m_overlays[i] != 0) {
                if (i != 34)
                    m_overlays[i]->SetAlpha((unsigned char)FloatToInt(dt * 255.0f));
                else
                    m_overlays[34]->SetAlpha((unsigned char)FloatToInt(dt * 128.0f));
            }
        }
        break;
    }
    case 2:
        m_stateTime += dt;
        if (manager->m_mapMode == 0 && gTheGameManager.GetGameMode() == 4) {
            int state = gTheGameManager.m_raceMgr->m_startOfRace->m_state;
            if (state > 2 && state < 5) {
                UpdateCPArrow(dt);
            } else if (state == 5) {
                m_mode = 3;
                m_stateTime = 0.0f;
            }
        } else {
            m_mode = 3;
            m_stateTime = 0.0f;
        }
        active = 1;
        break;
    case 3:
        m_stateTime += dt;
        if (manager->m_mapMode == 0 && gTheGameManager.GetGameMode() == 4) {
            if (UpdateLap() <= gpRaceData->m_numLaps) {
                UpdateRaceTimes();
                UpdateRacePosition();
                UpdateSpeedo();
                UpdateCPArrow(dt);
                UpdateMap();
                UpdateRageGauge(dt);
                UpdateGoldenBrick();
                UpdateWeaponIcon(dt);
                UpdateStealWeaponIcons();
                UpdateTarget();
                UpdateRecordLapDisplay(dt);
            } else {
                ClearHUD();
                m_mode = 4;
                m_stateTime = 0.0f;
                SetUpHUD();
            }
        } else if (gTheGameManager.GetGameMode() == 5) {
            if (gTheGameManager.m_battleMgr->m_state < 4) {
                if (gpRaceData->m_numRacers == 2)
                    UpdateCPArrow(dt);
                UpdateMap();
                UpdateSpeedo();
                UpdateRageGauge(dt);
                UpdateWeaponIcon(dt);
                UpdateRacePosition();
            } else {
                ClearHUD();
                m_mode = 4;
            }
        } else if (gTheGameManager.GetGameMode() == 6) {
            UpdateSpeedo();
            UpdateBonusTimer();
            UpdateGoldenBrick();
            gTheGameManager.m_bonusGameMgr->UpdateHUD();
        } else {
            UpdateSpeedo();
            UpdateRageGauge(dt);
            UpdateGoldenBrick();
            UpdateCPArrow(dt);
        }
        active = 1;
        break;
    case 6:
        if (manager->m_mapMode == 0 && trackedEntity->m_lap > gpRaceData->m_numLaps) {
            ClearHUD();
            m_mode = 4;
            m_stateTime = 0.0f;
            SetUpHUD();
            for (int i = 0; i < 17; i++) {
                if (m_texts[i] != 0)
                    m_texts[i]->SetAlpha(255);
            }
            active = 1;
        }
        break;
    case 4:
        m_stateTime += dt;
        if (manager->m_mapMode == 0) {
            if (gpRaceData->m_mode == 2 && gTheGameManager.GetGameMode() == 4)
                UpdateNetworkRaceResultsText();
            int finished;
            if (gTheGameManager.GetGameMode() == 4) {
                cRaceManager *raceMgr = gTheGameManager.m_raceMgr;
                finished = raceMgr->m_state == 6;
                if (raceMgr->m_restartArg != 0)
                    finished = 0;
            } else {
                finished = gTheGameManager.m_battleMgr->m_state == 6;
            }
            if (finished) {
                m_texts[2]->SetFont(*gTheGameManager.m_fontMgr->m_fonts[3]);
                m_texts[2]->SetText(0x2b, 1, 0.0f);
                m_texts[2]->SetScale(manager->GetHUDPosition(0x39).x);
                m_texts[2]->SetPosition(manager->GetHUDPosition(0x38), -1);
                m_texts[2]->SetLayer(4);
                m_mode = 5;
                m_stateTime = 0.0f;
            }
        }
        active = 1;
        break;
    }
    return active;
}
