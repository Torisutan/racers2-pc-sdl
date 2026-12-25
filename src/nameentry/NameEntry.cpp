// Name Entry.cpp — cNameEntry. PS2 twin Name Entry.cpp / cNameEntry. Backend base.

#include "FloatBits.h"
#include "NameEntry.h"
#include "Overlay.h"        // cTextString (the char-grid cells @+0x104) + cOverlay (the special buttons @+0x1cc)
#include "MathsConstants.h"
#include "Point.h"
#include "MouseControl.h"   // canonical cMouseControl cursor hit-tests (0x4241a0 / 0x424220)
#include "InputManager.h"       // cInputManager::GetDevice
#include "InputDevice.h"
#include "ControllerConfig.h"   // cControllerConfig::GetUnicodeStringFromMapping
#include "OverlayTextures.h"    // cOverlayTextureManager::GetTexture
#include "Localisation.h"       // cLocalisationStringsManager::GetString

// The letter grid, and the three keys in the row below it.
static const sPoint AlphabetGridGap(0.06f, 0.06f);                      // 0x005619e8
static const float BottomRowOffset1X = AlphabetGridGap.x * 3.0f;        // 0x005619f0
static const float BottomRowOffset2X = AlphabetGridGap.x * 1.25f;       // 0x005619f4
static const sPoint BottomRowSpaceBarSize(0.25f, 0.0416666679f);        // 0x005619e0
static const sPoint BottomRowButtonSize(0.0625f, 0.0833333358f);        // 0x005619f8

// Distances and text sizes of the layout. Names [inferred].
static const float AlphabetOffsetY = 0.08f;                             // 0x005303e0
static const float BottomRowOffsetY = 0.1f;                             // 0x005303e4
static const float NameCharGap = 0.07f;                                 // 0x005303e8
static const float NameOffsetY = 0.04f;                                 // 0x005303ec
static const float NameScale = 1.6f;                                    // 0x005303f0
static const float UnderlineOffsetY = 0.04f;                            // 0x005303f4
static const float UnderlineScale = 1.8f;                               // 0x005303f8

// cNameEntry::GetMouseActiveChar(int&, int&, const cMouseControl*)  (OG 0x00425480, 0xdd bytes; PS2 0x320ce0)
// Return (via row/col out-refs) the char-grid cell the mouse cursor is over: a 5x10 grid of cTextString* @+0x104
// (only its active cells, flagged by cell+4 != 0), or a special button (row 5) from the 3 cOverlay* @+0x1cc
// (button 0 gated on <8 players, button 2 gated on !=0 players). -1/-1 when the cursor is over nothing.
void cNameEntry::GetMouseActiveChar(int &row, int &col, const cMouseControl *mouse)
{
    row = -1;
    col = -1;
    if (m_player < 8) {
        int r = 0;
        cTextString **rowBase = m_grid[0];
        for (; r < 5; ) {
            int c = 0;
            cTextString **p = rowBase;
            for (; c < 10; ) {
                cTextString *cell = *p;
                if (cell->text[0] != 0 && mouse->IsCursorWithinStringBounds(cell) != 0) {
                    row = r;
                    col = c;
                    break;
                }
                c++;
                p++;
            }
            if (row != -1)
                break;
            r++;
            rowBase += 10;
        }
    }
    if (row != -1)
        return;
    for (int i = 0; i < 3; i++) {
        cOverlay *btn = m_buttons[i];
        if (btn != 0 && (i != 0 || m_player < 8)
                     && (i != 2 || m_player != 0)
                     && mouse->IsCursorWithinOverlayBounds(btn) != 0) {
            row = 5;
            col = i;
            return;
        }
    }
}

#include <string.h>

