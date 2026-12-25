#ifndef LR2_GAMELOOPTIMECONTROLLER_H
#define LR2_GAMELOOPTIMECONTROLLER_H

// cGameLoopTimeController — the fixed-timestep frame pacer (Object Control.cpp; PC 0x4a3810/0x4a3840).
class cGameLoopTimeController {
public:
    unsigned int m_f0, m_f1, m_f2, m_f3, m_f4;         // +0x00..+0x10  timing accumulators (reset by ResetTimer)

    // Inline: the function static below calls ResetTimer directly, and its exit thunk runs an empty body (0x004038d0).
    cGameLoopTimeController(int mode) { ResetTimer(mode); }
    ~cGameLoopTimeController() {}

    // LR2.MAP names its two statics init and LoopTimeControl
    static cGameLoopTimeController &GetLoopTimeController()
    {
        static cGameLoopTimeController LoopTimeControl(0);
        return LoopTimeControl;
    }

    void ResetTimer(int mode);                // 0x004a3810 (the real void-method body; TimeController.cpp)
    int  UpdateNewFrame(float &delta);        // 0x004a3840 (PS2 0x00216f60; nonzero while frames remain)
};

#endif // LR2_GAMELOOPTIMECONTROLLER_H
