// League Tracks.cpp — cLeagueTracks (front-end league track-select menu item; cMenuItem-family selector,
// twin of cCarSelect). PS2 twin League Tracks.cpp / cLeagueTracks. Backend base (twin of Select Car.cpp).
// See include/LeagueTracks.h for the anchor + layout.

#include "LeagueTracks.h"
#include "MathsConstants.h"
#include "GameControl.h"     // gTheGameManager
#include "MenuCtor.h"        // cMenuManager::GetMaxTrackNameWidth
#include "Secondaries.h"
#include "EdgeControlData.h"

// Named constants of this file: retail keeps each at an address of its own, plain numbers are shared. Names [inferred].
static const float g_pt025_52fb2c = 0.025f;   // 0x0052fb2c

// [inferred names] Named in the source: retail loads them from memory where a plain number is folded or stored directly.
const float g_leagueRowScale = 0.4f;   // 0x0052fb30

// cLeagueTracks::cLeagueTracks()  (OG 0x00416b20, 0x57 bytes; PS2 0x00334ec0)
cLeagueTracks::cLeagueTracks()
    : cMenuItem(-1), active(0), selected(-1), m_sizeText(0), m_cursor(-1.0f, -1.0f), m_activeOption(-1)
{
    for (int i = 0; i < 10; i++) {
        trackName[i] = 0;
        lapText[i] = 0;
    }
}

// cLeagueTracks::Initialise(cFont *)  (OG 0x00416b80, 0xa bytes) -- keep the menu font. On PS2 it is
// in League Tracks.cpp too. The equal overrides of ten other menu items are folded onto it; cMenuItem's own is 0x00419720.
void cLeagueTracks::Initialise(cFont *f)
{
    font = f;
}

// cLeagueTracks::SetControlsActive(int)  (OG 0x00416fe0, 0x25 bytes; PS2 0x00335540) — set the active flag
// @+0x48; when activating, reset the selection idx @+0x4c, (re)build the track strings, and set the flag
// @+0x58. Body-confirmed vs PS2 0x335540.
void cLeagueTracks::SetControlsActive(int active)
{
    this->active = active;
    if (active != 0) {
        selected = 0;
        SetTrackStrings();
        stringsBuilt = 1;
    }
}

// cLeagueTracks::GetMouseActiveOption(int&, const cMouseControl*)  (OG 0x00417410, 0x40 bytes; PS2 0x00335af0)
// — return (via `out`) the index of the first track string (@+0x5c array, 10 entries) whose bounds contain
// the mouse cursor, or -1 if none. Body-confirmed vs PS2 0x335af0.
void cLeagueTracks::GetMouseActiveOption(int &out, const cMouseControl *mouse)
{
    // BYTE-MATCH under the `pack` backend (was a documented reg-alloc floor at 39% on base — cracked
    // 2026-07-25 by dropping the `char *b = this` local AND flipping backend base->pack, which reproduces
    // the OG's i=ESI/ptr=EDI assignment + duplicated epilogue). Prior "every source shape" note never tried pack.
    out = -1;
    int i = 0;
    cTextString **p = trackName;
    do {
        if (mouse->IsCursorWithinStringBounds(*p) != 0) {
            out = i;
            return;
        }
        i = i + 1;
        p = p + 1;
    } while (i < 10);
}

// cLeagueTracks::HighlightString(int, int)  (OG 0x00417230, 0xc9 bytes; PS2 0x00335840) — recolour the
// two cTextStrings of row `index` (the name array @+0x5c and the subtitle array @+0x84, both 10 entries)
// and set or clear their highlight bit 0x40 @str+0x228. Selected rows take NiceRedColour and get the bit;
// unselected rows are opaque white if the league is unlocked (index < gpRaceData+0x1a6c) and 200-alpha
// white if it is still locked. Body-confirmed vs PS2 0x335840 (the flag word is PS2 +0x224 / PC +0x228).
void cLeagueTracks::HighlightString(int index, int selected)
{
    cTextString *name = trackName[index];
    cTextString *sub  = lapText[index];

    cBGRA colour;
    int highlighted = 0;
    if (selected != 0) {
        highlighted = 1;
        colour = NiceRedColour;
    } else if (index >= gpRaceData->m_numLeagueRaces) {
        // LOCKED is the fall-through arm: the OG emits `jl` to the white branch, so the comparison
        // must be written `>=` with the dimmed case first. Writing `<` first emits `jge` and diverges.
        cBGRA dim;
        dim.b = 0xff;
        dim.g = 0xff;
        dim.r = 0xff;
        dim.a = 0xc8;
        colour = dim;
    } else {
        *(int *)&colour = -1;               // opaque white as one dword, matching the OG store
    }

    name->SetColour(colour);
    sub->SetColour(colour);

    if (highlighted) {
        name->props.styleFlags |= 0x40;
        sub->props.styleFlags |= 0x40;
    } else {
        name->props.styleFlags &= ~0x40u;
        sub->props.styleFlags &= ~0x40u;
    }
}