// cNameEntry::cNameEntry()  (OG 0x004243b0, 0x71 bytes; PS2 0x31f870) — construct the name-entry widget:
// base cMenuItem(-1); init the cursor/selection scalars (+0x1e8/+0x1ec = -1.0f, +0x1f0/+0x1f4/+0x1f8 = -1);
// store the cNameEntry vtable (over the base's); then zero the character grid (50 dwords @+0x104), the
// +0x1cc/+0x1d0/+0x1d4 slots, and the two 8-entry arrays @+0x5c and @+0x7c. Body-confirmed == PS2 ctor.
// Byte-identical since the mouse position is one sPoint: as two floats, `mov ecx,50` came out after the +0x1f0 store.
// The grid is the PS2 nested 5x10 loop, which VC6 folds to rep stosd.
// The scalars are MEMBER INITIALIZERS (before the compiler's vptr store -- the OG's late position).
cNameEntry::cNameEntry()
    : cMenuItem(-1), m_mousePosition(-1.0f, -1.0f), m_mouseRow(-1), m_mouseCol(-1), m_1f8(-1)
{
    // PS2 0x31f870 shape: nested 5x10 grid zero, then a 3-count button loop, then the 8-slot pair loop.
    for (int r = 0; r < 5; r++)
        for (int c = 0; c < 10; c++)
            m_grid[r][c] = 0;

    for (int b = 0; b < 3; b++)
        m_buttons[b] = 0;

    for (int j = 0; j < 8; j++) {
        m_slots5c[j] = 0;
        m_nameStrings[j] = 0;
    }
}

// The two named highlight colours (PS2 symbols NiceRedColour / NiceBlueColour).
#include "Menu.h"
#include "LeagueTracks.h"
#include "MenuCtor.h"   // cMenuManager::m_activePlayers (+0x218)
#include "GameControl.h"   // gTheGameManager -- owns the sub-manager pointers (split-variable fix)
#include "Secondaries.h"   // cSecondaryManager::m_mouse
#include "EdgeControlData.h"

// The cMENU manager singleton POINTER at 0x005544a8 (NOT the secondary manager -- see Secondaries.h).
// Only its flags word @+0x218 is needed here; bit 0 selects the red highlight over the blue.
// g_menuManager: storage is a cGameManager member -- reached as gTheGameManager.<member> (split-variable fix 2026-12-04)

// cNameEntry::HighlightUnderString(int)  (OG 0x00424d10, 0x55 bytes; PS2 0x320520) -- recolour the player's
// name text under the char grid: white (0xffffffff) when not highlighted, otherwise NiceRed if the menu
// manager's flag bit 0 is set else NiceBlue. The name strings are an 8-entry cTextString* array @+0x7c
// indexed by the player slot @+0x9c (both confirmed by the ctor's zero-fill above), guarded < 8.
// Body-confirmed 1:1 against the twin, which names the local `cBGRA` and the callee
// cTextString::SetColour(const cBGRA&) 0x004b3df0.
void cNameEntry::HighlightUnderString(int on)
{
    cBGRA col(0xffffffffu);
    if (on != 0) {
        // The OG genuinely computes the COMPLEMENT (`not edx; test dl,1`) rather than testing the bit
        // directly -- semantically identical to the twin's `(flags & 1) == 0 -> blue`, but the `not` only
        // appears if the source spells it this way.
        if ((~gTheGameManager.m_menuMgr->m_activePlayers & 1) == 0)
            col = NiceRedColour;
        else
            col = NiceBlueColour;
    }
    if (m_player < 8)
        m_nameStrings[m_player]->SetColour(col);
}

// cNameEntry::AddNameChar(int,int)  (OG 0x00424bb0, 0x81; name LR2.MAP, Name Entry.cpp; the PS2 build
// has no out-of-line body). Un-highlight the name, store the chosen character (row 5 = the button row,
// which appends a space) at the current slot and terminate the name, show it in that slot's text string
// as a one-character wide string, advance the slot and re-highlight.
void cNameEntry::AddNameChar(int row, int col)
{
    HighlightUnderString(0);
    unsigned short c;
    if (row == 5)
        c = ' ';
    else
        c = m_chars[row][col];
    m_name[m_player] = c;
    m_name[m_player + 1] = 0;
    unsigned short str[2];
    str[0] = c;
    str[1] = 0;
    m_slots5c[m_player]->SetText(str, 9, 0);
    m_player++;
    HighlightUnderString(1);
}

// cNameEntry::DeleteNameChar()  (OG 0x00424c40, 0x40 bytes) -- step back one slot, end the name there and
// clear the slot's text string.
void cNameEntry::DeleteNameChar()
{
    HighlightUnderString(0);
    m_player--;
    m_name[m_player] = 0;
    m_slots5c[m_player]->SetText(-1, 0, 0);
    HighlightUnderString(1);
}

