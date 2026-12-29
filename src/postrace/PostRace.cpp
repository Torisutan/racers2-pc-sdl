// PostRace.cpp -- cPostRaceInfo, the results panel of the post-race menu. PS2 oracle: Post Race.cpp.
// See include/PostRace.h. Backend sp5.

#include "PostRace.h"
#include "GameData.h"   // gpGameData -- the player names
#include "RaceData.h"   // gpRaceData
#include "MathsConstants.h"

#include <stdio.h>
#include <iterator>      // std::size

// Layout of the two player rows, measured from the panel's own position. Names [inferred].
static const float RowHeight = 0.05f;          // 0x00530488
static const float NameOffset = 0.15f;         // 0x0053048c
static const float WinsOffset = 0.2f;          // 0x00530490
static const float PostRaceTextScale = 1.0f;   // 0x00530494

// cPostRaceInfo::cPostRaceInfo()  (OG 0x00426430, 0x22 bytes; PS2 0x00355d10)
cPostRaceInfo::cPostRaceInfo() : cMenuItem(-1)
{
    for (int i = 0; i < 6; i++)
        m_texts[i] = 0;
}

// cPostRaceInfo::Initialise(cFont *) (folded onto 0x00416b80; PS2 0x00355d70), ShutDown() (folded onto 0x00479030; PS2 0x00355d80)
void cPostRaceInfo::Initialise(cFont *f)
{
    font = f;
}

void cPostRaceInfo::ShutDown()
{
}

// cPostRaceInfo::Begin(int, const sPoint &)  (OG 0x00426460, 0x1fe bytes; PS2 0x00355d90) -- after a league race:
// the title (0x143 while races remain, else 0x142), then per player a row with the name and the races won.
void cPostRaceInfo::Begin(int id, const sPoint &position)
{
    cMenuItem::Begin();
    selection = id;

    sTextStringProps props;
    props.font = font;
    props.layer = 9;

    switch (gpRaceData->m_gameMode) {
    case 2:
        sPoint pos = position;
        m_texts[0] = gOverlayManager.GetTextString(props, -1);
        m_texts[0]->SetScale(PostRaceTextScale);
        int title;
        if (gpRaceData->m_leagueRace < gpRaceData->m_numLeagueRaces)
            title = 0x143;
        else
            title = 0x142;
        m_texts[0]->SetText(title, 1, 0.0f);
        m_texts[0]->SetPosition(pos, -1);

        cTextString **text = &m_texts[1];
        for (int i = 0; i < 2; i++) {
            pos.y += RowHeight;
            pos.x = position.x - NameOffset;
            *text = gOverlayManager.GetTextString(props, -1);
            (*text)->SetScale(PostRaceTextScale);
            (*text)->SetText(gpGameData->m_names[i].name, 1, 0.0f);
            (*text)->SetPosition(pos, -1);
            text++;

            pos.x = position.x + WinsOffset;
            *text = gOverlayManager.GetTextString(props, -1);
            (*text)->SetScale(PostRaceTextScale);
            static char buffer[8];   // 0x00561a28  [size inferred: the next object is 8 bytes on]
            snprintf(buffer, std::size(buffer), "%d", i == 0 ? gpRaceData->m_hostWins : gpRaceData->m_leagueRace - gpRaceData->m_hostWins);
            (*text)->SetText((const unsigned char *)buffer, 4, 0.0f);
            (*text)->SetPosition(pos, -1);
            text++;
        }
        break;
    }

    FindMenuItemBounds();
}

// cPostRaceInfo::End()  (OG 0x00426660, 0x2f bytes; PS2 0x00356070)
void cPostRaceInfo::End()
{
    for (int i = 5; i >= 0; i--) {
        if (m_texts[i] != 0) {
            m_texts[i]->Free();
            m_texts[i] = 0;
        }
    }
    cMenuItem::End();
}

// cPostRaceInfo::SetClipWindow(const sPoint &, const sPoint &)  (OG 0x00426690, 0x37 bytes; PS2 0x003560e0)
void cPostRaceInfo::SetClipWindow(const sPoint &a, const sPoint &b)
{
    cMenuItem::SetClipWindow(a, b);
    for (int i = 0; i < 6; i++) {
        if (m_texts[i] != 0)
            m_texts[i]->SetClipWindow(a, b);
    }
}

// cPostRaceInfo::FindMenuItemBounds()  (OG 0x004266d0, 0xc9 bytes; PS2 0x00356160) -- the box around every text
// in use.
void cPostRaceInfo::FindMenuItemBounds()
{
    boundsMin = sPoint(1.0f, 1.0f);
    boundsMax = sPoint(0.0f, 0.0f);
    for (int i = 0; i < 6; i++) {
        if (m_texts[i] != 0 && m_texts[i]->text[0] != 0) {
            sPoint mn, mx;
            m_texts[i]->GetStringBounds(mn, mx);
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
