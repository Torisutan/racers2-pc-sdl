// NPC.cpp -- the tables of the story characters: how they speak, who they are and which of them each world holds.
// Data only, as on the PS2 (names from LR2.MAP, except gJibberInfo's prefix).

#include "NPC.h"
#include "MathsConstants.h"   // TWOPI: this compiland's copy is 0x00570c50

// number of sounds, sound name, file name
sJibberInfo gJibberInfo[6] =   // 0x005436e0
{
    { 7, "JibberBerg", "Berg\\berg" },
    { 10, "JibberGenFemale", "Generic Females\\Genf3" },
    { 8, "JibberGenMale", "Generic Men\\Genmn1" },
    { 10, "JibberMartian", "Martians\\Alien" },
    { 10, "JibberWarrior", "Warrior\\War" },
    { 6, "JibberAngry", "Generic Men\\Angry" },
};

// name string, face, jibber category, name, car
sNPCInfo NPCInfo[63] =   // 0x00543728
{
    { 333, 81, 2, "sparky", -2 },
    { 487, -1, 2, "mr cunningham", -2 },
    { 488, 52, 1, "pippin", -2 },
    { 489, -1, 2, "baron rosso", -2 },
    { 226, 56, 2, "johnny thunder", -2 },
    { 490, -1, 3, "cassiopeia", -2 },
    { 491, -1, 2, "mac", -2 },
    { 492, -1, 2, "frankie solido", -2 },
    { 210, 65, 2, "workman2", 6 },
    { 205, 63, 2, "postman", 5 },
    { 206, 62, 2, "fireman", 4 },
    { 207, 64, 2, "policeman", 0 },
    { 204, 67, 2, "workman1", 3 },
    { 211, 69, 2, "workman3", 3 },
    { 203, 66, 2, "professor", -1 },
    { 212, 68, 2, "foreman", -1 },
    { 208, 60, 2, "doctor", -1 },
    { 209, 61, 1, "nurse", -1 },
    { 213, 59, 2, "lighthouse keeper", -1 },
    { 214, 71, 1, "Jan", -1 },
    { 215, 72, 1, "Gillian", -1 },
    { 216, 73, 1, "Suzie", -1 },
    { 217, 70, 2, "Steve", 1 },
    { 218, 78, 2, "generic male1", -1 },
    { 219, 79, 2, "generic male2", -1 },
    { 220, 80, 2, "generic male3", -1 },
    { 221, 75, 1, "generic female1", -1 },
    { 222, 76, 1, "generic female2", -1 },
    { 223, 77, 1, "generic female3", -1 },
    { 224, 58, 2, "coastguard", 2 },
    { 493, 74, 2, "fisherman", -1 },
    { 494, 57, 2, "sam sanister", 15 },
    { 495, 53, 2, "slyboots", 16 },
    { 496, 51, 2, "achu", 18 },
    { 497, 54, 2, "tribesman1", 21 },
    { 498, 55, 2, "tribesman2", 19 },
    { 225, 50, 1, "alexis sanister", 20 },
    { 499, 99, 2, "mike", 17 },
    { 500, 89, 0, "", -1 },
    { 501, 86, 2, "eskimo1", 7 },
    { 502, 87, 2, "eskimo2", 8 },
    { 503, 85, 2, "ross", 11 },
    { 504, 84, 2, "crystal", 13 },
    { 505, 83, 2, "cosmo", 9 },
    { 506, 88, 2, "scooter", 12 },
    { 263, 82, 2, "arctic doc", 10 },
    { 265, 94, 3, "rigel", 23 },
    { 262, 93, 2, "bb", 24 },
    { 507, 92, 2, "doc", 25 },
    { 264, 90, 3, "vega", 30 },
    { 266, 91, 3, "altair", 27 },
    { 508, 97, 3, "scientist", 28 },
    { 509, 98, 3, "antares", 29 },
    { 510, 95, 2, "rocket racer", 37 },
    { 511, -1, 4, "lightor", 42 },
    { 512, 96, 4, "warrior", 44 },
    { 513, -1, 4, "halloween", 41 },
    { 514, -1, 4, "xmas2", 38 },
    { 515, -1, 4, "beige racer", 39 },
    { 516, -1, 4, "xmas1", 40 },
    { 517, -1, 4, "green racer", 43 },
    { -1, -1, 2, "", -1 },
    { -1, -1, 2, "", -1 },
};

// The characters of each world, as rows of NPCInfo; row 0 is Sparky.
int SandyNPCs[27] = {
    0, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22,
    23, 24, 25, 26, 27, 28, 29, 30, 38, 60, 46
};   // 0x00543c14
int NumSandyNPCs = sizeof(SandyNPCs) / sizeof(SandyNPCs[0]);   // 0x00543c80
int ArcticNPCs[9] = { 0, 38, 39, 40, 41, 42, 43, 44, 45 };   // 0x00543c84
int NumArcticNPCs = sizeof(ArcticNPCs) / sizeof(ArcticNPCs[0]);   // 0x00543ca8
int DinoNPCs[8] = { 0, 31, 32, 33, 34, 35, 36, 37 };   // 0x00543cac
int NumDinoNPCs = sizeof(DinoNPCs) / sizeof(DinoNPCs[0]);   // 0x00543ccc
int MarsNPCs[8] = { 0, 46, 47, 48, 49, 50, 51, 52 };   // 0x00543cd0
int NumMarsNPCs = sizeof(MarsNPCs) / sizeof(MarsNPCs[0]);   // 0x00543cf0
int XalaxNPCs[16] = { 0, 54, 55, 56, 57, 58, 59, 60, 38, 46, 53, 8, 9, 10, 11, 31 };   // 0x00543cf4
int NumXalaxNPCs = sizeof(XalaxNPCs) / sizeof(XalaxNPCs[0]);   // 0x00543d34
int SecondaryNPCs[1] = { 0 };   // 0x00570c54
int NumSecondaryNPCs = sizeof(SecondaryNPCs) / sizeof(SecondaryNPCs[0]);   // 0x00543d38