// 0x0052fb30 = 0.4f and 0x0052fb2c = 0.025f are float GLOBALS, not literals. The OG passes the scale as
// `mov eax,[0x52fb30]; push eax` -- a LOAD then a push -- where a literal compiles to `push 3ECCCCCDh`;
// and it loads the row pitch with `fld [0x52fb2c]` BEFORE its addend. This is the same global-vs-literal
// question 15i left open on 0x005326a0, and the push form is what makes it decidable here.

// cLeagueTracks::SetTrackStrings()  (OG 0x00417010, 0x200; PS2 SetTrackStrings__13cLeagueTracksFv
// @0x335580) -- fill the ten league-table rows: a track-name string id per row, the lap count formatted
// as two ASCII digits in the second column, both scaled and positioned down a running cursor, and the
// selected row highlighted.
//
// *** SIZE 0x200 CONFIRMED BY A NON-STANDARD MECHANISM: THERE IS NO `90` PADDING RUN. The bare `ret` is
// at 0x0041720f and the switch's 5-ENTRY JUMP TABLE occupies 0x00417210..0x00417223 immediately after it
// (targets 0x417105/0x41710c/0x417113/0x41711a/0x417121). Size = (0x0041720f + 1) - 0x00417010 = 0x200.
// A padding scan would run straight past the end into the table. BARE `ret` = ZERO stack args. ***
//
// *** esp TRAP: `sub esp,0x30` runs at the top but the FOUR PUSHES (ebx/ebp/esi/edi) land ~0x6e bytes
// into the body at 0x0041707e, so the identical text `[esp+0x20]` means orig-0x10 BEFORE them and
// orig-0x20 AFTER. Verified twice: head `[esp+0x14]` == body `[esp+0x24]` == the row count, and head
// `[esp+0x1c]` == body `[esp+0x2c]` == `this`. Every offset below was read with the body split at that
// address. ***
//
// FRAME (0x30, exact): orig-0x30..-0x2d = the 4-byte digit buffer; -0x2c = the selected row; -0x28 = the
// loop index; -0x24/-0x20/-0x18 = the three based-addressing constants; -0x1c = the row count; -0x14 =
// `this`; -0x10/-0xc = p1 and -8/-4 = p2, two sPoints.
//
// The OG reaches the gpRaceData arrays through preloaded (K - this) constants added to a cursor walking
// `this + 0x84 + i*4`. That is VC6 CSE-ing the index against a cursor it already needs for the two string
// arrays -- an addressing artifact, not a source-level variable (14w) -- so the natural indexed form is
// written here.
//
// TRIAGE: every FP chain holds exactly ONE live ST slot; no FXCH, no FLD STn, no argument reduction.
void cLeagueTracks::SetTrackStrings()
{
    int count = gpRaceData->m_numLeagueRaces;

    sPoint p1 = pos;
    float half = nameWidth * 0.5f;
    p1.x -= half;
    sPoint p2 = p1;
    half = lapWidth * 0.5f;
    p2.x += half;

    // Assigned then conditionally overwritten -- the OG stores [this+0x4c] first and only replaces it
    // with -1 when [this+0x48] is zero. A ternary emits the branch the other way round.
    int sel = selected;
    if (active == 0)
        sel = -1;

    for (int i = 0; i < 10; i++) {
        cTextString *name = trackName[i];
        cTextString *sub  = lapText[i];

        // INVERTED: the OG's `cmp ebx,ecx / jl <process>` jumps TO the process arm, so the "-------"
        // arm is the FALL-THROUGH and must come first in the source (the 14r/15a branch-arm lever).
        if (i >= count) {
            name->SetText((unsigned char *)"-------", 1, 0.0f);
            sub->SetText(-1, 0, 0.0f);
        } else {
            // The arms add one MORE than the per-world bases because the track index is decremented
            // first (`dec eax` precedes the switch).
            int id = gpRaceData->m_leagueTrack[i] - 1;
            switch (gpRaceData->m_leagueKind[i]) {
            case 0:  id += 0x92; break;
            case 1:  id += 0x8d; break;
            case 2:  id += 0x97; break;
            case 3:  id += 0x9c; break;
            case 4:  id += 0xa1; break;
            default: id = -1;    break;
            }
            name->SetText(id, 1, 0.0f);

            int laps = gpRaceData->m_leagueLaps[i];
            char buf[4];
            buf[0] = ' ';
            buf[3] = 0;
            buf[1] = (char)(laps / 10 % 10 + '0');
            buf[2] = (char)(laps % 10 + '0');
            sub->SetText((unsigned char *)buf, 4, 0.0f);
        }

        name->SetScale(g_leagueRowScale);
        sub->SetScale(g_leagueRowScale);
        name->SetPosition(p1, -1);
        p1.y = g_pt025_52fb2c + p1.y;
        sub->SetPosition(p2, -1);
        p2.y = p1.y;
        HighlightString(i, i == sel);
    }
}

