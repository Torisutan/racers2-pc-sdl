#ifndef LR2_LEGOCONTROLLERMAPPINGS_H
#define LR2_LEGOCONTROLLERMAPPINGS_H
#include "LayoutCheck.h"

// Header name [inferred]: the type's ctor lives in Game Control.cpp (LR2.MAP); it is embedded by value in
// sGameData (+0xb4, two records -- cGameManager's ctor builds them at this+0x130+0xb4 = +0x1e4), so it
// needs a header of its own that GameData.h can include.

// sLegoControllerMappings -- the per-device button-binding record. **THE LAYOUT IS PINNED BY TWO
// INDEPENDENT FUNCTIONS, NOT INFERRED FROM EITHER ALONE.** SetDefaultControllerMappings (just below, already
// reconstructed) writes exactly the COMPLEMENT of what the constructor clears: it fills the three-int header
// at +0x00/+0x04/+0x08 -- which the ctor pointedly does NOT touch -- and then walks the SAME three arrays at
// the SAME offsets with the SAME counts (9 at +0x1c, 9 at +0x64, 2 at +0x0c), all 8-byte stride. Its highest
// field is p[0x2a] = +0xa8, giving sizeof 0xac, and cGameManager's ctor constructs an array of TWO of these
// at this+0x1e4 with `add ebx,0xac` -- so the size is confirmed from a third function again.
// Type of the LR2.MAP signature cPS2Input::GetNextDevice(unsigned int, eDeviceType). 1 is the keyboard and 3 the joypad
// (cControllerConfig). Enumerator spellings are [inferred].
enum eDeviceType { DEVICE_TYPE_0 = 0, DEVICE_TYPE_KEYBOARD = 1, DEVICE_TYPE_2 = 2, DEVICE_TYPE_JOYPAD = 3 };

struct sLegoControllerMappings {
    int m_player;        // +0x00  \ the three-int header: written by SetDefaultControllerMappings,
    int m_device;        // +0x04  | deliberately left UNINITIALISED by the constructor
    int m_enabled;       // +0x08  /
    // One binding: a joypad axis direction, or a button or key. The type name is attested by
    // cControllerConfig::GetUnicodeStringFromMapping(eDeviceType, const sLegoControllerMappings::sMapping &).
    // Member names [inferred].
    struct sMapping {
        int axis;        // +0x00  0 = none, else 1 + an AxisLookupTable entry
        int button;      // +0x04  joypad button or DirectInput key code
        sMapping() : axis(0), button(0) {}
        // [inferred] cControllerConfig::Update 0x00415ae0 compares the button first, then the axis.
        int operator==(const sMapping &other) const { return button == other.button && axis == other.axis; }
    };
    sMapping m_pair[2];       // +0x0c
    sMapping m_action[9];     // +0x1c  keyboard bindings
    sMapping m_altAction[9];  // +0x64  joypad bindings
    // Header inline (LR2.MAP __ct__23sLegoControllerMappingsFv is multidef): cControllerConfig's ctor 0x00415760
    // expands its three loops in place, while cGameManager's ctor 0x00406fa0 calls the out-of-line COMDAT
    // copy 0x004071f0 (Game Control.obj) once per element.
    sLegoControllerMappings() {}   // 0x004071f0
    void MapController(struct cController *controller);   // 0x0040ad60 (PS2 0x00324cf0, Game Data.cpp)
    // Port: the gamepad that drives for this player, connected or not; -1 = none. Without a choice in the menu it is the one with the player's number.
    int  GetGamepad() const;
    void MapGamepad(struct cController *controller) const;
};
LR2_CHECK(sizeof(sLegoControllerMappings) == 0xac);

#endif
