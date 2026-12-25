#ifndef LR2_CONTROLLERCONFIG_H
#define LR2_CONTROLLERCONFIG_H
#include "LayoutCheck.h"

// Controller Config.cpp — cControllerConfig: the per-player controller button-mapping configuration state.
// PS2 oracle: Controller Config.cpp. PC cluster ~0x004158b0-0x00416c00. The live mapping table hangs off
// this+0x104 (each record 8 bytes: {code@+0, button@+4 / dev-face fields}); two player banks (2 + 9 rows).
//
// **`cControllerConfig : cMenuItem` (2026-12-04).** LR2.MAP gives it exactly the cMenuItem widget method set
// (Initialise(cFont*), ShutDown, Begin, End, Update(int&,const sEdgeControlData&), SetClipWindow,
// FindMenuItemBounds) plus its own __vt__17cControllerConfig; the PS2 ctor 0x003297c0 starts with
// __ct__9cMenuItemFi(-1). The PS2 base is the same 0x48 bytes (vptr at +0x44 there, +0 on PC), so every
// derived offset is identical on both builds -- +0x104/+0x17c/+0x180 below are read at the same offsets.
#include "MenuItems.h"   // cMenuItem base + cStringSelect (the two option widgets)

#include "LegoControllerMappings.h"   // sLegoControllerMappings (embedded at +0x58)
#include "Overlay.h"        // gOverlayManager.locMgr (sButtonString::GetString)
#include "Localisation.h"   // cLocalisationStringsManager::GetString(int, unsigned short*&)

// sButtonString -- one entry of the JoypadLookupTable / KeyboardLookupTable / AxisLookupTable (LR2.MAP, all in
// Controller Config.cpp): a 16-wide-char button name plus an int. LR2.MAP `__ct__13sButtonStringFPci
// (func,multidef) found in Controller Config.cpp` = sButtonString(char*, int); PS2 0x0032b090, PC 0x004132c0.
// Stride 0x24 from the PC table initializer 0x00413310 (+0x0055ed50 name, +0x0055ed70 int, next name +0x0055ed74).
// Member names are [inferred].
struct sButtonString {
    unsigned short m_name[16];   // +0x00  ASCII widened to 16-bit, zero-terminated
    int   m_value;      // +0x20
    // Widens the ASCII name, terminator included; a null name gives "". Out-of-line copy 0x004132c0.
    sButtonString(const char *name, int value)
    {
        if (name != 0) {
            const char *s = name;
            unsigned short *d = m_name;
            do {
                *d++ = (unsigned short)(*s);
            } while (*s++ != 0);
        } else
            m_name[0] = 0;
        m_value = value;
    }
    // The entry's display string. LR2.MAP has no out-of-line GetString__13sButtonStringF11eDeviceTypeii, only its
    // `UnicodeString$localstatic3$...` (object,multidef) => header inline; body from its PS2 inlining in
    // GetUnicodeStringFromMapping 0x003295d0. Joypad (3) "button" strings 0x23c / 0x390 get the 1-based button
    // number appended. deviceType modelled as int like the rest of this header; the 3rd int is never read by the
    // inlined body (role unknown). Parameter names [inferred].
    unsigned short *GetString(int deviceType, int button, int)
    {
        static unsigned short UnicodeString[128];   // 0x006ff400 (PS2 0x0048a300, 0x100)
        unsigned short *string = 0;
        if (m_value == -1)
            string = m_name;
        else {
            gOverlayManager.locMgr->GetString(m_value, string);
            if ((m_value == 0x23c || m_value == 0x390) && deviceType == 3 && button != -1) {
                int number = button + 1;
                unsigned short *s = string;
                unsigned short *d = UnicodeString;
                do {
                    *d++ = *s;
                } while (*s++ != 0);
                *--d = ' ';
                d++;
                if (number > 9)
                    *d++ = (unsigned short)(number / 10 % 10 + '0');
                *d++ = (unsigned short)(number % 10 + '0');
                *d = 0;
                string = UnicodeString;
            }
        }
        return string;
    }
};
struct cControllerConfig : cMenuItem {
    // The 3rd argument is the oracle eDeviceType enum; modelled as int here (its enumerators are not yet
    // known — only the sentinel value 3 is exercised). [inferred param type]
    int HasOtherPlayerAlreadyMappedThisButton(int button, int code, int deviceType) const;  // 0x00416aa0 (PS2 0x32aff0)
    // 0x004158b0 (PS2 0x3299f0) — slot 2 override: shut down and delete the two option widgets.
    void ShutDown();
    void Initialise(cFont *f);                              // 0x004157f0 (PS2 0x00329920)
    void Begin(int id, const sPoint &position, int a3, const sLegoControllerMappings &mappings,
               const sLegoControllerMappings *otherPlayer, int toggle);   // 0x00415930 (PS2 0x00329ab0)
    int  Update(int &result, const sEdgeControlData &ec);  // 0x00415ae0 (PS2 0x00329dc0)
    void End();                                             // 0x00415a60 (PS2 0x00329cf0)
    void SetClipWindow(const sPoint &a, const sPoint &b);   // 0x00416090 (PS2 0x0032a590)
    void FindMenuItemBounds();                              // 0x00416130 (PS2 0x0032a6a0)
    void SetUpOptions();                                    // 0x00416210
    void HighlightOption(int option, int on);               // 0x00416700 (PS2 0x0032aaf0)
    float GetMaxOptionStringWidth();                        // 0x00416780 (PS2 0x0032ac00)
    float GetMaxButtonStringWidth();                        // 0x004167e0 (PS2 0x0032ac90)
    // 0x004155b0 (PS2 0x003295d0) -- the name of a bound button, key or axis direction.
    static unsigned short *GetUnicodeStringFromMapping(int deviceType, const sLegoControllerMappings::sMapping &mapping);
    // 0x00416a80 (PS2 GetMapping__17cControllerConfigFR23sLegoControllerMappings)
    void GetMapping(sLegoControllerMappings &out);

