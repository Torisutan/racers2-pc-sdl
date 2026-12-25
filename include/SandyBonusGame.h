// Sandy Bonus Game.cpp -- globals of this compiland (cSandyBonusGame itself lives in BonusGames.h).

#ifndef LR2_SANDYBONUSGAME_H
#define LR2_SANDYBONUSGAME_H

// The per-route NPC-text-type table StatePickingUp indexes (.rdata). TODO: likely LR2.MAP `MyNPCs`
// (Sandy Bonus Game.cpp .rodata, 28 B) -- not yet confirmed as its PC twin, so the name stays repo-local.
extern const int MyNPCs[7];   // 0x00534760

// UpdateMapHUDItems loads PI from this compiland's own .rdata copy (see the .cpp note).

#endif // LR2_SANDYBONUSGAME_H