// cNameEntry::HighlightActiveChars(int)  (OG 0x00424c80, 0x90; PS2 0x320400) -- body-confirmed.
// Tint whatever the cursor is currently over. The colour is picked exactly as in
// HighlightUnderString above (white when not highlighted, else NiceRed/NiceBlue on the menu
// manager's flag bit 0, via the same `not`-then-test idiom). Row 5 is the special-button row: those
// are cOverlays in the +0x1cc array, and column 2 -- the OK button -- takes an ALPHA instead of a
// colour (0xff when active, 0x7f when not). Every other cell is a cTextString in the +0x104 grid,
// indexed row * 0x28 + col * 4.
void cNameEntry::HighlightActiveChars(int active)
{
    cBGRA col(0xffffffffu);
    if (active != 0) {
        if ((~gTheGameManager.m_menuMgr->m_activePlayers & 1) == 0)
            col = NiceRedColour;
        else
            col = NiceBlueColour;
    }
    if (m_cursorRow == 5) {
        cOverlay *ov = m_buttons[m_cursorCol];
        if (m_cursorCol == 2)
            ov->SetAlpha((unsigned char)(active != 0 ? 0xff : 0x7f));
        else
            ov->SetColour(col);
    } else {
        m_grid[m_cursorRow][m_cursorCol]->SetColour(col);
    }
}

// cNameEntry::End()  (OG 0x00424b10, 0x98; PS2 End__10cNameEntryFv 0x320300) -- body-confirmed vs the twin.
// Free every owned widget, newest-first as the twin's count-down loops do: the 3 special-button overlays,
// the 5x10 char grid, then per player slot the name string (+0x7c) and the +0x5c string; then the base End.
void cNameEntry::End()
{
    int i;
    for (i = 2; i >= 0; i--) {
        if (m_buttons[i] != 0) {
            m_buttons[i]->Free();
            m_buttons[i] = 0;
        }
    }
    for (int r = 4; r >= 0; r--) {
        for (int c = 9; c >= 0; c--) {
            if (m_grid[r][c] != 0) {
                m_grid[r][c]->Free();
                m_grid[r][c] = 0;
            }
        }
    }
    for (i = 7; i >= 0; i--) {
        if (m_nameStrings[i] != 0) {
            m_nameStrings[i]->Free();
            m_nameStrings[i] = 0;
        }
        if (m_slots5c[i] != 0) {
            m_slots5c[i]->Free();
            m_slots5c[i] = 0;
        }
    }
    cMenuItem::End();
}

// cNameEntry::GetName()  (OG 0x00425460, 0x11; PS2 0x320cc0) -- the entered name, or 0 while none is valid.
// The twin's GCC output (ret=0; if(flag) ret=this+0x48) cannot tell a ret-local from an early return; under VC6 the
// ret-local form compiles branchless (mov edx / neg / sbb) while the OG branches (test/jz/lea/ret) == early return.
unsigned short *cNameEntry::GetName()
{
    if (m_nameValid != 0)
        return m_name;
    return 0;
}

// cNameEntry::SetClipWindow(const sPoint&, const sPoint&)  (OG 0x00425560, 0xa2; PS2 0x320e50) --
// body-confirmed vs the twin: base clip first, then every live text string / button overlay, forward order.
void cNameEntry::SetClipWindow(const sPoint &a, const sPoint &b)
{
    cMenuItem::SetClipWindow(a, b);
    int i;
    for (i = 0; i < 8; i++) {
        if (m_slots5c[i] != 0)
            m_slots5c[i]->SetClipWindow(a, b);
        if (m_nameStrings[i] != 0)
            m_nameStrings[i]->SetClipWindow(a, b);
    }
    for (int r = 0; r < 5; r++) {
        for (int c = 0; c < 10; c++) {
            if (m_grid[r][c] != 0)
                m_grid[r][c]->SetClipWindow(a, b);
        }
    }
    for (i = 0; i < 3; i++) {
        if (m_buttons[i] != 0)
            m_buttons[i]->SetClipWindow(a, b);
    }
}

