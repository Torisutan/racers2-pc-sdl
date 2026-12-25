#ifndef LR2_EDGECONTROLDATA_H
#define LR2_EDGECONTROLDATA_H

// sEdgeControlData — one decoded control frame: 4 masks (current buttons, button rising-edge, analog-
// direction, analog rising-edge). PS2 oracle (Control Generic.cpp):
//   sEdgeControlData::CalculateEdgeValues(cControlData&)       PS2 0x21f260 / PC FUN_004b92b0 (REIMPL floor)
//   sEdgeControlData::MergeControlData(const sEdgeControlData&) PS2 0x21f390 / PC FUN_004b9370 (DONE)
// Unified 2026-07-19 (was defined 2x: ControlGeneric.h owner with a CalculateEdgeValues(uchar*) signature,
// and a SecondaryControls.cpp thin `Process(sCtrlReadBuf*)` view). The oracle attests the arg is a
// cControlData&; the PC CalculateEdgeValues body reads it as a raw byte frame (one-pointer ABI, so every
// call site is byte-identical whether typed cControlData& / uchar* / sCtrlReadBuf*). Trust-the-oracle sig.
struct cControlData;   // forward (oracle CalculateEdgeValues param; full model lives in LegoRacer.cpp)

struct sEdgeControlData {
    // [inferred] Cleared on construction: cLegoRacer's ctor 0x004484b0 zeroes both of its frames, last mask first,
    // and so do the frames in cLegoCheatDetector::Update and cMenuManager::UpdateLeftRightMenuItems 0x00422b30.
    sEdgeControlData() { buttons = buttonEdge = analog = analogEdge = 0; }
    void Clear() { buttons = buttonEdge = analog = analogEdge = 0; }   // cLegoRacer::UpdateObject 0x00448fc0
    int buttons;           // [0] current button mask (int, not unsigned: KeyboardPauseButtonPressed 0x0042b319 reads a
                           //     byte of the next one with movsx)
    int buttonEdge;        // [1] button rising-edge mask
    int analog;            // [2] analog-direction flag mask
    int analogEdge;        // [3] analog rising-edge mask

    void MergeControlData(const sEdgeControlData &o);   // FUN_004b9370 (PS2 0x21f390)
    void CalculateEdgeValues(cControlData &raw);        // FUN_004b92b0 (PS2 0x21f260)
};

#endif // LR2_EDGECONTROLDATA_H
