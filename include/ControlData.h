#ifndef LR2_CONTROLDATA_H
#define LR2_CONTROLDATA_H
#include "LayoutCheck.h"

// cControlData -- one raw controller frame, 4 bytes. LAYOUT FROM THE PS2 ORACLE: cControlData::ClearData
// (PS2 0x21ccb0) zeroes bytes [2],[3] in a 2-step loop, then [0] and [1]; SetAxis (0x00448750) stores the
// scaled axis at [axis + 2]. All three are header inlines: Lego Racer.cpp and Camera.cpp expand the constructor and
// ClearData and call SetAxis, the AI objects call ClearData, Car.cpp and Bonus Games Common.cpp expand all of it
// (one word store and two byte stores).
// Member names [inferred].
struct cControlData {
    union {
        unsigned char m_buttons[2];   // +0x00  digital button bytes
        // CarAI sets individual bits of byte 1. LegoCar::UpdateObject reads the drive and brake bits.
        struct {
            unsigned char otherButtons;
            unsigned char accelerate : 1;
            unsigned char brake : 1;
            unsigned char reverse : 1;
            unsigned char useWeapon : 1;
            unsigned char flag4 : 1;
            unsigned char otherDrivingButtons : 3;
        } m_driving;
    };
    signed char   m_axis[2];      // +0x02  analog axes, [-127, 127]
    // Cleared on construction (owner ruling 22.12.2026): the cLegoRacer ctor 0x004484b0, FlyCamera 0x004bade0 and
    // the AI object ctors run ClearData's body, or call it, on every new frame.
    cControlData() { ClearData(); }
    void ClearData()                   // 0x00427470, PAL 0x0021ccb0
    {
        for (int i = 0; i < 2; ++i)
            SetAxis(i, 0.0f);
        m_buttons[0] = 0;
        m_buttons[1] = 0;
    }
    void SetAxis(int axis, float v)    // 0x00448750, PAL 0x002091b0
    {
        if (v < -1.0f)
            v = -1.0f;
        else if (v > 1.0f)
            v = 1.0f;

        m_axis[axis] = (char)(v * 127.0f);
    }
    // Both [inferred], always inlined: sEdgeControlData::CalculateEdgeValues 0x004b92b0 (PS2 0x0021f260) and
    // cBonusGameManager::StatePressWhenReady 0x00497300 pack the two button bytes the same way.
    unsigned GetButtons() const { return (m_buttons[0] << 8) | m_buttons[1]; }
    // [inferred] name: cLegoRacer::UpdateObject on PS2 (0x00289b34) shifts byte 1 down before it masks one bit.
    int GetDrivingButton(int bit) const { return (m_buttons[1] >> bit) & 1; }
    float GetAxis(int axis) const { return (float)m_axis[axis] * (1.0f / 127.0f); }
    // Set or clear one driving button bit (byte 1). NAME AND SIGNATURE [inferred] -- no LR2.MAP symbol (always
    // inlined). Evidence is PC codegen only (lever flagged in journal aibits-unmerged): consecutive bit writes in
    // the OG are separate read-modify-write byte stores chained through registers (cBonusAIObject::Recovering
    // 0x004554e0: mov dl,[+0x5d]; or dl,bl; mov [..],dl; and cl,0xfd; ...; the `1` shared with another store).
    // Plain bitfield or |=/&= statements are merged into one store by VC6; this inline keeps them apart.
    void SetButton(unsigned char mask, int on)
    {
        if (on)
            m_buttons[1] |= mask;
        else
            m_buttons[1] &= ~mask;
    }
};
LR2_CHECK(sizeof(cControlData) == 4);

#endif