// cNameEntry::FindMenuItemBounds()  (OG 0x00425610, 0x20c bytes; PS2 0x00320f70) -- the box around the name, the
// character grid and the buttons. Does not call the base: it resets both boxes itself.
void cNameEntry::FindMenuItemBounds()
{
    boundsMin = sPoint(1.0f, 1.0f);
    boundsMax = sPoint(0.0f, 0.0f);
    bounds2Min = sPoint(1.0f, 1.0f);
    bounds2Max = sPoint(0.0f, 0.0f);

    sPoint mn, mx;
    int i;
    for (i = 0; i < 16; i++) {
        cTextString *text;
        if (i < 8)
            text = m_nameStrings[i];
        else
            text = m_slots5c[i - 8];
        if (text->text[0] != 0) {
            text->GetStringBounds(mn, mx);
            if (mn.x < boundsMin.x)
                boundsMin.x = mn.x;
            if (mn.y < boundsMin.y)
                boundsMin.y = mn.y;
            if (mx.x > boundsMax.x)
                boundsMax.x = mx.x;
            if (mx.y > boundsMax.y)
                boundsMax.y = mx.y;
        }
    }
    for (int row = 0; row < 5; row++) {
        for (int col = 0; col < 10; col++) {
            if (m_grid[row][col]->text[0] != 0) {
                m_grid[row][col]->GetStringBounds(mn, mx);
                if (mn.x < boundsMin.x)
                    boundsMin.x = mn.x;
                if (mn.y < boundsMin.y)
                    boundsMin.y = mn.y;
                if (mx.x > boundsMax.x)
                    boundsMax.x = mx.x;
                if (mx.y > boundsMax.y)
                    boundsMax.y = mx.y;
            }
        }
    }
    for (i = 0; i < 3; i++) {
        if (m_buttons[i] != 0) {
            m_buttons[i]->GetOverlayBounds(mn, mx);
            if (mn.x < boundsMin.x)
                boundsMin.x = mn.x;
            if (mn.y < boundsMin.y)
                boundsMin.y = mn.y;
            if (mx.x > boundsMax.x)
                boundsMax.x = mx.x;
            if (mx.y > boundsMax.y)
                boundsMax.y = mx.y;
        }
    }
}

// The absolute value by clearing the sign bit, as the helpers in Car.cpp and ScMesh.cpp do. [inferred]
static inline float FloatAbs(float value)
{
    int magnitude = FloatBits(value) & 0x7fffffff;
    return BitsToFloat(magnitude);
}