    // ---- DATA (only what this TU's reconstructed bodies read; `_unk` = not yet read by any body). ----
    // The PS2 ctor also zeroes 8-byte element arrays at +0x64 (2), +0x74 (9), +0xbc (9), +0x108, and int
    // arrays at +0x10c (15) / +0x14c (11); their types/roles are TODO.
    sPoint         m_position;             // +0x48  centre of the top row (Begin) [name inferred]
    float          m_optionX;              // +0x50  centre of the option column (FindMenuItemBounds) [name inferred]
    float          m_buttonX;              // +0x54  centre of the button column [name inferred]
    sLegoControllerMappings m_current;     // +0x58  the bindings being edited; GetMapping hands them back [name inferred]
    const sLegoControllerMappings *m_mapping;    // +0x104  the other player's bindings
    int            m_i108;                 // +0x108  Begin's third argument; role TODO [name inferred]
    cTextString   *m_optionTexts[15];      // +0x10c  one per OptionStrings entry [name inferred]
    // +0x148: compared against 0xe by cMenuManager::GetControllerConfigMapping (PC 0x00423980, PS2 0x002a0d90)
    // before GetMapping is allowed; ROLE unattested (0xe reads like a final step/row index). [inferred]
    int            m_f148;                 // +0x148
    cTextString   *m_buttonTexts[11];      // +0x14c  the buttons bound to the options [name inferred]
    int            m_i178;                 // +0x178  Begin sets -1; role TODO [name inferred]
    // The two cStringSelect option widgets. PS2 Initialise 0x00329920 builds both identically (new(0xac),
    // cStringSelect ctor inlined, then their Initialise(font) vcall) -- +0x17c first, +0x180 second; nothing
    // distinguishes their roles yet, so the names are positional. [inferred]
    cStringSelect *m_option0;              // +0x17c
    cStringSelect *m_option1;              // +0x180
    float          m_promptWidth;          // +0x184  widest PromptStrings entry (GetMaxButtonStringWidth) [name inferred]
    int            m_i188;                 // +0x188  Begin clears it; role TODO [name inferred]
    cControllerConfig();                   // 0x00415760 (PS2 __ct__17cControllerConfigFv 0x003297c0)
};

// Attested size: `push 0x18c; call operator new` in cMenuManager::CreateSecondaryOnlyMenuItems 0x0041c890.
LR2_CHECK(sizeof(cControllerConfig) == 0x18c);

LR2_CHECK((unsigned)&((cControllerConfig *)0)->m_mapping == 0x104);
LR2_CHECK((unsigned)&((cControllerConfig *)0)->m_f148 == 0x148);
LR2_CHECK((unsigned)&((cControllerConfig *)0)->m_option0 == 0x17c);

#endif // LR2_CONTROLLERCONFIG_H
