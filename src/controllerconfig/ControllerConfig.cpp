// Controller Config.cpp — cControllerConfig. PS2 twin Controller Config.cpp / cControllerConfig. Backend base.

#include "InputManager.h"
#include "InputDevice.h"
#include "LegoControllerMappings.h"   // sLegoControllerMappings (m_mapping)
#include "ControllerConfig.h"   // cControllerConfig : cMenuItem; pulls in MenuItems.h (cStringSelect)
#include "GameControl.h"   // gTheGameManager
#include "Secondaries.h"   // cSecondaryManager::GetButtonString, m_keyboardLayout
#include "MenuCtor.h"      // cMenuManager::m_activePlayers
#include "Menu.h"          // NiceRedColour / NiceBlueColour
#include "MathsConstants.h"

// The sixteen joypad buttons: string 0x23c, "button", with the number added when it is drawn.
static sButtonString JoypadLookupTable[16] = {   // 0x0055e658
    sButtonString(0, 0x23c), sButtonString(0, 0x23c), sButtonString(0, 0x23c), sButtonString(0, 0x23c),
    sButtonString(0, 0x23c), sButtonString(0, 0x23c), sButtonString(0, 0x23c), sButtonString(0, 0x23c),
    sButtonString(0, 0x23c), sButtonString(0, 0x23c), sButtonString(0, 0x23c), sButtonString(0, 0x23c),
    sButtonString(0, 0x23c), sButtonString(0, 0x23c), sButtonString(0, 0x23c), sButtonString(0, 0x23c)
};

// Port: the names on a gamepad, by the numbers of src/platform/sdl/Input.cpp.
static sButtonString GamepadLookupTable[16] = {
    sButtonString("A", -1), sButtonString("B", -1), sButtonString("RS", -1), sButtonString("X", -1),
    sButtonString("Y", -1), sButtonString("LT", -1), sButtonString("LB", -1), sButtonString("RB", -1),
    sButtonString("START", -1), sButtonString("BACK", -1), sButtonString("RT", -1), sButtonString("LS", -1),
    sButtonString("", -1), sButtonString("", -1), sButtonString("", -1), sButtonString("", -1)
};

// Port: a gamepad has names for its buttons, another controller only numbers.
static int GetNamesOf(int deviceType, int player)
{
    return deviceType == DEVICE_TYPE_JOYPAD && g_inputManager->GetDevice(player, GAMEPAD) != 0 ? GAMEPAD : deviceType;
}

