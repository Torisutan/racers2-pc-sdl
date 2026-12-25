// DInputGuids.cpp -- storage for the DirectInput 8 GUIDs this game references.
//
// WHY THIS TU EXISTS. src/dinput referenced its GUIDs by RAW ADDRESS (`*(const GUID *)0x005383c8`),
// which is an address unmapped in the standalone build. The obvious fix -- name the SDK constants --
// does not link here: tools/build_link.py passes every .obj DIRECTLY to link.exe with /NODEFAULTLIB and
// NO import libraries, so `dxguid.lib` is never consulted and each GUID would become a NEW unresolved
// external. Referencing them would have moved the burn-down the wrong way.
//
// INITGUID is the standard escape: <initguid.h> redefines DEFINE_GUID to emit a DEFINITION rather than
// an `extern` declaration, so including <dinput.h> after it gives this TU real storage for every
// DirectInput GUID. Net effect on the metric: ZERO (defined, so never unresolved), and the values are
// the SDK's own bytes rather than anything transcribed by hand.
//
// VERIFIED AGAINST THE OG IMAGE, not assumed -- each GUID was read out of 'LEGO Racers 2.exe' at the
// address the call site used and matched to the header's DEFINE_GUID:
//   0x00538478 IID_IDirectInput8A   0x005383c8 GUID_SysKeyboard   0x005383d8 GUID_SysMouse
//   0x00538378 GUID_Friction        0x00538388 GUID_Spring        0x00538398 GUID_Sine
//   0x005383a8 GUID_Square          0x005383b8 GUID_ConstantForce
// (The five 13541C2x values are force-feedback EFFECT GUIDs, which is what the game-side
// RegisterFormat calls in DInput.cpp are registering -- consistent with the cForceEffect subsystem.)
//
// A CAUTION WORTH KEEPING: my recalled value for GUID_SysKeyboard was WRONG (I had `BFA1`; it is
// `BFC7`). The in-project SDK header settled it. Never match a GUID from memory.

#define DIRECTINPUT_VERSION 0x0800
#include <windows.h>
#include <initguid.h>
#include <dinput.h>