// cLeagueTracks::ShutDown() (folded onto 0x00479030; PS2 0x00334f50)
void cLeagueTracks::ShutDown()
{
}

// cLeagueTracks::Begin(int, const sPoint &, int)  (OG 0x00416b90, 0x20c bytes; PS2 0x00334f60) -- measure the
// two columns, then build the ten rows of two strings each.
void cLeagueTracks::Begin(int item, const sPoint &position, int wrap)
{
    cMenuItem::Begin();
    selection = item;
    f14 = wrap;
    selected = -1;
    pos = position;

    sTextStringProps props;
    props.font = font;

    m_sizeText = gOverlayManager.GetTextString(props, -1);
    lapWidth = 0.0f;
    nameWidth = 0.0f;
    if (m_sizeText != 0) {
        lapWidth = gTheGameManager.m_menuMgr->GetMaxTrackNameWidth(-1, m_sizeText);
        lapWidth *= g_leagueRowScale;
        m_sizeText->SetText((unsigned char *)" 99", 4, 0.0f);
        nameWidth = m_sizeText->cachedWidth;
        nameWidth *= g_leagueRowScale;
        m_sizeText->Free();
    }

    props.layer = 9;
    int i;
    for (i = 0; i < 10; i++) {
        trackName[i] = gOverlayManager.GetTextString(props, -1);
        lapText[i] = gOverlayManager.GetTextString(props, -1);
    }

    sPoint p1 = position;
    p1.x = p1.x - nameWidth * 0.5f;
    sPoint p2 = p1;
    p2.x = lapWidth * 0.5f + p1.x;
    for (i = 0; i < 10; i++) {
        trackName[i]->SetPosition(p1, -1);
        lapText[i]->SetPosition(p2, -1);
        p1.y = g_pt025_52fb2c + p1.y;
        p2.y = p1.y;
    }
    SetTrackStrings();

    cMouseControl *mouse = gTheGameManager.m_secondaryMgr->m_mouse;
    if (mouse != 0 && mouse->m_active != 0) {
        mouse->GetCursorPosition(m_cursor);
        GetMouseActiveOption(m_activeOption, mouse);
    }
    FindMenuItemBounds();
}

// cLeagueTracks::End()  (OG 0x00416da0, 0x45 bytes; PS2 0x00335220)
void cLeagueTracks::End()
{
    for (int i = 9; i >= 0; i--) {
        if (lapText[i] != 0) {
            lapText[i]->Free();
            lapText[i] = 0;
        }
        if (trackName[i] != 0) {
            trackName[i]->Free();
            trackName[i] = 0;
        }
    }
    cMenuItem::End();
}