// One entry per DirectInput key code: a fixed name, or the number of the string that names the key.
static sButtonString KeyboardLookupTable[256] = {   // 0x0055ed50
    sButtonString("", -1), sButtonString(0, 844), sButtonString("", -1), sButtonString("", -1),
    sButtonString("", -1), sButtonString("", -1), sButtonString("", -1), sButtonString("", -1),
    sButtonString("", -1), sButtonString("", -1), sButtonString("", -1), sButtonString("", -1),
    sButtonString("", -1), sButtonString("", -1), sButtonString("~~BACK", -1), sButtonString(0, 845),
    sButtonString("", -1), sButtonString("", -1), sButtonString("E", -1), sButtonString("R", -1),
    sButtonString("T", -1), sButtonString("", -1), sButtonString("U", -1), sButtonString("I", -1),
    sButtonString("O", -1), sButtonString("P", -1), sButtonString("", -1), sButtonString("", -1),
    sButtonString("~~X", -1), sButtonString(0, 846), sButtonString("", -1), sButtonString("S", -1),
    sButtonString("D", -1), sButtonString("F", -1), sButtonString("G", -1), sButtonString("H", -1),
    sButtonString("J", -1), sButtonString("K", -1), sButtonString("L", -1), sButtonString("", -1),
    sButtonString("", -1), sButtonString("", -1), sButtonString(0, 847), sButtonString("", -1),
    sButtonString("", -1), sButtonString("X", -1), sButtonString("C", -1), sButtonString("V", -1),
    sButtonString("B", -1), sButtonString("N", -1), sButtonString("", -1), sButtonString("", -1),
    sButtonString("", -1), sButtonString("", -1), sButtonString(0, 848), sButtonString(0, 849),
    sButtonString(0, 850), sButtonString(0, 851), sButtonString(0, 852), sButtonString("", -1),
    sButtonString("", -1), sButtonString("", -1), sButtonString("", -1), sButtonString("", -1),
    sButtonString("", -1), sButtonString("", -1), sButtonString("", -1), sButtonString("", -1),
    sButtonString("", -1), sButtonString(0, 853), sButtonString("", -1), sButtonString(0, 854),
    sButtonString(0, 855), sButtonString(0, 856), sButtonString(0, 857), sButtonString(0, 858),
    sButtonString(0, 859), sButtonString(0, 860), sButtonString(0, 861), sButtonString(0, 862),
    sButtonString(0, 863), sButtonString(0, 864), sButtonString(0, 865), sButtonString(0, 866),
    sButtonString("", -1), sButtonString("", -1), sButtonString("", -1), sButtonString("", -1),
    sButtonString("", -1), sButtonString("", -1), sButtonString("", -1), sButtonString("", -1),
    sButtonString("", -1), sButtonString("", -1), sButtonString("", -1), sButtonString("", -1),
    sButtonString("", -1), sButtonString("", -1), sButtonString("", -1), sButtonString("", -1),
    sButtonString("", -1), sButtonString("", -1), sButtonString("", -1), sButtonString("", -1),
    sButtonString("", -1), sButtonString("", -1), sButtonString("", -1), sButtonString("", -1),
    sButtonString("", -1), sButtonString("", -1), sButtonString("", -1), sButtonString("", -1),
    sButtonString("", -1), sButtonString("", -1), sButtonString("", -1), sButtonString("", -1),
    sButtonString("", -1), sButtonString("", -1), sButtonString("", -1), sButtonString("", -1),
    sButtonString("", -1), sButtonString("", -1), sButtonString("", -1), sButtonString("", -1),
    sButtonString("", -1), sButtonString("", -1), sButtonString("", -1), sButtonString("", -1),
    sButtonString("", -1), sButtonString("", -1), sButtonString("", -1), sButtonString("", -1),
    sButtonString("", -1), sButtonString("", -1), sButtonString("", -1), sButtonString("", -1),
    sButtonString("", -1), sButtonString("", -1), sButtonString("", -1), sButtonString("", -1),
    sButtonString("", -1), sButtonString(0, 867), sButtonString("", -1), sButtonString("", -1),
    sButtonString("", -1), sButtonString("", -1), sButtonString("", -1), sButtonString("", -1),
    sButtonString("", -1), sButtonString("", -1), sButtonString("", -1), sButtonString("", -1),
    sButtonString("", -1), sButtonString("", -1), sButtonString("", -1), sButtonString("", -1),
    sButtonString(0, 868), sButtonString(0, 869), sButtonString("", -1), sButtonString("", -1),
    sButtonString("", -1), sButtonString("", -1), sButtonString("", -1), sButtonString("", -1),
    sButtonString("", -1), sButtonString("", -1), sButtonString("", -1), sButtonString("", -1),
    sButtonString("", -1), sButtonString("", -1), sButtonString("", -1), sButtonString("", -1),
    sButtonString("", -1), sButtonString("", -1), sButtonString("", -1), sButtonString("", -1),
    sButtonString("", -1), sButtonString("", -1), sButtonString("", -1), sButtonString(0, 870),
    sButtonString("", -1), sButtonString(0, 871), sButtonString("", -1), sButtonString("", -1),
    sButtonString(0, 872), sButtonString("", -1), sButtonString("", -1), sButtonString("", -1),
    sButtonString("", -1), sButtonString("", -1), sButtonString("", -1), sButtonString("", -1),
    sButtonString("", -1), sButtonString("", -1), sButtonString("", -1), sButtonString("", -1),
    sButtonString("", -1), sButtonString("", -1), sButtonString("", -1), sButtonString(0, 873),
    sButtonString(0, 874), sButtonString(0, 875), sButtonString("", -1), sButtonString(0, 876),
    sButtonString("", -1), sButtonString(0, 877), sButtonString("", -1), sButtonString(0, 878),
    sButtonString(0, 879), sButtonString(0, 880), sButtonString(0, 881), sButtonString(0, 882),
    sButtonString("", -1), sButtonString("", -1), sButtonString("", -1), sButtonString("", -1),
    sButtonString("", -1), sButtonString("", -1), sButtonString("", -1), sButtonString("", -1),
    sButtonString("", -1), sButtonString("", -1), sButtonString("", -1), sButtonString("", -1),
    sButtonString("", -1), sButtonString("", -1), sButtonString("", -1), sButtonString("", -1),
    sButtonString("", -1), sButtonString("", -1), sButtonString("", -1), sButtonString("", -1),
    sButtonString("", -1), sButtonString("", -1), sButtonString("", -1), sButtonString("", -1),
    sButtonString("", -1), sButtonString("", -1), sButtonString("", -1), sButtonString("", -1),
    sButtonString("", -1), sButtonString("", -1), sButtonString("", -1), sButtonString("", -1),
    sButtonString("", -1), sButtonString("", -1), sButtonString("", -1), sButtonString("", -1),
    sButtonString("", -1), sButtonString("", -1), sButtonString("", -1), sButtonString("", -1),
    sButtonString("", -1), sButtonString("", -1), sButtonString("", -1), sButtonString("", -1)
};


// cControllerConfig::HasOtherPlayerAlreadyMappedThisButton(int, int, eDeviceType) const  (OG 0x00416aa0,
// 0x5c bytes; PS2 0x32aff0) — unless the device is the sentinel type 3, scan the two player banks of the live
// mapping table (@this+0x104, +0xc-based; bank 1 = 2 rows checking the +4 field, bank 2 = 9 rows checking the
// +0x14 field, both matching the +0 code field) and return 1 if another mapping already uses (button, code).
// Body-confirmed == PS2 HasOtherPlayerAlreadyMappedThisButton (PC folds the +0xc base offset into the pointer).
// 08.12.2026 byte-identical on sLegoControllerMappings: bank 1 = m_pair[2], bank 2 = m_action[9]. The second
// loop tests the CODE against m_pair[i][0], not m_action[i][0] -- the OG (and PS2 0x32aff0: +0xc+8i) really
// does read the first array with the second loop's index (runs past m_pair into m_action for i >= 2). Kept
// as-is: it is what the dev shipped.
int cControllerConfig::HasOtherPlayerAlreadyMappedThisButton(int button, int code, int deviceType) const
{
    if (deviceType != 3) {
        int i;
        for (i = 0; i < 2; i++) {
            if (m_mapping->m_pair[i].button == button && m_mapping->m_pair[i].axis == code)
                return 1;
        }
        for (i = 0; i < 9; i++) {
            if (m_mapping->m_action[i].button == button && m_mapping->m_pair[i].axis == code)
                return 1;
        }
    }
    return 0;
}

