#ifndef LR2_NPC_H
#define LR2_NPC_H
#include "LayoutCheck.h"

// NPC.cpp -- the NPC data tables (LR2.MAP: JibberInfo, NPCInfo ... found in NPC.cpp).

// JibberInfo -- per-category jibber sound names, 6 records x 12 bytes {count, fmtName, altName}.
// LR2.MAP:20701 `00382BE0 00000048 .data JibberInfo (NPC.cpp)`: 0x48 = 6 * 12. Rows: 0 Berg, 1 GenFemale,
// 2 GenMale, 3 Martian, 4 Warrior, 5 Angry. Field names [inferred] from their uses: cNPCTextManager::LoadNPCs
// (PS2 0x277eb0) loops `count` sounds, formats the sound name from +4 and the .vag path from +8.
struct sJibberInfo {
    int   count;      // +0x00
    const char *fmtName;    // +0x04  sound-name stem ("%s%d" with the 1-based index)
    const char *altName;    // +0x08  .vag path stem
};
extern sJibberInfo gJibberInfo[6];   // 0x005436e0  [LR2.MAP `JibberInfo`]

// NPCInfo -- one record per NPC, stride 0x14. LR2.MAP:20732 `00382E20 000004EC .data NPCInfo (NPC.cpp)`:
// 0x4ec = 63 * 0x14. PC start 0x00543728 (the confirmed global sibling); the retail records read
// {0x14d, 0x51, 2, -> "sparky", -2}, {0x1e7, -1, 2, -> "mr cunningham", -2}, ... Replaces the per-TU
// views `gNPCInfoTable` @0x00543730 (NPCText.cpp, TextBox.cpp), which started 8 bytes in, at jibberBit.
// Field names [inferred] except jibberBit (indexes gJibberInfo's category bits: cNPCTextManager::LoadNPCs).
struct sNPCInfo {
    int   field_00;   // +0x00  [inferred]
    int   field_04;   // +0x04  [inferred] (-1 on some NPCs)
    int   jibberBit;  // +0x08  jibber category bit (-1 = none)
    const char *name;       // +0x0c  [inferred] lower-case NPC name ("sparky", "pippin", ...)
    int   field_10;   // +0x10  [inferred]
};
LR2_CHECK(sizeof(sNPCInfo) == 0x14);
extern sNPCInfo NPCInfo[63];   // 0x00543728  [LR2.MAP `NPCInfo`]

// The characters of each world, as rows of NPCInfo (LR2.MAP names).
extern int SandyNPCs[27];   // 0x00543c14
extern int NumSandyNPCs;   // 0x00543c80
extern int ArcticNPCs[9];   // 0x00543c84
extern int NumArcticNPCs;   // 0x00543ca8
extern int DinoNPCs[8];   // 0x00543cac
extern int NumDinoNPCs;   // 0x00543ccc
extern int MarsNPCs[8];   // 0x00543cd0
extern int NumMarsNPCs;   // 0x00543cf0
extern int XalaxNPCs[16];   // 0x00543cf4
extern int NumXalaxNPCs;   // 0x00543d34
extern int SecondaryNPCs[1];   // 0x00570c54
extern int NumSecondaryNPCs;   // 0x00543d38

#endif // LR2_NPC_H