// cLeagueTracks::Update(int &, const sEdgeControlData &)  (OG 0x00416df0; PS2 0x003352a0) -- pick a row with the pad or the
// mouse. Returns 2 when a row was chosen; `result` is 0 then, 1 when the table was left, 3 when the row changed.
int cLeagueTracks::Update(int &result, const sEdgeControlData &ec)
{
    int status = 0;
    int numRows;
    result = -1;
    int inUse = active;
    if (stringsBuilt != 0) {
        if (ec.buttonEdge == 0)
            stringsBuilt = 0;
        else
            inUse = 0;
    }

    int row = selected;
    if (inUse) {
        numRows = gpRaceData->m_numLeagueRaces;
        if (ec.analogEdge & 4)
            row--;
        else if (ec.analogEdge & 8)
            row++;

        int clicked = 0;
        cMouseControl *mouse = gTheGameManager.m_secondaryMgr->m_mouse;
        if (mouse != 0 && mouse->m_active != 0) {
            if (mouse->m_buttonsPressed & 1)
                clicked = 1;
            GetMouseActiveOption(m_activeOption, mouse);
            if (m_activeOption != -1)
                mouse->SetCursorActive(1);
            sPoint cursor;
            mouse->GetCursorPosition(cursor);
            if (!(m_cursor == cursor)) {
                if (m_activeOption != -1)
                    row = m_activeOption;
                m_cursor = cursor;
            }
            if (clicked && m_activeOption != -1)
                row = m_activeOption;
        }

        if (row < 0)
            row = f14 ? numRows - 1 : 0;
        else if (row >= numRows)
            row = f14 ? 0 : numRows - 1;

        if ((ec.buttonEdge & 1) || (clicked && m_activeOption == row)) {
            SetControlsActive(0);
            status = 2;
            result = 0;
        } else if (ec.buttonEdge & 0x202) {
            SetControlsActive(0);
            row = -1;
            result = 1;
        }
    }

    if (row != selected) {
        selected = row;
        if (row != -1)
            result = 3;
        SetTrackStrings();
    } else if (active == 0) {
        SetTrackStrings();
    }
    return status;
}

// cLeagueTracks::SetClipWindow(const sPoint &, const sPoint &)  (OG 0x00417300, 0x48 bytes; PS2 0x00335970)
void cLeagueTracks::SetClipWindow(const sPoint &mn, const sPoint &mx)
{
    cMenuItem::SetClipWindow(mn, mx);
    for (int i = 0; i < 10; i++) {
        if (trackName[i] != 0)
            trackName[i]->SetClipWindow(mn, mx);
        if (lapText[i] != 0)
            lapText[i]->SetClipWindow(mn, mx);
    }
}

// cLeagueTracks::FindMenuItemBounds()  (OG 0x00417350, 0xbb bytes; PS2 0x00335a00) -- the height comes from the
// rows in use, the width from the two column widths.
void cLeagueTracks::FindMenuItemBounds()
{
    boundsMin = sPoint(1.0f, 1.0f);
    boundsMax = sPoint(0.0f, 0.0f);
    for (int i = 0; i < 10; i++) {
        if (trackName[i]->text[0] != 0) {
            sPoint mn, mx;
            trackName[i]->GetStringBounds(mn, mx);
            if (mn.y < boundsMin.y)
                boundsMin.y = mn.y;
            if (mx.y > boundsMax.y)
                boundsMax.y = mx.y;
        }
    }
    float half = (nameWidth + lapWidth) * 0.5f;
    boundsMin.x = pos.x - half;
    boundsMax.x = pos.x + half;
}

// cLeagueTracks::SetNewPosition(const sPoint &)  (OG 0x00417450, 0x100 bytes; PS2 0x00335b70) -- move the table.
void cLeagueTracks::SetNewPosition(const sPoint &position)
{
    if (!(pos == position)) {
        pos = position;
        sPoint p1 = position;
        sPoint p2 = p1;
        p1.x -= nameWidth * 0.5f;
        p2.x += lapWidth * 0.5f;
        for (int i = 0; i < 10; i++) {
            trackName[i]->SetPosition(p1, -1);
            lapText[i]->SetPosition(p2, -1);
            p1.y = g_pt025_52fb2c + p1.y;
            p2.y = p1.y;
        }
        SetTrackStrings();
        FindMenuItemBounds();
    }
}