// cControllerConfig::ShutDown()  (OG 0x004158b0, 0x79 bytes; PS2 0x3299f0) — shut down and delete the two
// option widgets (+0x180 first, then +0x17c), nulling each. Written as the dev did: ShutDown() is the
// cMenuItem slot-2 vcall; `delete` of a cStringSelect* inlines its implicit ~cStringSelect (the compiler
// restores vtable 0x0052fafc, then calls the non-virtual ~cMenuItem 0x00419730) and a direct operator delete,
// behind delete's own null test -- exactly the OG's inner `test edi,edi`.
void cControllerConfig::ShutDown()
{
    if (m_option1) {
        m_option1->ShutDown();
        delete m_option1;
        m_option1 = 0;
    }
    if (m_option0) {
        m_option0->ShutDown();
        delete m_option0;
        m_option0 = 0;
    }
}

// ---------------------------------------------------------------------------------------------
// Load-time key-label table -- PC 0x0055e8e8, 28 records x 0x28 = 0x460. Built by this compiland's
// CRT dynamic-initializer body (PC 0x00414b00, 0x8c5; dumpbin label `_$E1`), reached ONLY through CRT
// init-table slot 0x0053d144 -> thunk 0x00414af0 -> 0x00414b00; it has ZERO direct call sites.
// NO ORACLE NAME for the table or for either ctor (LR2.MAP census: no PS2 data object of size 0x460
// exists, and no 28-record object at any multiple of 0x28 in [0x280,0x600]). Every name below is
// [inferred] from the code that writes the table. The TU-level oracle anchor
// __sinit_Controller Config.cpp (PS2 0x00397CE0, 0x54C .init) is MANY-TO-ONE for this compiland --
// PC splits its dynamic init across at least this body and 0x004154f0 (AxisLookupTable) -- so it is
// NOT claimed as a 1:1 twin of this body.
//
// THE TABLE IS RUNTIME-ZERO -- it carries NO load-time literals. Measured on the retail PE:
//   .data va=0x0053d000  vsize=0x1c6b98  rsize=0x17000  =>  last FILE-BACKED byte = 0x00553fff,
//   i.e. va+rsize == 0x00554000 (asserted against the parsed section table).
//   0x0055e8e8 is 0xa8e8 PAST that end, and RetailPE.read(0x0055e8e8, 0x460) returns None
//   ("not file-backed"). The linker merged the zero-fill area into .data. So NOTHING here is a
//   literal lifted out of the image: 100% of the content is produced by this body at load time from
//   immediates in .text. The integers in the table below cite THIS BODY, not the data image.
//
// LAYOUT -- measured from the writers, not from pointer arithmetic (4 + 9*4 == 0x28 exactly):
//   +0x00 int32 key           -- 7 records get an open `mov [abs],imm32`, 21 get `*p = key` in the ctor
//   +0x04..+0x24 9 x { u16 ch; u16 nul }
//        The element ctor (PC 0x004154d0, 0xc) is exactly `store16 0 / store16 0 / ret` -- it zeroes
//        TWO 16-bit fields; the record ctor's zero loop is `mov word[ecx],dx / mov word[ecx+2],dx /
//        add ecx,4`, 9 iterations (the 0x66 prefix is what fixes the width). The reader returns a
//        short*, so each element is a one-character, zero-terminated 16-bit string. Every value below
//        is <= 0xfc, so the terminator half is always 0 -- which is why the ctor takes unsigned char.
//
// ARGUMENT ORDER -- push order was MEASURED, not assumed. The body pushes e8..e0 and then the key
// LAST, and the callee maps them in order onto label[0..8]. Cross-checked against the asymmetric
// rows (key 12: 43 47 45 45 41 223 39 39 43, key 26, key 43) and against key 14's single 0x7a
// landing at e5, so the table below is not a transposed guess.
//
// BUILD ORDER MATTERS: the element ctor exists before the record ctor, both exist before the table,
// and BOTH ctors are defined inline in the class body -- C2 must be able to inline them into the
// initializer. Out-of-line definitions collapse the body to 337 insns instead of 567.
//
// The explicit `sKeyLabelChar(cN)` temporary is load-bearing, not stylistic: the implicit converting
// ctor makes C2 stop inlining one record earlier (5 vector-iterated records instead of the OG's 6),
// which is exactly 42-11 = 31 instructions of the original 567. Writing it explicitly earns the
// OG's own three-way construction: 1 open-coded record + 6 via ??_H vector iterator + 21 direct calls.
// Content is closed: 280/280 slots, 0 unknowns. Values from retail code, never guessed.
// ---------------------------------------------------------------------------------------------

struct sKeyLabelChar {            // [inferred] 4-byte element; the array loops build it through 0x004154d0, which
                                  // returns nothing: VC6's closure of a constructor with a default argument
    unsigned short ch;
    unsigned short nul;
    sKeyLabelChar(unsigned char c = 0) { ch = c; nul = 0; }
};

struct sKeyLabelRecord {          // [inferred] 0x28 record; PC 0x004153d0 builds it (thiscall, ret 0x28)
    int key;
    sKeyLabelChar label[9];
    sKeyLabelRecord(int keyIn, unsigned char c0, unsigned char c1, unsigned char c2,
                    unsigned char c3, unsigned char c4, unsigned char c5, unsigned char c6,
                    unsigned char c7, unsigned char c8) : key(keyIn) {
        label[0] = sKeyLabelChar(c0);
        label[1] = sKeyLabelChar(c1);
        label[2] = sKeyLabelChar(c2);
        label[3] = sKeyLabelChar(c3);
        label[4] = sKeyLabelChar(c4);
        label[5] = sKeyLabelChar(c5);
        label[6] = sKeyLabelChar(c6);
        label[7] = sKeyLabelChar(c7);
        label[8] = sKeyLabelChar(c8);
    }
};

