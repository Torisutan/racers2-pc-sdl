// Adventurers Bonus Game.cpp — cAdventurersBonusGame (the Adventurers/dino bonus game). PS2 __vt @0x0039f210.
// PC vtable 0x00534334; pickup model bonus_dino.md2 (confirmed by decoding the PS2 ctor's model load).
// Backend base.

#include "BonusGames.h"
#include "BonusGamePickups.h"   // cBonusPickup::IgnoreRacerCollision 0x00496430
#include "MathsConstants.h"
#include "MiniFigConstants.h"

// The barrel HUD indicator LoadTextures() opens is. The TEXT
// matters at runtime: this file used to pass "Game Data\HUD\Bonus Games\PC\barrel1.tga", and the
// substring "barrel1" occurs 0 times in the whole image -- the OG pushes 0x00549250 ("barrel.tga") at
// 0x004955a6, read straight out of the retail bytes. Repo-local name, like every pooled literal here.

// cAdventurersBonusGame::cAdventurersBonusGame()  (OG FUN_00495480, 0x1c) -- base-construct, install vtable,
// point modelPath at the pickup model.
cAdventurersBonusGame::cAdventurersBonusGame()
{
    modelPath = "game data\\common\\models\\pickups\\bonus_dino.md2";
}

// cAdventurersBonusGame::~cAdventurersBonusGame()  (OG FUN_004954e0, 0xb) -- trivial dtor (+ ??_G @FUN_004954c0).
cAdventurersBonusGame::~cAdventurersBonusGame()
{
}

// cAdventurersBonusGame::Begin(int)  (OG FUN_004954f0, PS2 Begin__21cAdventurersBonusGameFi) -- start at
// difficulty `arg`: base begin, then per-difficulty drop distance @+0x68 + count @+0x58 (270/8 hard, 330/6 easy),
// f70=5, mirror @+0x64=f68, f94=1. Body-confirmed vs OG bytes. Twin of the other worlds' Begin.
void cAdventurersBonusGame::Begin(int arg)
{
    cBonusGameManager::Begin(arg);
    if (arg != 0) {
        f68 = 270.0f;
        count = 8;
    } else {
        f68 = 330.0f;
        count = 6;
    }
    f70 = 5;
    f64 = f68;
    f94 = 1;
}

// cAdventurersBonusGame::Restart()  (OG FUN_00495540, PS2 0x3173e0) -- base Restart, then per-world count +
// drop distance by the difficulty flag (this+0x7c).
void cAdventurersBonusGame::Restart()
{
    cBonusGameManager::Restart();
    if (f7c != 0) {
        f68 = 270.0f;
        count = 8;
    } else {
        f68 = 330.0f;
        count = 6;
    }
    f70 = 5;
    f64 = f68;
    f94 = 1;
}

// cAdventurersBonusGame::LoadTextures()  (OG FUN_00495590, PS2 0x317450) -- base LoadTextures, then load the
// two "barrel" HUD indicator textures into texA(+0x84)/texB(+0x80). OG strings @0x549250 / @0x549224.
void cAdventurersBonusGame::LoadTextures()
{
    cBonusGameManager::LoadTextures();
    texA = gpRenderer->LoadTexture("Game Data\\HUD\\Bonus Games\\PC\\barrel.tga", 0, -1, 1, 1);
    texB = gpRenderer->LoadTexture("Game Data\\HUD\\Bonus Games\\PC\\barrel0.tga", 0, -1, 1, 1);
}

// cAdventurersBonusGame::ProcessPickup(pickup)  (PS2 0x3174c0, 0x90 B -- same size and body as cMarsBonusGame::ProcessPickup;
// the PC linker ICF-folded the three onto 0x004984f0, which LOMBonusGame.cpp owns -- no row of its own).
// When a pickup with state==1 is collected and the per-world count isn't full, bump the collected counter,
// collect it, and notify the owner.
void cAdventurersBonusGame::ProcessPickup(void *pickupV)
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