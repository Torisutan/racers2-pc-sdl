// Arctic Bonus Game.cpp — cArcticBonusGame (the Arctic-world bonus game). PS2 __vt @0x0039ee10.
// PC vtable 0x005343dc; pickup model bonus_arctic.md2. Backend base.

#include "BonusGames.h"
#include "BonusGamesCommon.h"    // TimeGateValues
#include "MobilePhysics.h"
#include "BonusGamePickups.h"   // cBonusPickup::IgnoreRacerCollision 0x00496430 (plan row 39)
#include "MathsConstants.h"
#include "MiniFigConstants.h"

// The per-pickup-count gravity scale table BonusGameGravity() indexes, at 0x0054927c. ORACLE-NAMED:
// LR2.MAP lists `GravityMultiplier (object,global) found in Arctic Bonus Game.cpp`, this compiland.
#include "ArcticBonusGame.h"   // its declaration (external linkage for the const table)
// DEFINED HERE because this IS the owner compiland LR2.MAP names. The VALUE is read out of the PC image
// at 0x0054927c: 24 bytes = 6 floats, exactly LR2.MAP's `.data` size, and the table has no WRITE xref, so
// the image bytes are real initialisers:
//   3f800000 3f800000 3f4ccccd 3e19999a 3f000000 be4ccccd
//   = 1.0, 1.0, 0.8, 0.6, 0.5, -0.2   (the scale goes negative on the last entry)
// BonusGameGravity indexes it with a RUNTIME index (GravityMultiplier[f78]), so MSVC still emits the OG's
// `fld [eax*4+disp]` against a reloc: defining the array does NOT fold the reference.
const float GravityMultiplier[6] = { 1.0f, 1.0f, 0.8f, 0.6f, 0.5f, -0.2f };   // 0x0054927c
static const float DropDistanceSq = 500.0f;   // 0x005343d4  [inferred]

// The two HUD indicator textures LoadTextures() opens at the
// image VAs in the comments (text read out of docs/reference/LR2/'LEGO Racers 2.exe'; LR2.MAP has no
// symbol for a pooled literal, so the names are repo-local). The TEXT matters at runtime: an earlier
// draft passed "ball1.tga"/"ball0.tga", and a whole-image scan for those two returns 0 hits -- the OG
// opens neither, so the HUD indicator would never have appeared.


// cArcticBonusGame::cArcticBonusGame()  (OG FUN_00495680, 0x1c) -- base-construct, install vtable, point
// modelPath at the pickup model.
cArcticBonusGame::cArcticBonusGame()
{
    modelPath = "game data\\common\\models\\pickups\\bonus_arctic.md2";
}

// cArcticBonusGame::~cArcticBonusGame()  (OG FUN_004956c0, 0xb) -- trivial dtor (+ ??_G at FUN_004956a0).
cArcticBonusGame::~cArcticBonusGame()
{
}

// cArcticBonusGame::Begin(int)  (OG FUN_004956d0, PS2 Begin__16cArcticBonusGameFi) -- start the Arctic bonus
// game at difficulty `arg`: base begin, drop distance @+0x68 = arg?300:360, count(@+0x58)=8, mirror into @+0x64,
// f70=5, f94=1, and the Arctic gravity @+0x15c (global @0x5790cc). Body-confirmed vs OG bytes; twin of Restart.
void cArcticBonusGame::Begin(int arg)
{
    cBonusGameManager::Begin(arg);
    if (arg != 0)
        f68 = 300.0f;
    else
        f68 = 360.0f;
    // ⭐ THIS TAIL IS `Reset__16cArcticBonusGameFv`, ORACLE-NAMED AND ADDRESS-LESS (t318). Restart() below
    // ends in the identical five statements. **EXTRACTING IT INTO A REAL void Reset() WAS MEASURED AND
    // BROKE BOTH CALLERS** (Begin +7 instructions, Restart +6), so the block stays OPEN-CODED here. See
    // the note in BonusGames.h -- the name is recorded, the refactor is not.
    count = 8;
    f64 = f68;
    f70 = 5;
    f94 = 1;
    f15c = cMobilePhysics::AccelDueToGravity;
}