static sKeyLabelRecord sKeyLabelTable[28] = {   // [inferred] table @0x0055e8e8; no oracle name
    sKeyLabelRecord(  2,  49,  49,  49,  49,  38,  49,  49,  49,  49),
    sKeyLabelRecord(  3,  50,  50,  50,  50, 233,  50,  50,  50,  50),
    sKeyLabelRecord(  4,  51,  51,  51,  51,  34,  51,  51,  51,  51),
    sKeyLabelRecord(  5,  52,  52,  52,  52,  39,  52,  52,  52,  52),
    sKeyLabelRecord(  6,  53,  53,  53,  53,  40,  53,  53,  53,  53),
    sKeyLabelRecord(  7,  54,  54,  54,  54,  45,  54,  54,  54,  54),
    sKeyLabelRecord(  8,  55,  55,  55,  55, 232,  55,  55,  55,  55),
    sKeyLabelRecord(  9,  56,  56,  56,  56,  95,  56,  56,  56,  56),
    sKeyLabelRecord( 10,  57,  57,  57,  57, 231,  57,  57,  57,  57),
    sKeyLabelRecord( 11,  48,  48,  48,  48, 224,  48,  48,  48,  48),
    sKeyLabelRecord( 12,  43,  47,  45,  45,  41, 223,  39,  39,  43),
    sKeyLabelRecord( 13, 180, 176,  61,  61,  61, 180, 236, 161, 180),
    sKeyLabelRecord( 16, 113, 113, 113, 113,  97, 113, 113, 113, 113),
    sKeyLabelRecord( 17, 119, 119, 119, 119, 122, 119, 119, 119, 119),
    sKeyLabelRecord( 21, 121, 121, 121, 121, 121, 122, 121, 121, 121),
    sKeyLabelRecord( 26, 229, 168,  91,  91,  94, 252, 232,  96, 229),
    sKeyLabelRecord( 27, 168,  42,  93,  93,  36,  43,  43,  43, 168),
    sKeyLabelRecord( 30,  97,  97,  97,  97, 113,  97,  97,  97,  97),
    sKeyLabelRecord( 39, 230,  43,  59,  59, 109, 246, 242, 241, 246),
    sKeyLabelRecord( 40, 248, 180,  39,  39, 249, 228, 224, 180, 228),
    sKeyLabelRecord( 41, 189,  64,  96,  96, 178,  94,  92, 186, 167),
    sKeyLabelRecord( 43,  39,  60,  35,  92,  42,  35, 249, 231,  39),
    sKeyLabelRecord( 44, 122, 122, 122, 122, 119, 121, 122, 122, 122),
    sKeyLabelRecord( 50, 109, 109, 109, 109,  44, 109, 109, 109, 109),
    sKeyLabelRecord( 51,  44,  44,  44,  44,  59,  44,  44,  44,  44),
    sKeyLabelRecord( 52,  46,  46,  46,  46,  58,  46,  46,  46,  46),
    sKeyLabelRecord( 53,  45,  45,  47,  47,  33,  45,  45,  45,  45),
    sKeyLabelRecord( 86,  60,  93,  92,  92,  60,  60,  60,  60,  60)
};

// The two axis directions.
static sButtonString AxisLookupTable[2] = {   // 0x0055e8a0
    sButtonString("~~DOWNDIR", -1),
    sButtonString("~~UPDIR", -1)
};

// cSecondaryManager::GetButtonString(const sLegoControllerMappings &, int)  (OG 0x00415570, 0x3a bytes; PS2
// 0x003295b0) -- the name of the button bound to an action on the player's own device.
unsigned short *cSecondaryManager::GetButtonString(const sLegoControllerMappings &mappings, int button)
{
    if (mappings.m_device == DEVICE_TYPE_KEYBOARD && g_inputManager->GetDevice(mappings.GetGamepad(), GAMEPAD) != 0)    // port: it drives beside the keyboard
        return cControllerConfig::GetUnicodeStringFromMapping(GAMEPAD, mappings.m_altAction[button]);
    const sLegoControllerMappings::sMapping *actions = mappings.m_device == 3 ? mappings.m_altAction : mappings.m_action;
    return cControllerConfig::GetUnicodeStringFromMapping(GetNamesOf(mappings.m_device, mappings.m_player), actions[button]);
}

// cControllerConfig::GetUnicodeStringFromMapping(eDeviceType, const sMapping &)  (OG 0x004155b0, 0x175; PS2
// 0x003295d0) -- the name of a bound button, key or axis direction. Body = the PS2 twin (button entries through
// the inline sButtonString::GetString), plus the PC-only tail: an empty name falls back to the keyboard-layout
// label of the key (sKeyLabelTable, 28 records). docs/ai/discovery/ControllerConfig.md.
unsigned short *cControllerConfig::GetUnicodeStringFromMapping(int deviceType,
                                                              const sLegoControllerMappings::sMapping &mapping)
{
    sButtonString *table = deviceType == GAMEPAD ? GamepadLookupTable : deviceType == 3 ? JoypadLookupTable : KeyboardLookupTable;
    int button = mapping.button;
    int axis = mapping.axis;
    unsigned short *string = 0;
    if (axis != 0) {
        sButtonString &entry = AxisLookupTable[axis - 1];
        unsigned short *text = 0;
        if (entry.m_value == -1)
            text = entry.m_name;
        else
            gOverlayManager.locMgr->GetString(entry.m_value, text);
        string = text;
    } else if (table != 0) {
        string = table[button].GetString(deviceType, button, 0);
    }
    if (string == 0 || *string == 0) {
        int layout = gTheGameManager.m_secondaryMgr->m_keyboardLayout;
        for (int i = 0; i < 28; i++)
            if (sKeyLabelTable[i].key == button)
                return &sKeyLabelTable[i].label[layout].ch;
    }
    return string;
}

