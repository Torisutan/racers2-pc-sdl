#ifndef LR2_OBJECTCONTROLWORD_H
#define LR2_OBJECTCONTROLWORD_H

// cObjectControl -- the packed control word at the head of every spawn record (PS2 Object Control.cpp). Unified
// 15.12.2026 from four TU-local copies (ObjectControl, LegoBrickUtils, LegoCar, ScriptActor). Split out so that
// InitCObject.h can use it without the cObject spine. Parameter order: see the body in LegoBrickUtils.cpp.
struct cObjectControl {
    // Bit layout from the ctor (PC 0x00404150, PS2 0x002172b0), which stores every field in this order. Field names
    // [inferred].
    unsigned int active : 1;
    unsigned int flag1 : 1;
    unsigned int sleepUpdate : 1;
    unsigned int sleepRender : 1;
    unsigned int editorSleepAll : 1;
    unsigned int layer : 8;
    unsigned int flags13_20 : 8;
    unsigned int flag21 : 1;
    unsigned int flag22 : 1;
    unsigned int flag23 : 1;
    unsigned int flag24 : 1;
    unsigned int flag25 : 1;
    unsigned int flags26_27 : 2;
    unsigned int flags28_31 : 4;

    // The fields as one number, as the descriptors in the program and in the world files hold them: bit 0 is `active`,
    // whatever way the compiler lays out bit fields.
    unsigned int GetWord() const
    {
        return (unsigned int)(active | flag1 << 1 | sleepUpdate << 2 | sleepRender << 3 | editorSleepAll << 4 | layer << 5 | flags13_20 << 13 |
               flag21 << 21 | flag22 << 22 | flag23 << 23 | flag24 << 24 | flag25 << 25 | flags26_27 << 26) |
               (unsigned int)flags28_31 << 28;
    }
    void SetWord(unsigned int word)
    {
        active = word & 1;
        flag1 = word >> 1 & 1;
        sleepUpdate = word >> 2 & 1;
        sleepRender = word >> 3 & 1;
        editorSleepAll = word >> 4 & 1;
        layer = word >> 5 & 0xff;
        flags13_20 = word >> 13 & 0xff;
        flag21 = word >> 21 & 1;
        flag22 = word >> 22 & 1;
        flag23 = word >> 23 & 1;
        flag24 = word >> 24 & 1;
        flag25 = word >> 25 & 1;
        flags26_27 = word >> 26 & 3;
        flags28_31 = (unsigned char)(word >> 28) & 0xfu;
    }

    // The PS2 callers give only the first one or two arguments; cObject::cObject 0x004a2e20
    // gives none for its two words (PS2 0x00215d50 has the constructor expanded there twice, every field 0).
    cObjectControl(int p1 = 0, int p2 = 0, int p3 = 0, int p4 = 0, unsigned char p5 = 0,
                   int p6 = 0, unsigned char p7 = 0, int p8 = 0, int p9 = 0, int p10 = 0);   // 0x00404150

    // [inferred] name: the update-bit twin of the MAP-attested cObjectControl::SetSleepingRender(int).
    // Same "store only on change" test, seen inlined in cCinematicCamera and cLapTimerManager::GetLapTimer.
    void SetSleepingUpdate(int sleep)
    {
        if (sleepUpdate != (unsigned int)sleep)
            sleepUpdate = (unsigned int)sleep & 1;
    }

    // MAP-attested SetSleepingRender__14cObjectControlFi. Body from the copies inlined in
    // cWeaponIcespikes::DeactivateWeapon (PC 0x00486030, PS2 0x00363410).
    void SetSleepingRender(int sleep)
    {
        if (sleepRender != (unsigned int)sleep) {
            sleepRender = (unsigned int)sleep & 1;
            if (!sleepRender)
                flag25 = 1;
        }
    }

    // [inferred] name: the same setter for the wake request. cObjectList::MoveRenderObjectsToSubFrame 0x004aa7b0 tests
    // the bit, then runs the setter, which tests it again (PS2 0x00218c30 shows both tests too).
    void SetFlag25(int value)
    {
        if (flag25 != (unsigned int)value)
            flag25 = (unsigned int)value & 1;
    }

    // [inferred] name: the same setter for bit 0. cObjectList::ReInitialiseAllObjects 0x004a35f0 reads the word once for
    // its own tests and again here, as an inlined member call does.
    void SetActive(int value)
    {
        if (active != (unsigned int)value)
            active = (unsigned int)value & 1;
    }

    // [inferred] name: the same setter for bit 1, inlined after the two above in DeactivateWeapon.
    void SetFlag1(int value)
    {
        if (flag1 != (unsigned int)value)
            flag1 = (unsigned int)value & 1;
    }

    // [inferred] name and inline form: cPassiveForceObject::ForceObjectIsSleeping 0x004cd820 forms the address of
    // the control word before reading it, as an inlined member call does; PS2 tests the same two bits.
    int IsSleeping() const { return (int)(flag1 | editorSleepAll); }

    // [inferred] name and inline form. The field is a byte: LR2.MAP's cObjectControl ctor takes two unsigned
    // chars (FiiiiUciUciii), the layer and this one. Stored through this member, cLegoCarBrick::InitialiseObject
    // 0x0043f920 is byte-identical; stored directly it is not.
    void SetFlags13_20(unsigned char value) { flags13_20 = value; }

    // [inferred] name and inline form: cGameManager::LoadFoyer 0x004096e8 and cSecondaryManager::InitialiseObject
    // 0x004272f8 form the address of the control word before they set the bit.
    void SetFlag22(int value) { flag22 = (unsigned int)value & 1; }

    unsigned int GetEditorSleepAll();   // 0x004a3140 (PS2 0x002165c0)
    void         SetEditorSleepAll(int sleep);   // LR2.MAP, unused; return type [inferred]
    void         FlipEditorSleepAll();   // LR2.MAP, unused; return type [inferred]
    void         AdjustStateForGame();  // 0x004a3150 (PS2 0x002165d0)
};

// 0x00404150, PS2 __ct__14cObjectControlFiiiiUciUciii 0x002172b0.
// Bit 0 = p4, 1 = p1, 2 = p3, 3 = p2, 4 = p6, 5..12 = p5, 13..20 = p7, 22 = p8, 23 = p9, 25 = p10; the others are 0.
inline cObjectControl::cObjectControl(int p1, int p2, int p3, int p4, unsigned char p5,
                                      int p6, unsigned char p7, int p8, int p9, int p10)
{
    active = (unsigned int)p4 & 1;
    flag1 = (unsigned int)p1 & 1;
    sleepUpdate = (unsigned int)p3 & 1;
    sleepRender = (unsigned int)p2 & 1;
    editorSleepAll = (unsigned int)p6 & 1;
    layer = p5;
    flags13_20 = p7;
    flag21 = 0;
    flag22 = (unsigned int)p8 & 1;
    flag23 = (unsigned int)p9 & 1;
    flag24 = 0;
    flag25 = (unsigned int)p10 & 1;
    flags26_27 = 0;
    flags28_31 = 0;
}

#endif // LR2_OBJECTCONTROLWORD_H