// cNameEntry::Update(int&, const sEdgeControlData&)  (0x00424d70, PS2 0x00320650) -- move about the keys by mouse, by the
// direction controls or by typing, and press them: a letter or the space bar adds a character, the arrow takes the last
// one off, the tick finishes the name. Returns 2 once the name is finished and 1 when the player backs out.
int cNameEntry::Update(int &result, const sEdgeControlData &ec)
{
    result = -1;
    int row = m_cursorRow;
    int col = m_cursorCol;
    int leftClick = 0;
    int rightClick = 0;
    cMouseControl *mouse = gTheGameManager.m_secondaryMgr->m_mouse;

    if (mouse != 0 && mouse->m_active != 0) {
        if (mouse->m_buttonsPressed & 1)
            leftClick = 1;
        if (mouse->m_buttonsPressed & 2)
            rightClick = 1;
        GetMouseActiveChar(m_mouseRow, m_mouseCol, mouse);
        if (m_mouseRow != -1 && m_mouseCol != -1)
            mouse->SetCursorActive(1);

        sPoint position;
        mouse->GetCursorPosition(position);
        if (FloatAbs(m_mousePosition.x - position.x) > 0.0001f || FloatAbs(m_mousePosition.y - position.y) > 0.0001f || leftClick != 0) {
            if (m_mouseRow != -1 && m_mouseCol != -1) {
                row = m_mouseRow;
                col = m_mouseCol;
                if (row != m_cursorRow || col != m_cursorCol) {
                    HighlightActiveChars(0);
                    m_cursorRow = row;
                    m_cursorCol = col;
                    HighlightActiveChars(1);
                    result = 3;
                }
            }
            m_mousePosition.x = position.x;
            m_mousePosition.y = position.y;
        }
    }

    if (ec.analogEdge & 0xc) {
        row += (ec.analogEdge & 4) ? -1 : 1;
        if (row < 0) {
            row = f14 != 0 ? 5 : 0;
        } else if (row > m_lastRow) {
            if (m_cursorRow == 5) {
                if (row < 5)
                    row = m_lastRow;
                else
                    row = f14 != 0 ? 0 : 5;
            } else {
                row = 5;
            }
        }
        if (row != m_cursorRow) {
            if (row == 5) {
                result = 3;
                col = 0;
            } else {
                if (m_cursorRow == 5) {
                    int above[3] = { 4, 8, 9 };
                    col = above[m_cursorCol];
                }
                if (m_chars[row][col] == 0) {
                    int step = col > 5 ? -1 : 1;
                    do {
                        col += step;
                    } while (m_chars[row][col] == 0);
                }
                result = 3;
            }
        }
    } else if (ec.analogEdge & 3) {
        int step = (ec.analogEdge & 1) ? -1 : 1;
        do {
            int count = 10;
            int wrap = f14;
            if (row == 5) {
                count = 3;
                if (m_player == 0) {
                    wrap = 0;
                    count = 2;
                }
            }
            col += step;
            if (col < 0) {
                if (wrap != 0)
                    col = count - 1;
                else
                    col = m_cursorCol;
            } else if (col > count - 1) {
                if (wrap != 0)
                    col = 0;
                else
                    col = m_cursorCol;
            }
        } while (row != 5 && m_chars[row][col] == 0);
        if (col != m_cursorCol)
            result = 3;
    } else if ((ec.buttonEdge & 1) || (leftClick != 0 && m_mouseRow == m_cursorRow && m_mouseCol == m_cursorCol)) {
        int addChar = 1;
        if (m_cursorRow == 5) {
            switch (m_cursorCol) {
            case 0:
                break;
            case 1:
                addChar = 0;
                if (m_player != 0) {
                    DeleteNameChar();
                    result = 1;
                } else {
                    result = 2;
                }
                break;
            case 2:
                addChar = 0;
                if (m_player != 0) {
                    m_nameValid = 1;
                    result = 0;
                } else {
                    result = 2;
                }
                break;
            }
        }
        if (addChar != 0) {
            result = 0;
            AddNameChar(m_cursorRow, m_cursorCol);
            if (m_player >= 8) {
                row = 5;
                col = 2;
            }
        }
    } else if ((ec.buttonEdge & 0x202) || rightClick != 0) {
        result = 1;
        return 1;
    } else {
        CheckForKeyboardTyping(result, row, col);
    }

    if (result != -1) {
        if (m_player >= 8 && (row != 5 || col == 0)) {
            result = 2;
        } else {
            HighlightActiveChars(0);
            m_cursorRow = row;
            m_cursorCol = col;
            HighlightActiveChars(1);
        }
    }
    return m_nameValid != 0 ? 2 : 0;
}

// [inferred] The first key held down, -1 if there is none.
static inline int GetPressedKey(cInputDevice *keyboard)
{
    for (int key = 0; key < 256; key++) {
        if (keyboard->IsButtonPressed(key))
            return key;
    }
    return -1;
}

// [inferred] The column of a digit on the number pad, 10 for the space bar and -1 for any other key.
static inline int NumberKeyColumn(int key)
{
    int column = -1;
    switch (key) {
    case 57: column = 10; break;
    case 71: column = 7; break;
    case 72: column = 8; break;
    case 73: column = 9; break;
    case 75: column = 4; break;
    case 76: column = 5; break;
    case 77: column = 6; break;
    case 79: column = 1; break;
    case 80: column = 2; break;
    case 81: column = 3; break;
    case 82: column = 0; break;
    }
    return column;
}

// [inferred] The step from a small Latin-1 letter to its capital, 0 for anything else.
static inline int CapitalOffset(unsigned short letter)
{
    int offset = 0;
    if (letter <= 255) {
        unsigned char c = (unsigned char)letter;
        if ((c >= 'a' && c <= 'z') || c >= 0xe0)
            offset = 'A' - 'a';
    }
    return offset;
}