// The text size of the controls list and the height of one of its rows. Names [inferred].
const float ControlsTextSize = 0.75f;                    // 0x0052fa80
static float ControlsRowHeight = ControlsTextSize * 0.05f;   // 0x0055e898

// Spacing of the list, in screen fractions. Names [inferred].
static const float ControlsBottomGap = 0.02f;   // 0x0052fa84
static const float ControlsColumnGap = 0.1f;    // 0x0052fa88

// The options, top to bottom: nine controls, the settings, and the two exits. Name [inferred].
static const int OptionStrings[15] = {   // 0x0052fa8c
    0xa9, 0x33d, 0xe8, 0xe9, 0x1e4, 0x1e5, 0xea, 0xeb, 0xec, 0xed, 0x338, 0x33e, 0x337, 0x39c, 6
};

// The questions the panel can show in place of the list. Name [inferred].
static const int PromptStrings[4] = { 0xe5, 0xe4, 0xe6, 0xe7 };   // 0x0052facc

// cControllerConfig::Initialise(cFont *)  (OG 0x004157f0, 0xb3 bytes; PS2 0x00329920)
void cControllerConfig::Initialise(cFont *f)
{
    font = f;
    m_option0 = new cStringSelect;
    m_option0->Initialise(f);
    m_option1 = new cStringSelect;
    m_option1->Initialise(f);
}

// cControllerConfig::Begin(int, const sPoint &, int, const sLegoControllerMappings &,
// const sLegoControllerMappings *, int)  (OG 0x00415930, 0x128 bytes; PS2 0x00329ab0)
void cControllerConfig::Begin(int id, const sPoint &position, int a3, const sLegoControllerMappings &mappings,
                              const sLegoControllerMappings *otherPlayer, int toggle)
{
    cMenuItem::Begin();
    selection = id;
    f14 = toggle;
    m_position = position;
    m_current = mappings;
    m_i178 = -1;
    m_i108 = a3;
    m_mapping = otherPlayer;
    m_i188 = 0;
    m_f148 = 0;

    sTextStringProps props;
    props.font = font;
    props.layer = 9;
    props.scale = ControlsTextSize;

    int i;
    for (i = 0; i < 15; i++) {
        if (m_optionTexts[i] == 0)
            m_optionTexts[i] = gOverlayManager.GetTextString(props, -1);
    }
    for (i = 0; i < 11; i++) {
        if (m_buttonTexts[i] == 0)
            m_buttonTexts[i] = gOverlayManager.GetTextString(props, -1);
    }

    FindMenuItemBounds();
    SetUpOptions();
}

// cControllerConfig::End()  (OG 0x00415a60, 0x72 bytes; PS2 0x00329cf0)
void cControllerConfig::End()
{
    if (m_option1 != 0)
        m_option1->End();
    if (m_option0 != 0)
        m_option0->End();

    int i;
    for (i = 10; i >= 0; i--) {
        if (m_buttonTexts[i] != 0) {
            m_buttonTexts[i]->Free();
            m_buttonTexts[i] = 0;
        }
    }
    for (i = 14; i >= 0; i--) {
        if (m_optionTexts[i] != 0) {
            m_optionTexts[i]->Free();
            m_optionTexts[i] = 0;
        }
    }
    cMenuItem::End();
}

#include "InputManager.h"
#include "InputDevice.h"
#include "EdgeControlData.h"
#include "SecondaryControls.h"

