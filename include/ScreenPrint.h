#ifndef LR2_SCREENPRINT_H
#define LR2_SCREENPRINT_H

// screenprint.cpp — cScreenPrint (debug on-screen text printer). PS2 twin screenprint.cpp / cScreenPrint.
// cObject-derived (vtable 0x005325b8); holds a 4-slot cTextString* array @+0x58..+0x64. Its GetObjectSize
// (returns 0x68) ICF-folds to cStartOfRace::GetObjectSize (0x00410380), so it is not a unique anchor;
// ShutDownObject (unique) was located by byte-searching that folded GetObjectSize address in the vtables.
// Backend base. The cScreenPrint struct is owned by GameControl.h (canonical home) -- ShutDownObject +
// BaseShutDownObject were added there; this header only carries the string-free view.

#include "GameControl.h"   // canonical cScreenPrint (FixUpFonts + ShutDownObject + BaseShutDownObject)

// cTextString view (declared-only, reloc-masked) — Free (teardown) + SetText (blank a slot) + SetFont (FixUpFonts).
#include "Overlay.h"   // cTextString spine -- Free 0x004b3920 / SetText(int,int,float) 0x004b3b10 /
                       // SetFont(cFont&) 0x004b3e40 are all already declared there.

// The shared CD/menu font manager (declared as cCDFontMgr* elsewhere); field0 = the current cFont*.
#include "Font.h"   // cLegoFontManager @0x005544c4; its m_fonts[0] is the "current font"

#endif // LR2_SCREENPRINT_H