// cArcticBonusGame::Restart()  (OG FUN_00495730, PS2 0x312590) -- base Restart, drop distance by difficulty,
// fixed count, plus the Arctic gravity value (f15c = global @0x5790cc).
void cArcticBonusGame::Restart()
{
    cBonusGameManager::Restart();
    if (f7c != 0) {
        f68 = 300.0f;
    } else {
        f68 = 360.0f;
    }
    // The same `Reset__16cArcticBonusGameFv` tail as Begin(int) above -- open-coded, see the note there.
    count = 8;
    f64 = f68;
    f70 = 5;
    f94 = 1;
    f15c = cMobilePhysics::AccelDueToGravity;
}

// cArcticBonusGame::LoadTextures()  (OG FUN_00495780, PS2 0x312600) -- base LoadTextures, then the two
// balloon HUD indicators: the OG pushes 0x005492f8 ("balloon.tga", full colour) into texA(+0x84) and
// 0x005492c8 ("balloon_grey.tga") into texB(+0x80) -- the same full/grey pair the other per-world
// bonus games load (CCBonusGame "power crystals full/grey", SandyBonusGame "people full/grey").
void cArcticBonusGame::LoadTextures()
{
    cBonusGameManager::LoadTextures();
    texA = gpRenderer->LoadTexture("Game Data\\HUD\\Bonus Games\\PC\\balloon.tga", 0, -1, 1, 1);
    texB = gpRenderer->LoadTexture("Game Data\\HUD\\Bonus Games\\PC\\balloon_grey.tga", 0, -1, 1, 1);
}

// cArcticBonusGame::ProcessPickup(pickup)  (OG FUN_004957d0, PS2 0x312670) -- as Mars, but when the last
// pickup is collected (f78 hits f70) it also clears the +0x160/+0x164 pair.
void cArcticBonusGame::ProcessPickup(void *pickupV)
{
    cBonusPickup *pickup = (cBonusPickup *)pickupV;
    if (f78 < f70 && pickup->state == 1) {
        if (((cBonusPickup *)pickup)->IgnoreRacerCollision() == 0) {
            f78 = f78 + 1;
            if (f78 == f70) {
                f160 = 0;
                f164 = 0;
            }
            pickup->SetState(2, 0, 0);   // t300: was Collect(int,int,int) -- see BonusGames.h
            objRef->StartSound();
        }
    }
}

// ---------------------------------------------------------------------------------------------------
// cArcticBonusGame::BonusGameGravity()  (OG 0x00495830, 0x11; PS2 BonusGameGravity__16cArcticBonusGameFv
// @0x00312720, 0x24) -- vtable slot 29, overriding the base 0x004954b0. On the ice the gravity is scaled
// by how many pickups you are carrying: GravityMultiplier[f78] * f15c.
//
// IDENTIFIED t316 BY TWO INDEPENDENT SIGNALS. (1) The oracle lists BonusGameGravity__16cArcticBonusGameFv
// as (func,global) found in Arctic Bonus Game.cpp, and it was the only unrowed func in that compiland's
// set besides StateActive. (2) The table this body indexes lives at 0x0054927c, and the SAME compiland's
// oracle entry names a data object `GravityMultiplier (object,global)` -- the name and the code agree
// without either being derived from the other.
//
// f78 is already documented as the pickup-collected counter that ProcessPickup just above bumps, so the
// index needs no new field: heavier load, different gravity.
float cArcticBonusGame::BonusGameGravity()
{
    return GravityMultiplier[f78] * f15c;
}

// ---------------------------------------------------------------------------------------------------
#include "Maths.h"          // Vector -- the marker position is COPIED as a struct
#include "NPCText.h"        // cNPCTextManager + g_npcTextMgr @0x554490; String24 comes with it
#include "GameControl.h"   // gTheGameManager -- owns the sub-manager pointers (split-variable fix)

// Named constants of this file: retail keeps each at an address of its own, plain numbers are shared. Names [inferred].
static const float g_pt5_5343d8 = 0.5f;   // 0x005343d8

// 0x005343d8 = 0.5f, INTEGER bit-copied into +0x6c (`mov eax,[..]; mov [..],eax`). A literal 0.5f would
// give an immediate store instead, so this MUST be spelled as a bare `extern float` -- spelling 2 of the
// three-spelling rule. Arctic's own pooled copy; the base's identical 0.5f lives at 0x0053456c.
// Declared in PoolConstants.h (included above).