// cControllerConfig::Update(int&, const sEdgeControlData&)  (0x00415ae0, PS2 0x00329dc0) -- while an option waits for its
// new button, take the first one pressed (or the first axis pushed far enough), swap it with the option that had it and
// show both names; otherwise run the two selects, move the highlight and act on the chosen row. Returns 2 when the
// player is done and 1 when he backs out.
int cControllerConfig::Update(int &result, const sEdgeControlData &ec)
{
    result = -1;
    if (m_i188 != 0) {
        if (ec.buttons & 1)
            return 0;
        m_i188 = 0;
    }

    if (m_i178 > -1) {
        int device = m_current.m_device;
        int player;
        int count;
        sButtonString *table;
        if (device == 1) {
            player = 0;
            count = 256;
            table = KeyboardLookupTable;
        } else {
            player = m_current.m_player;
            count = 16;
            table = JoypadLookupTable;
        }
        if (table == 0) {
            m_i178 = -1;
            return 0;
        }
        cInputDevice *input = g_inputManager->GetDevice(player, device);
        if (input == 0) {
            m_i178 = -1;
            return 0;
        }

        // Two buttons at once count as none.
        int button = count;
        int found = 0;
        int i;
        for (i = 0; i < count; i++) {
            if (input->IsButtonPressed(i)) {
                if (found)
                    button = count;
                else
                    button = i;
                found = 1;
            }
        }
        int axis = 0;
        if (button >= count) {
            int axes = input->GetAxesNum();
            for (i = 1; i < axes; i++) {
                float value = input->GetAxisValue(i);
                if (value < -0.5f) {
                    axis = 2;
                    button = i;
                    break;
                }
                if (value > 0.5f) {
                    axis = 1;
                    button = i;
                    break;
                }
            }
        }

        if (HasOtherPlayerAlreadyMappedThisButton(button, axis, device) == 0 && button < count
            && button != (int)gTheGameManager.m_secondaryMgr->m_controls->GetPauseButton(device)) {
            int option = m_i178;
            int first;
            sLegoControllerMappings::sMapping *mappings;
            if (device == 1) {
                first = 0;
                if (option < 2) {
                    mappings = m_current.m_pair;
                } else {
                    mappings = m_current.m_action;
                    option -= 2;
                }
            } else {
                mappings = m_current.m_altAction;
                first = 2;
                option -= 2;
            }

            sLegoControllerMappings::sMapping *mapping = &mappings[option];
            sLegoControllerMappings::sMapping newMapping;
            newMapping.axis = axis;
            newMapping.button = button;
            sLegoControllerMappings::sMapping oldMapping = *mapping;
            unsigned short *string = GetUnicodeStringFromMapping(GetNamesOf(device, player), newMapping);
            if (string == 0 || string[0] == 0)
                return 0;

            for (i = first; i < 11; i++) {
                if (i != m_i178) {
                    sLegoControllerMappings::sMapping *others;
                    int other = i;
                    if (device == 1) {
                        if (other < 2) {
                            others = m_current.m_pair;
                        } else {
                            others = m_current.m_action;
                            other -= 2;
                        }
                    } else {
                        others = m_current.m_altAction;
                        other -= 2;
                    }
                    if (others[other] == newMapping) {
                        others[other] = oldMapping;
                        string = GetUnicodeStringFromMapping(GetNamesOf(device, player), oldMapping);
                        if (string != 0)
                            m_buttonTexts[i]->SetText(string, 13, 0.0f);
                        break;
                    }
                }
            }
            *mapping = newMapping;
            string = GetUnicodeStringFromMapping(GetNamesOf(device, player), newMapping);
            if (string != 0)
                m_buttonTexts[m_i178]->SetText(string, 13, 0.0f);
            m_i178 = -1;
            result = 0;
            return 0;
        }
        if (ec.buttonEdge != 0 || ec.analogEdge != 0)
            result = 2;
        return 0;
    }

    if (m_f148 == 0) {
        m_option0->Update(result, ec);
        if (result != -1) {
            int selected = m_option0->m_selected;
            int count = 0;
            for (int i = 0; i < 3; i++) {
                switch (i) {
                case 0:
                    if (m_mapping->m_device == 3 && m_mapping->m_player == 0)
                        break;
                    if (selected == count) {
                        m_current.m_device = 3;
                        m_current.m_player = 0;
                    }
                    count++;
                    break;
                case 1:
                    if (m_mapping->m_device == 3 && m_mapping->m_player == 1)
                        break;
                    if (selected == count) {
                        m_current.m_device = 3;
                        m_current.m_player = 1;
                    }
                    count++;
                    break;
                case 2:
                    if (selected == count) {
                        m_current.m_device = 1;
                        m_current.m_player = 0;
                    }
                    count++;
                    break;
                }
            }
            SetUpOptions();
            return 0;
        }
    }
    if (m_f148 == 1) {
        m_option1->Update(result, ec);
        if (result != -1)
            m_current.m_enabled = m_option1->m_selected == 0;
    }

    int step = 0;
    if (ec.analogEdge & 4)
        step = -1;
    else if (ec.analogEdge & 8)
        step = 1;
    int option = m_f148;
    do {
        option += step;
        if (option < 0)
            option = 14;
        else if (option >= 15)
            option = 0;
    } while (m_optionTexts[option]->text[0] == 0);
    if (option != m_f148) {
        HighlightOption(m_f148, 0);
        HighlightOption(option, 1);
        m_f148 = option;
        result = 3;
    }

    if (ec.buttonEdge & 1) {
        switch (m_f148) {
        case 0:
        case 1:
            break;
        case 13:
            gTheGameManager.SetDefaultControllerMappings(&m_current, m_current.m_device,
                                                         m_current.m_device == 3 ? m_current.m_player : m_i108);
            SetUpOptions();
            result = 0;
            break;
        case 14:
            result = 0;
            return 2;
        default:
            if (m_f148 >= 2 && m_f148 <= 12) {
                int device = m_current.m_device;
                int player = 0;
                if (device == 3)
                    player = m_current.m_player;
                if (g_inputManager->GetDevice(player, device) != 0) {
                    m_i178 = m_f148 - 2;
                    m_buttonTexts[m_i178]->SetText(-1, 0, 0.0f);
                    m_i188 = 1;
                    result = 0;
                }
            }
            break;
        }
    }
    if ((ec.buttonEdge & 0x202) && m_i178 == -1) {
        result = 1;
        return 1;
    }
    if (result == -1 && (ec.buttonEdge != 0 || ec.analogEdge != 0))
        result = 2;
    return 0;
}

// cControllerConfig::SetClipWindow(const sPoint &, const sPoint &)  (OG 0x00416090, 0x9a bytes; PS2 0x0032a590)
void cControllerConfig::SetClipWindow(const sPoint &a, const sPoint &b)
{
    cMenuItem::SetClipWindow(a, b);
    int i;
    for (i = 0; i < 15; i++) {
        if (m_optionTexts[i] != 0)
            m_optionTexts[i]->SetClipWindow(a, b);
    }
    for (i = 0; i < 11; i++) {
        if (m_buttonTexts[i] != 0)
            m_buttonTexts[i]->SetClipWindow(a, b);
    }
    if (m_option0 != 0 && m_option0->enabled)
        m_option0->SetClipWindow(a, b);
    if (m_option1 != 0 && m_option1->enabled)
        m_option1->SetClipWindow(a, b);
}

