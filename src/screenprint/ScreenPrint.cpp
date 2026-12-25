// screenprint.cpp — cScreenPrint (debug on-screen text printer). PS2 twin screenprint.cpp / cScreenPrint.
// Backend base.

#include "ScreenPrint.h"
#include "Overlay.h"   // gOverlayManager (0x00655228, declared in its compiland header)
#include "GameControl.h"   // gTheGameManager -- owns the sub-manager pointers (split-variable fix)
#include "MathsConstants.h"
#include "DebugHandling.h" // Fatal
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

// cScreenPrint::ShutDownObject()  (OG 0x0045f870, 0x2f bytes; PS2 0x00278410, vtable slot 7) — free the 4 debug
// text strings (@+0x58..+0x64, walked BACKWARD from +0x64, null-checked, nulled) then run the cObject base teardown.
void cScreenPrint::ShutDownObject()
{
    for (int i = 3; i >= 0; i--)
        if (m_strings[i] != 0) { m_strings[i]->Free(); m_strings[i] = 0; }
    cObject::ShutDownObject();                      // cObject::ShutDownObject 0x004a2fe0 (real base teardown)
}

// cScreenPrint::ClearString(int idx)  (OG 0x0045f930, 0x1a bytes; PS2 0x00278560) — blank one debug line:
// fetch string[idx] from the @+0x58 array and, if present, reset it via SetText(-1, 0, 0.0f).
void cScreenPrint::ClearString(int idx)
{
    cTextString *s = m_strings[idx];
    if (s != 0)
        s->SetText(-1, 0, 0.0f);
}

// cScreenPrint::SetStringText(unsigned char *text, int idx)  (OG 0x0045f900, 0x23 bytes) -- set one debug
// line to an ASCII string. THE NAME IS A REPO-LOCAL PLACEHOLDER (see the decl in GameControl.h); ps2_name is
// left EMPTY on the row rather than invented.
//
// SHAPES PINNED FROM THE LISTING:
//  (1) THE ONLY GUARD IS THE FONT, NOT THE STRING. `mov eax,[0x005544c4]; cmp dword ptr [eax],0; jz ret`
//      tests g_legoFontMgr->m_fonts[0] -- the CURRENT font. The +0x58 slot is then dereferenced with NO
//      null check, which is what separates this from ClearString above (`test ecx,ecx` on the slot).
//  (2) ARGUMENT ORDER IS text FIRST: [esp+4] is the pointer that ends up pushed as SetText's first
//      argument, [esp+8] is the index that scales the +0x58 array. `ret 8` = two stack args on __thiscall.
//  (3) `SetText(text, 0, 0.0f)` -- the ASCII overload 0x004b3b70; both trailing arguments are `push 0`
//      (0.0f's bit pattern is a zero dword), so the two `6a 00` are the flags and the float.
void cScreenPrint::SetStringText(unsigned char *text, int idx)
{
    if (gTheGameManager.m_fontMgr->m_fonts[0] != 0)
        m_strings[idx]->SetText(text, 0, 0.0f);
}

// cScreenPrint::FixUpFonts()  (OG 0x0045f8d0, 0x28 bytes; PS2 0x002784f0) — reapply the current global font to all
// 4 debug strings: fetch (void *)g_legoFontMgr->m_fonts[0] once, then for each present string @+0x58..+0x64 call SetFont(font).
void cScreenPrint::FixUpFonts()
{
    void *font = (void *)gTheGameManager.m_fontMgr->m_fonts[0];
    cTextString **ts = m_strings;
    int i = 0;
    do {
        if (*ts != 0)
            (*ts)->SetFont(*(cFont *)font);
        ts++;
        i++;
    } while (i < 4);
}

// cScreenPrint::UpdateObject(float dt)  (OG 0x0045f8a0, 0x2e bytes; PS2 0x00278480) — per-frame: while no debug
// font is loaded ((void *)g_legoFontMgr->m_fonts[0] == 0) blank all 4 lines and report active (1); once a font exists, do nothing (0).
int cScreenPrint::UpdateObject(float /*dt*/)
{
    if ((void *)gTheGameManager.m_fontMgr->m_fonts[0] == 0) {
        int i = 0;
        do {
            ClearString(i);
            i++;
        } while (i < 4);
        return 1;
    }
    return 0;
}


// cScreenPrint::InitialiseObject()  (OG 0x0045f7a0, 0xcb bytes; PS2 0x00278300, vtable slot 4) -- run the
// cObject base init, then create the four debug text strings into +0x58..+0x64 from a single
// sTextStringProps, stepping the line's y position by 0.04f each time.
//
// SIZE 0xcb RE-DERIVED AND CONFIRMED: `ret` at 0x0045f86a, five `90` bytes, next function
// cScreenPrint::ShutDownObject at the 16-byte-aligned 0x0045f870.
//
// The props block starts from the inline sTextStringProps default ctor (PS2 0x00278300 expands it too).
void cScreenPrint::InitialiseObject()
{
    cObject::InitialiseObject();                    // cObject::InitialiseObject 0x004a2f10

    sTextStringProps props;
    sPoint pt2;
    float  acc;

    pt2.x = 0.1f;
    props.font = 0;
    props.layer = 0xe;
    acc = 0.0f;

    for (int i = 0; i < 4; i++) {
        pt2.y = acc + 0.7f;
        props.position = pt2;
        m_strings[i] = gOverlayManager.GetTextString(props, -1);
        acc = acc + 0.04f;
    }
}

// PC 0x0045f770, PS2 0x00278280.
cScreenPrint::cScreenPrint(sInitScreenPrint &init) : cObject(9, &init, 0)
{
}

// PC 0x0045f950, PS2 0x002785a0 -- printf into one of the four debug lines.
void cScreenPrint::PrintSpec(int idx, const char *format, ...)
{
    char text[0x200];
    va_list args;
    va_start(args, format);
    int length = vsnprintf(text, sizeof(text), format, args);
    va_end(args);
    if (length >= (int)sizeof(text))
        Fatal("TempString too small in ScreenPrinter()");
    SetStringText((unsigned char *)text, idx);
}
