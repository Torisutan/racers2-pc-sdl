#ifndef LR2_OBJECTCONTROLINLINE_H
#define LR2_OBJECTCONTROLINLINE_H

// The inline body of the cObjectControl constructor (0x00404150, 0x82 bytes; PS2 __ct__14cObjectControlFiiiiUciUciii
// 0x002172b0). Evidence that it was inline: cGameManager::InitialiseObject 0x00407250 folds it to a constant where the PS2
// twin calls it, and the one shared copy lies among unrelated game code, not in Object Control.cpp's range.
// NOT EXPLAINED: seven functions in other compilands (cClouds, cWaterSheet, cScriptActor::Initialise...) call it although
// VC6 would expand it there. So the body has its own header [our arrangement, not attested], included only where retail
// folds or emits it. Open item objcontrol-ctor-visibility.
//
// Bit 0 = p4, 1 = p1, 2 = p3, 3 = p2, 4 = p6, 5..12 = p5, 13..20 = p7, 22 = p8, 23 = p9, 25 = p10; the others are 0.
#include "ObjectControlWord.h"

inline cObjectControl::cObjectControl(int p1, int p2, int p3, int p4, unsigned char p5,
                                      int p6, unsigned char p7, int p8, int p9, int p10)
{
    active = p4;
    flag1 = p1;
    sleepUpdate = p3;
    sleepRender = p2;
    editorSleepAll = p6;
    layer = p5;
    flags13_20 = p7;
    flag21 = 0;
    flag22 = p8;
    flag23 = p9;
    flag24 = 0;
    flag25 = p10;
    flags26_27 = 0;
    flags28_31 = 0;
}

#endif // LR2_OBJECTCONTROLINLINE_H