// cControllerConfig::FindMenuItemBounds()  (OG 0x00416130, 0xde bytes; PS2 0x0032a6a0) -- place the two columns
// side by side around the position and grow the box over them.
void cControllerConfig::FindMenuItemBounds()
{
    bounds2Min = sPoint(1.0f, 1.0f);
    bounds2Max = sPoint(0.0f, 0.0f);
    float optionWidth = GetMaxOptionStringWidth();
    float buttonWidth = GetMaxButtonStringWidth();

    float shift = (optionWidth - buttonWidth) * 0.5f;
    float gap = ControlsColumnGap * 0.5f;
    m_optionX = optionWidth * 0.5f + gap - shift;
    m_buttonX = buttonWidth * 0.5f + gap + shift;
    boundsMin = m_position;
    boundsMax = m_position;
    float left = gap + optionWidth - shift;
    float right = gap + shift + buttonWidth;
    boundsMin.x -= left;
    boundsMax.x += right;
    boundsMax.y += ControlsRowHeight * 15.0f;
    boundsMax.y += ControlsBottomGap;
}

// cControllerConfig::SetUpOptions()  (OG 0x00416210, 0x4c5 bytes; PS2 0x0032a7b0) -- clear every row, then lay
// the list out top to bottom: the player row (its number appended) with the device select, the PC-only
// vibration toggle (device 3) or the two pad-pair rows (device 1), the nine action rows (keyboard or joypad
// table, PS2 shape: switch over the row's text id), the two exits; finally move the highlight onto the first
// non-empty option. The device select and the two device-specific blocks are PC-only (the PS2 twin has no
// device choice). Local names [inferred].
void cControllerConfig::SetUpOptions()
{
    int device = m_current.m_device;
    int i;
    for (i = 0; i < 15; i++)
        m_optionTexts[i]->SetText(-1, 0, 0.0f);
    for (i = 0; i < 11; i++)
        m_buttonTexts[i]->SetText(-1, 0, 0.0f);

    float optionX = m_position.x - m_optionX;
    float buttonX = m_position.x + m_buttonX;
    sPoint pos(optionX, m_position.y);
    pos.y += ControlsBottomGap;
    pos.y += ControlsRowHeight;

    unsigned short number[2];
    number[0] = (unsigned short)(m_i108 + '1');
    number[1] = 0;
    cTextString *text = m_optionTexts[0];
    text->SetText(0xa9, 13, 0.0f);
    text->CatText(number, 1);
    text->SetPosition(pos, -1);

    pos.x = buttonX;
    int texts[3];
    int values[3];
    int count = 0;
    int selected = 0;
    for (i = 0; i < 3; i++) {
        switch (i) {
        case 0:
            if (m_mapping->m_device == 3 && m_mapping->m_player == 0)
                break;
            if (m_current.m_device == 3 && m_current.m_player == 0)
                selected = count;
            texts[count] = 0xe4;
            values[count] = 1;
            count++;
            break;
        case 1:
            if (m_mapping->m_device == 3 && m_mapping->m_player == 1)
                break;
            if (m_current.m_device == 3 && m_current.m_player == 1)
                selected = count;
            texts[count] = 0xe4;
            values[count] = 2;
            count++;
            break;
        case 2:
            if (m_current.m_device == 1)
                selected = count;
            texts[count] = 0xe5;
            values[count] = -1;
            count++;
            break;
        }
    }
    if (m_option0->enabled)
        m_option0->End();
    m_option0->Begin(-1, pos, texts, count, selected, values, 1, ControlsTextSize, m_promptWidth, 1);
    if (m_option1->enabled)
        m_option1->End();

    if (device == 3) {
        pos.y += ControlsRowHeight;
        pos.x = optionX;
        text = m_optionTexts[1];
        text->SetText(0x33d, 9, 0.0f);
        text->SetPosition(pos, -1);
        pos.x = buttonX;
        int onOff[2];
        onOff[0] = 0xe6;
        onOff[1] = 0xe7;
        m_option1->Begin(-1, pos, onOff, 2, m_current.m_enabled == 0, 0, 1, ControlsTextSize, m_promptWidth, 1);
    } else if (device == 1) {
        for (i = 0; i < 2; i++) {
            int row, button, id;
            if (i == 0) {
                row = 2;
                button = 0;
                id = 0xe8;
            } else {
                row = 3;
                button = 1;
                id = 0xe9;
            }
            text = m_optionTexts[row];
            text->SetText(id, 9, 0.0f);
            pos.y += ControlsRowHeight;
            pos.x = optionX;
            text->SetPosition(pos, -1);
            unsigned short *name = GetUnicodeStringFromMapping(1, m_current.m_pair[i]);
            text = m_buttonTexts[button];
            if (name != 0)
                text->SetText(name, 9, 0.0f);
            pos.x = buttonX;
            text->SetPosition(pos, -1);
        }
    }

    sLegoControllerMappings::sMapping *map = device == 1 ? m_current.m_action : m_current.m_altAction;
    for (i = 0; i < 9; i++) {
        sLegoControllerMappings::sMapping *mapping = &map[i];
        int id;
        switch (i) {
        case 0: id = 0xea; break;
        case 1: id = 0xeb; break;
        case 2: id = 0xec; break;
        case 3: id = 0xed; break;
        case 4: id = 0x338; break;
        case 5: id = 0x33e; break;
        case 6: id = 0x337; break;
        case 7: id = 0x1e4; break;
        case 8: id = 0x1e5; break;
        default: id = -1; break;
        }
        text = m_optionTexts[4 + i];
        text->SetText(id, 9, 0.0f);
        pos.y += ControlsRowHeight;
        pos.x = optionX;
        text->SetPosition(pos, -1);
        unsigned short *name = GetUnicodeStringFromMapping(GetNamesOf(device, m_current.m_player), *mapping);
        text = m_buttonTexts[2 + i];
        if (name != 0)
            text->SetText(name, 13, 0.0f);
        pos.x = buttonX;
        text->SetPosition(pos, -1);
    }

    text = m_optionTexts[13];
    text->SetText(0x39c, 9, 0.0f);
    pos.y += ControlsRowHeight;
    pos.x = optionX;
    text->SetPosition(pos, -1);
    text = m_optionTexts[14];
    text->SetText(6, 9, 0.0f);
    pos.y += ControlsRowHeight;
    pos.x = optionX;
    text->SetPosition(pos, -1);

    while (m_optionTexts[m_f148]->text[0] == 0) {
        m_f148++;
        if (m_f148 >= 15)
            m_f148 = 0;
    }
    for (i = 0; i < 15; i++) {
        if (m_optionTexts[i]->text[0] != 0) {
            if (i == m_f148)
                HighlightOption(i, 1);
            else
                HighlightOption(i, 0);
        }
    }
}

