#ifndef LR2_NAMEENTRY_H
#define LR2_NAMEENTRY_H
#include "LayoutCheck.h"

// Name Entry.cpp — cNameEntry: the on-screen name-entry widget (a cMenuItem subclass with a character
// grid + cursor/selection state). PS2 oracle: Name Entry.cpp. PC cluster ~0x004243b0-0x00425560.
#include "MenuItems.h"   // canonical cMenuItem base (ctor 0x004196f0; polymorphic since 2026-12-04)
// (vtable retail 0x00530400 -- compiler-stored by the ctor)

struct cTextString;     // Overlay.h
struct cOverlay;        // Overlay.h
struct cMouseControl;   // Mouse Control.cpp — the cursor hit-test helper (full view in NameEntry.cpp)

struct cNameEntry : cMenuItem {
    cNameEntry();   // 0x004243b0 (PS2 __ct__10cNameEntryFv 0x31f870)
    // Lay out the name line, the keys and the buttons around `position`, starting from the name given.
    void Initialise(cFont *f);                              // folded onto 0x00416b80 (PS2 0x0031f980)
    void ShutDown();                                        // folded onto 0x00479030 (PS2 0x0031f990)
    void Begin(int id, const sPoint &position, unsigned short *name, int wrap);   // 0x00424430 (PS2 0x0031f9a0)
    // find the char-grid cell (or special button, row 5) the mouse cursor is over; outputs -1/-1 if none.
    void GetMouseActiveChar(int &row, int &col, const cMouseControl *mouse);   // 0x00425480 (PS2 0x320ce0)
    // Tint the player's name text: red/blue when highlighted, white (0xffffffff) when not.
    void HighlightUnderString(int on);                                        // 0x00424d10 (PS2 0x320520)
    // Tint the char-grid cell (or special button) at the current cursor row/col @+0x1dc/+0x1e0.
    void HighlightActiveChars(int active);                                    // 0x00424c80 (PS2 0x320400)
    // the entered name string (wide). cMenuManager::GetNameEntryString 0x00423940 calls it.
    unsigned short *GetName();                                                // 0x00425460 (PS2 __..GetName 0x320cc0)
    // cMenuItem overrides (vtable slots 3 / 5): free / clip every owned text string and button overlay.
    void FindMenuItemBounds();                                                // 0x00425610 (PS2 0x320f70) [slot 0]
    void End();                                                               // 0x00424b10 (PS2 End__10cNameEntryFv 0x320300)
    void SetClipWindow(const sPoint &a, const sPoint &b);                     // 0x00425560 (PS2 0x320e50)
    int  Update(int &result, const sEdgeControlData &ec);                      // 0x00424d70 (PS2 0x320650) [slot 4]
    void CheckForKeyboardTyping(int &result, int &row, int &col);              // 0x004251e0 (PS2 0x320cb0)
    // append the grid char at (row,col) -- row 5 (buttons) appends a space -- and advance the player slot.
    void AddNameChar(int row, int col);                                       // 0x00424bb0 (LR2.MAP; no PS2 body)
    // take the last character off again [inferred]
    void DeleteNameChar();                                                    // 0x00424c40

    // Own data (04.12.2026) from the ctor 0x004243b0 and the bodies in Name Entry.cpp; names [inferred].
    unsigned short m_name[10];          // +0x48  the entered (wide) name; GetName returns it while m_nameValid
    cTextString *m_slots5c[8];          // +0x5c  per-player text strings (End frees / SetClipWindow clips them) [role TODO]
    cTextString *m_nameStrings[8];      // +0x7c  per-player name text (HighlightUnderString)
    int          m_player;              // +0x9c  current player slot; the grid is live while < 8
    unsigned short m_chars[5][10];      // +0xa0  the grid's characters (AddNameChar reads row*10+col) [name inferred]
    cTextString *m_grid[5][10];         // +0x104 character grid (a cell is live when its text is non-empty)
    cOverlay    *m_buttons[3];          // +0x1cc special-button row (row 5); [2] = OK (alpha-highlighted)
    int          m_lastRow;             // +0x1d8 last row of characters in use (Update steps from it to the keys)
    int          m_cursorRow;           // +0x1dc cursor row (5 = button row)
    int          m_cursorCol;           // +0x1e0 cursor column
    int          m_nameValid;           // +0x1e4 GetName yields m_name only while non-zero [inferred]
    sPoint       m_mousePosition;       // +0x1e8 where the mouse was when it last chose a key; Begin asks the mouse for it whole
    int          m_mouseRow;            // +0x1f0 the key under the mouse, -1 = none
    int          m_mouseCol;            // +0x1f4
    int          m_1f8;                 // +0x1f8 ctor -1
};
LR2_CHECK((unsigned)&((cNameEntry *)0)->m_grid == 0x104 && (unsigned)&((cNameEntry *)0)->m_chars == 0xa0 && (unsigned)&((cNameEntry *)0)->m_1f8 == 0x1f8);

#endif // LR2_NAMEENTRY_H