// [inferred] Where a letter is in the grid; row and col stay as they are if it is not there.
static inline void FindLetter(const unsigned short (*chars)[10], int lastRow, unsigned short letter, int &row, int &col)
{
    int found = 0;
    for (int i = 0; i <= lastRow; i++) {
        for (int j = 0; j < 10; j++) {
            if (chars[i][j] == letter) {
                row = i;
                col = j;
                found = 1;
                break;
            }
        }
        if (found)
            break;
    }
}

// cNameEntry::CheckForKeyboardTyping(int&, int&, int&)  (OG 0x004251e0, 0x22e; empty on the PS2, 0x00320cb0) -- a new key on the
// keyboard takes the last character off (backspace), adds a digit or a space, or adds the letter it carries if the grid has it.
void cNameEntry::CheckForKeyboardTyping(int &result, int &row, int &col)
{
    cInputDevice *keyboard = g_inputManager->GetDevice(0, 1);
    if (keyboard == 0)
        return;
    int key = GetPressedKey(keyboard);
    if (key < 0) {
        m_1f8 = -1;
        return;
    }
    if (key == m_1f8)
        return;
    m_1f8 = key;
    if (key == 14) {
        if (m_player > 0) {
            result = 0;
            DeleteNameChar();
            if (m_player == 0) {
                row = 5;
                col = 1;
            } else {
                row = 5;
                col = 2;
            }
        } else {
            result = 2;
        }
        return;
    }

    int charRow = -1;
    int charCol = NumberKeyColumn(key);
    if (charCol != -1) {
        if (charCol == 10) {
            charRow = 5;
            charCol = 0;
        } else {
            charRow = m_lastRow;
        }
    } else {
        sLegoControllerMappings::sMapping mapping;
        mapping.button = key;
        unsigned short *name = cControllerConfig::GetUnicodeStringFromMapping(1, mapping);
        if (name != 0 && name[0] != 0 && name[1] == 0) {
            unsigned short letter = name[0];
            letter = (unsigned short)(letter + CapitalOffset(letter));
            FindLetter(m_chars, m_lastRow, letter, charRow, charCol);
        }
    }
    if (charRow >= 0 && charCol >= 0) {
        if (m_player < 8) {
            result = 0;
            AddNameChar(charRow, charCol);
            row = 5;
            col = 2;
        } else {
            result = 2;
        }
    }
}

// cNameEntry::Initialise(cFont *) (folded onto 0x00416b80; PS2 0x0031f980), ShutDown() (folded onto 0x00479030; PS2 0x0031f990)
void cNameEntry::Initialise(cFont *f)
{
    font = f;
}

void cNameEntry::ShutDown()
{
}