// cControllerConfig::GetMaxOptionStringWidth()  (OG 0x00416780, 0x5f bytes; PS2 0x0032ac00) -- every option's text
// is measured in the last option's string.
float cControllerConfig::GetMaxOptionStringWidth()
{
    cTextString *text = m_optionTexts[14];
    float maxWidth = 0.0f;
    for (int i = 0; i < 15; i++) {
        text->SetText(OptionStrings[i], 12, 0.0f);
        if (i == 0)
            text->CatText((const unsigned char *)"1", 1);
        float width = text->cachedWidth;
        if (width > maxWidth)
            maxWidth = width;
    }
    return maxWidth;
}

// cControllerConfig::GetMaxButtonStringWidth()  (OG 0x004167e0, 0x299 bytes; PS2 0x0032ac90) -- every name a button, key or
// axis can have is measured in the last button's string, and the four questions with their margins.
float cControllerConfig::GetMaxButtonStringWidth()
{
    cTextString *text = m_buttonTexts[10];
    float maxWidth = 0.0f;
    int i;
    for (i = 0; i < 16; i++) {
        unsigned short *string = JoypadLookupTable[i].GetString(m_current.m_device, i, 0);
        if (*string != 0) {
            text->SetText(string, 12, 0.0f);
            float width = text->cachedWidth;
            if (width > maxWidth)
                maxWidth = width;
        }
    }
    sButtonString *table = KeyboardLookupTable;
    if (table != 0) {
        for (i = 0; i < 256; i++) {
            unsigned short *string = table[i].GetString(1, i, 0);
            if (*string != 0) {
                text->SetText(string, 8, 0.0f);
                float width = text->cachedWidth;
                if (width > maxWidth)
                    maxWidth = width;
            }
        }
    }
    for (i = 0; i < 2; i++) {
        unsigned short *string = AxisLookupTable[i].GetString(3, -1, 0);
        if (*string != 0) {
            text->SetText(string, 12, 0.0f);
            float width = text->cachedWidth;
            if (width > maxWidth)
                maxWidth = width;
        }
    }

    m_promptWidth = 0.0f;
    for (i = 0; i < 4; i++) {
        text->SetText(PromptStrings[i], 12, 0.0f);
        if (i == 1)
            text->CatText((const unsigned char *)"1", 1);
        float width = text->cachedWidth;
        if (width > m_promptWidth)
            m_promptWidth = width;
        float margin = ControlsTextSize * 0.06f;
        width += margin + margin;
        if (width > maxWidth)
            maxWidth = width;
    }
    return maxWidth;
}

// cControllerConfig::HighlightOption(int,int)  (OG 0x00416700, 0x80 bytes; PS2 0x0032aaf0)
// Lit option `option`'s text in the nice red / nice blue colour (red when the active-player word has bit 0
// set) and flags it with 0x40 (styleFlags b6); off sets the colour to all-ones and clears the flag.
void cControllerConfig::HighlightOption(int option, int on)
{
    cTextString *text = m_optionTexts[option];
    if (on) {
        cBGRA colour;
        if ((~gTheGameManager.m_menuMgr->m_activePlayers & 1) == 0)
            colour = NiceRedColour;
        else
            colour = NiceBlueColour;
        text->SetColour(colour);
        text->props.styleFlags |= 0x40;
    } else {
        cBGRA colour(0xffffffffu);
        text->SetColour(colour);
        text->props.styleFlags &= ~0x40;
    }
}

// cControllerConfig::GetMapping(sLegoControllerMappings &)  (OG 0x00416a80, 0x15 bytes; PS2 0x0032af60)
void cControllerConfig::GetMapping(sLegoControllerMappings &out)
{
    out = m_current;
}

// cControllerConfig::cControllerConfig()  (OG 0x00415760, 0x82; PS2 __ct__17cControllerConfigFv 0x003297c0) -- the
// m_current mapping arrays (inline sLegoControllerMappings ctor), then the widget pointers and both text tables.
cControllerConfig::cControllerConfig() : cMenuItem(-1), m_i108(0), m_option0(0), m_option1(0)
{
    int i;
    for (i = 0; i < 15; i++)
        m_optionTexts[i] = 0;
    for (i = 0; i < 11; i++)
        m_buttonTexts[i] = 0;
}