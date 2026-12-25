// CC Bonus Game.cpp — cCarCrazeBonusGame (the Car-Craze bonus game). PS2 __vt @0x0039f030.
// PC vtable 0x00534610; pickup model bonus_xalax.md2 (confirmed by decoding the PS2 ctor's model load).
// Backend base.

#include "BonusGames.h"
#include "BonusGamePickups.h"   // cBonusPickup::IgnoreRacerCollision 0x00496430
#include "MathsConstants.h"

// cCarCrazeBonusGame::cCarCrazeBonusGame()  (OG FUN_004982c0, 0x1c) -- base-construct, install vtable, point
// modelPath at the pickup model.
cCarCrazeBonusGame::cCarCrazeBonusGame()
{
    modelPath = "game data\\common\\models\\pickups\\bonus_xalax.md2";
}

// cCarCrazeBonusGame::~cCarCrazeBonusGame()  (OG FUN_00498300, 0xb) -- trivial dtor (+ ??_G at FUN_004982e0).
cCarCrazeBonusGame::~cCarCrazeBonusGame()
{
}

// cCarCrazeBonusGame::Begin(int)  (OG FUN_00498310, PS2 Begin__18cCarCrazeBonusGameFi) -- start at difficulty
// `arg`: base begin, then per-difficulty drop distance @+0x68 + count @+0x58 (180/10 hard, 240/8 easy), f70=5,
// mirror @+0x64=f68, f94=1. Body-confirmed vs OG bytes. Twin of the other worlds' Begin.
void cCarCrazeBonusGame::Begin(int arg)
{
    cBonusGameManager::Begin(arg);
    if (arg != 0) {
        f68 = 180.0f;
        count = 10;
    } else {
        f68 = 240.0f;
        count = 8;
    }
    f70 = 5;
    f64 = f68;
    f94 = 1;
}

// cCarCrazeBonusGame::Restart()  (OG FUN_00498360, PS2 0x315ac0) -- chain to the base Restart, then set the
// per-world pickup count + drop distance by the difficulty flag (this+0x7c).
void cCarCrazeBonusGame::Restart()
{
    cBonusGameManager::Restart();
    if (f7c != 0) {
        f68 = 180.0f;
        count = 10;
    } else {
        f68 = 240.0f;
        count = 8;
    }
    f70 = 5;
    f64 = f68;
    f94 = 1;
}

// cCarCrazeBonusGame::LoadTextures()  (OG FUN_004983b0, PS2 0x315b30) -- base LoadTextures, then load the two
// "power crystals" HUD indicator textures into texA(+0x84)/texB(+0x80) via the renderer.
void cCarCrazeBonusGame::LoadTextures()
{
    cBonusGameManager::LoadTextures();
    texA = gpRenderer->LoadTexture("Game Data\\HUD\\Bonus Games\\PC\\power crystals full.tga", 0, -1, 1, 1);
    texB = gpRenderer->LoadTexture("Game Data\\HUD\\Bonus Games\\PC\\power crystals grey.tga", 0, -1, 1, 1);
}

// cCarCrazeBonusGame::ProcessPickup(pickup)  (PS2 0x315ba0, 0x90 B -- same size and body as cMarsBonusGame::ProcessPickup;
// the PC linker ICF-folded the three onto 0x004984f0, which LOMBonusGame.cpp owns -- no row of its own).
// When a pickup with state==1 is collected and the per-world count isn't full, bump the collected counter,
// collect it, and notify the owner.
void cCarCrazeBonusGame::ProcessPickup(void *pickupV)
{
    cBonusPickup *pickup = (cBonusPickup *)pickupV;
    if (f78 < f70 && pickup->state == 1) {
        if (((cBonusPickup *)pickup)->IgnoreRacerCollision() == 0) {
            f78 = f78 + 1;
            pickup->SetState(2, 0, 0);
            objRef->StartSound();
        }
    }
}