// The gravity setter at 0x004a6020: writes the magnitude to 0x005790cc and the derived per-step scale
// (magnitude / 331.0f) to 0x00579118. UNROWED and with no oracle name yet -- LegoCar.cpp:1021 documents
// the same three-entry API (0x004a5fe0 / 0x004a6000 / 0x004a6020) without naming it either, so the name
// here is ADDRESS-TAGGED rather than invented. ⭐ It writes the very global BonusGameGravity() reads.

// cArcticBonusGame::StateActive(float)  (OG 0x00495850, 0x1b4; PS2 StateActive__16cArcticBonusGameFf
// @0x00312750, 0x228) -- vtable slot 31, overriding the base at 0x004973c0. Runs the Arctic round clock,
// ends the round on time-out or on hitting the target score, re-prompts the loitering player, and once
// every pickup is collected runs a two-step outro: show the BONUS_ARC1 message, then a second later drop
// everything, restore the world gravity and clear the message.
//
// SIZE 0x1b4 MEASURED FROM THE BYTES: the last `ret 4` ends at 0x00495a04, then 12 bytes of 90-padding
// before the `jmp` thunk at 0x00495a10. THREE `ret 4` sites -- the epilogue is tail-duplicated.
//
// ⚠⚠ **REUSED THE BASE'S IDIOM, RE-READ ITS PREDICATE.** The base tests `f74 >= count`; the Arctic OG has
// `cmp eax,ecx; jnz` -- an EQUALITY. Copying the base line verbatim would have compiled, behaved almost
// identically, and been wrong. Same trap as t303.
//
// **THE FRAME IS THE CHECKSUM AGAIN**: 0x18 = ONE String24 (24 bytes), whose first 12 bytes are reused by
// the Vector in the disjoint loiter scope (`lea ecx,[esp+0x10]` after three pushes lands on the frame
// base). Same one-temporary-two-scopes shape as t314.
int cArcticBonusGame::StateActive(float dt)
{
    f64 = f64 - dt;
    if (f64 < TimeGateValues[m_countdownIdx]) {         // port: the beeps of the other bonus games
        soundRefEC->SetPitch(2.0f);
        soundRefEC->StartSound();
        ++m_countdownIdx;
    }
    if (f64 < 0.0f) {
        f64 = 0.0f;
        field5c = 0;
        PrepareEndState(0x8b);
    }

    if (f74 == count) {
        field5c = 1;
        PrepareEndState(0x23);
    }

    if (f78 != 0) {
        Vector gap = m_markerPos;
        gap -= *racer->GetPosition();
        float distance = gap.GetLengthSquared();
        if (distance < DropDistanceSq) {
            m_dropTimer = m_dropTimer - dt;
            if (m_dropTimer < 0.0f) {
                m_dropTimer = g_pt5_5343d8;
                DropPickup();            // slot 30 (vcall)
            }
        }
    }

    if (f78 == f70) {
        // `fld [esp+0x20]; fadd [esi+0x160]` loads dt FIRST, so the source sum is spelled dt + f160.
        // `fst` (not `fstp`) keeps the value on the FPU for the switch arms -- that is a NAMED LOCAL.
        float t = dt + f160;
        f160 = t;
        switch (f164) {         // `sub eax,0; jz` then `dec eax; jnz` -- the VC6 switch idiom
        case 0:
            if (t > 1.0f) {
                // ⭐ THE MANAGER IS HOISTED INTO A NAMED LOCAL BECAUSE THE OG PUTS IT IN A CALLEE-SAVED
                // REGISTER. It loads 0x00554490 into esi (killing `this`) BEFORE building the argument,
                // then does `mov ecx,esi`; that only happens if the pointer must survive the String24
                // ctor call, which clobbers ecx. Written as a direct `g_npcTextMgr->...` call VC6
                // evaluates the argument first and loads the pointer straight into ecx afterwards,
                // saving the `mov` -- one instruction shorter and wrong.
                f164 = 1;
                cNPCTextManager *mgr = gTheGameManager.m_npcTextMgr;
                mgr->StartNPCText(0, String24("BONUS_ARC1"), 7.5f, 0);
            }
            break;
        case 1:
            if (t > 8.5f) {
                DropAllPickups();   // slot 27 (vcall)
                cMobilePhysics::ChangeGravity(f15c);
                gTheGameManager.m_npcTextMgr->RemoveNPCText(0);
                f164 = 2;
            }
            break;
        }
    }

    return 1;
}

// PS2 0x00312990. Empty on PS2 and PC.
void cBonusGameManager::Render()
{
}
