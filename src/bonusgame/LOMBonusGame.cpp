// LOM Bonus Game.cpp — cMarsBonusGame (the Mars-world bonus game). PS2 __vt @0x0039f0d0.
// PC vtable 0x005346ac; pickup model bonus_mars.md2. Backend base.

#include "BonusGames.h"
#include "BonusGamePickups.h"   // cBonusPickup::IgnoreRacerCollision 0x00496430 (plan row 39)
#include "MathsConstants.h"

// cMarsBonusGame::cMarsBonusGame()  (OG FUN_00498420, 0x1c) -- base-construct, install the vtable, point
// modelPath at the Mars pickup model.
cMarsBonusGame::cMarsBonusGame()
{
    modelPath = "game data\\common\\models\\pickups\\bonus_mars.md2";
}

// cMarsBonusGame::~cMarsBonusGame()  (OG FUN_00498460, 0xb) -- trivial dtor: reset vptr, tail-chain to the
// base dtor. MSVC also emits the scalar-deleting dtor `??_G` (OG FUN_00498440).
cMarsBonusGame::~cMarsBonusGame()
{
}

// cMarsBonusGame::Begin(int)  (OG FUN_00498470, PS2 cMarsBonusGame::Begin(int) 0x315cd0) -- start the Mars bonus
// game at the given difficulty: run the base begin/reset, set the drop distance (@+0x68) by difficulty (240 hard
// / 300 easy), then the fixed pickup count(@+0x58)=10, mirror the distance into @+0x64, and set @+0x70=5 / @+0x94=1.
// Body-confirmed vs PS2 0x315cd0 (same base call, same difficulty branch + fields). vtable slot 21.
void cMarsBonusGame::Begin(int arg)
{
    cBonusGameManager::Begin(arg);
    if (arg != 0)
        f68 = 240.0f;
    else
        f68 = 300.0f;
    count = 10;
    f64 = f68;
    f70 = 5;
    f94 = 1;
}

// cMarsBonusGame::Restart()  (OG FUN_004984c0, PS2 0x315d40) -- base Restart, then the pickup count. The
// difficulty branch is present but both arms set count=10 (copy-paste of the other worlds' Restart), so the
// OG keeps a dead `mov [f7c]; test` -- reproduced verbatim.
void cMarsBonusGame::Restart()
{
    cBonusGameManager::Restart();
    if (f7c != 0) {
        count = 10;
    } else {
        count = 10;
    }
    f70 = 5;
    f64 = f68;
    f94 = 1;
}

// cMarsBonusGame::LoadTextures()  (PS2 0x315da0; the linker folded it onto cCarCrazeBonusGame's 0x004983b0)
void cMarsBonusGame::LoadTextures()
{
    cBonusGameManager::LoadTextures();
    texA = gpRenderer->LoadTexture("Game Data\\HUD\\Bonus Games\\PC\\power crystals full.tga", 0, -1, 1, 1);
    texB = gpRenderer->LoadTexture("Game Data\\HUD\\Bonus Games\\PC\\power crystals grey.tga", 0, -1, 1, 1);
}

// cMarsBonusGame::ProcessPickup(pickup)  (OG FUN_004984f0, PS2 0x315e10) -- when a pickup with state==1 is
// collected and the per-world count isn't full, bump the collected counter, collect it, and notify the owner.
void cMarsBonusGame::ProcessPickup(void *pickupV)
{
    cBonusPickup *pickup = (cBonusPickup *)pickupV;
    if (f78 < f70 && pickup->state == 1) {
        if (((cBonusPickup *)pickup)->IgnoreRacerCollision() == 0) {
            f78 = f78 + 1;
            pickup->SetState(2, 0, 0);   // t300: was Collect(int,int,int) -- see BonusGames.h
            objRef->StartSound();
        }
    }
}