// cNameEntry::Begin(int, const sPoint&, unsigned short*, int)  (OG 0x00424430, 0x6d9; PS2 0x0031f9a0) -- claim the strings and
// the three buttons and lay them out: up to four rows of letters centred on the position (the alphabet is a localised string, split
// evenly over the rows), the digits, the buttons, then the name so far with a dash under every place.
void cNameEntry::Begin(int id, const sPoint &position, unsigned short *name, int wrap)
{
    cMenuItem::Begin();
    selection = id;
    f14 = wrap;

    sTextStringProps textProps;
    textProps.font = font;
    textProps.layer = 9;
    int i;
    for (i = 0; i < 8; i++) {
        m_slots5c[i] = gOverlayManager.GetTextString(textProps, -1);
        m_nameStrings[i] = gOverlayManager.GetTextString(textProps, -1);
    }
    int row, col;
    for (row = 0; row < 5; row++) {
        for (col = 0; col < 10; col++)
            m_grid[row][col] = gOverlayManager.GetTextString(textProps, -1);
    }

    unsigned short *alphabet;
    cLocalisationStringsManager *strings = gOverlayManager.locMgr;
    if (strings->GetString(0xb5, alphabet) == 0)
        return;

    unsigned short *end = alphabet;
    while (*end != 0)
        end++;
    unsigned short *letters = alphabet;
    int count = (int)(end - alphabet);
    m_lastRow = (count + 9) / 10;
    int perRow = count / m_lastRow;
    int extra = count - perRow * m_lastRow;
    int carry = 0;
    float left = position.x - AlphabetGridGap.x * 4.5f;
    sPoint p;
    p.y = position.y + AlphabetOffsetY;
    for (row = 0; row < 4; row++) {
        p.x = left;
        if (perRow & 1)
            p.x += AlphabetGridGap.x * 0.5f;
        int used = 0;
        if (row < m_lastRow) {
            used = perRow;
            carry += extra;
            if (carry >= m_lastRow) {
                used++;
                carry -= m_lastRow;
                p.x -= AlphabetGridGap.x * 0.5f;
            }
        }
        int first = (10 - perRow) >> 1;
        for (col = 0; col < 10; col++) {
            if (col >= first && col < first + used) {
                unsigned short letter[2];
                letter[0] = *letters;
                letter[1] = 0;
                m_chars[row][col] = *letters++;
                m_grid[row][col]->SetPosition(p, -1);
                m_grid[row][col]->SetText(letter, 1, 0.0f);
            } else {
                m_chars[row][col] = 0;
                m_grid[row][col]->SetText(-1, 0, 0.0f);
            }
            p.x += AlphabetGridGap.x;
        }
        if (row < m_lastRow - 1)
            p.y += AlphabetGridGap.y;
    }

    p.y += AlphabetGridGap.y;
    p.x = left;
    for (i = 0; i < 10; i++) {
        m_chars[m_lastRow][i] = (unsigned short)('0' + i);
        unsigned short digit[2];
        digit[0] = m_chars[m_lastRow][i];
        digit[1] = 0;
        m_grid[m_lastRow][i]->SetPosition(p, -1);
        m_grid[m_lastRow][i]->SetText(digit, 1, 0.0f);
        p.x += AlphabetGridGap.x;
    }

    cOverlayTextureManager *textures = gTheGameManager.m_overlayTextureMgr;
    sOverlayProps props;
    props.flags = 1;
    props.i44 = 7;
    for (i = 0; i < 3; i++) {
        m_buttons[i] = gOverlayManager.GetOverlay(props);
        m_buttons[i]->SetTexture(textures->GetTexture(0xaf + i));
        m_buttons[i]->SetLayer(9);
        m_buttons[i]->SetVisibility(1);
        if (i == 2)
            m_buttons[i]->SetAlpha(0x7f);
    }
    p.x = position.x;
    p.y += BottomRowOffsetY;
    m_buttons[0]->SetPosition(p);
    m_buttons[0]->SetSize(BottomRowSpaceBarSize);
    p.x += BottomRowOffset1X;
    m_buttons[1]->SetPosition(p);
    m_buttons[1]->SetSize(BottomRowButtonSize);
    p.x += BottomRowOffset2X;
    m_buttons[2]->SetPosition(p);
    m_buttons[2]->SetSize(BottomRowButtonSize);

    m_player = 0;
    unsigned short *to = m_name;
    unsigned short *from = name;
    do {
        *to++ = *from;
        m_player++;
    } while (*from++ != 0);
    m_player--;

    float nameLeft = position.x - NameCharGap * 3.5f;
    p.x = nameLeft;
    p.y += NameOffsetY;
    unsigned short str[2] = { 0, 0 };
    for (i = 0; i < 8; i++) {
        if (i < m_player)
            str[0] = m_name[i];
        else
            str[0] = 0;
        m_slots5c[i]->SetText(str, 1, 0.0f);
        m_slots5c[i]->SetScale(NameScale);
        m_slots5c[i]->SetPosition(p, -1);
        p.x += NameCharGap;
    }
    p.x = nameLeft;
    p.y += UnderlineOffsetY;
    for (i = 0; i < 8; i++) {
        m_nameStrings[i]->SetText((const unsigned char *)"-", 1, 0.0f);
        m_nameStrings[i]->SetScale(UnderlineScale);
        m_nameStrings[i]->SetPosition(p, -1);
        p.x += NameCharGap;
    }

    m_cursorRow = 5;
    m_cursorCol = 2;
    m_nameValid = 0;
    HighlightActiveChars(1);
    HighlightUnderString(1);
    cMouseControl *mouse = gTheGameManager.m_secondaryMgr->m_mouse;
    if (mouse != 0 && mouse->m_active != 0) {
        mouse->GetCursorPosition(m_mousePosition);
        GetMouseActiveChar(m_mouseRow, m_mouseCol, mouse);
    }
    FindMenuItemBounds();
}
