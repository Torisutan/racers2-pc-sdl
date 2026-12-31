// NetworkMenu.cpp -- cLobbyDetailsDisplay, the race, server and player panels of the network lobby. PS2 oracle:
// Network menu.cpp. See include/NetworkMenu.h. Backend sp5.

#include "NetworkMenu.h"
#include "GameControl.h"   // gTheGameManager
#include "MenuCtor.h"      // cMenuManager::GetMaxTrackNameWidth
#include "Menu.h"          // NiceRedColour, MenuTabOffset
#include "MathsConstants.h"
#include "NetworkControl.h"
#include "NetworkTexts.h"
#include "OverlayTextures.h"

// Where the parts of the race panel sit. Names from LR2.MAP.
static const sPoint WorldIconOffset(0.18f, 0.1f);       // 0x00561a10
static const sPoint TrackNameOffset(0.18f, 0.17f);      // 0x00561a20
static const sPoint RaceTypeStringOffset(0.18f, 0.0f);  // 0x00561a08

// Sizes of the three panels. Names [inferred].
static const float RaceDetailsHalfWidth = 0.05f;        // 0x0053042c
static const float RaceDetailsRowHeight = 0.05f;        // 0x00530430
static const float TrackNameScale = 0.5f;               // 0x00530434
static const float RaceTypeScale = 0.5f;                // 0x00530438
static const float RaceOptionsGap = 0.035f, RaceOptionsRowHeight = 0.025f, RaceOptionsScale = 0.4f;     // port: below the name of the track
static const float PlayerRowHeight = 0.05f;             // 0x0053043c
static const float ServerDetailsScale = 0.75f;          // 0x00530440
static const float ChatScale = 0.65f;                   // 0x00530444
static const unsigned char ChatCursorString[] = "-";     // 0x00530448
static const float ServerDetailsWidth = 0.5f;           // 0x0053044c
static const float PlayerDetailsWidth = 0.5f;           // 0x00530450

// cLobbyDetailsDisplay::cLobbyDetailsDisplay()  (OG 0x004258d0, 0x28 bytes; PS2 0x0032cdf0)
cLobbyDetailsDisplay::cLobbyDetailsDisplay() : cMenuItem(-1)
{
    for (int i = 0; i < 12; i++)
        m_texts[i] = 0;
    m_overlay = 0;
}

// cLobbyDetailsDisplay::Initialise(cFont *) (folded onto 0x00416b80; PS2 0x0032ce50), ShutDown() (folded onto 0x00479030; PS2 0x0032ce60)
void cLobbyDetailsDisplay::Initialise(cFont *f)
{
    font = f;
}

void cLobbyDetailsDisplay::ShutDown()
{
}

// cLobbyDetailsDisplay::Begin(int, const sPoint &, eLobbyDetailsMode)  (OG 0x00425900, 0x465 bytes) -- take twelve
// strings and the track picture, then lay out the panel: the eight players with the track and the race type beside them,
// the two lines of the server panel, or the ten chat lines.
void cLobbyDetailsDisplay::Begin(int item, const sPoint &position, int mode)
{
    cMenuItem::Begin();
    selection = item;
    m_mode = mode;
    m_position = position;

    sTextStringProps textProps;
    textProps.font = font;
    textProps.layer = 9;
    int i;
    int line = 0;
    for (i = 0; i < 12; i++)
        m_texts[i] = gOverlayManager.GetTextString(textProps, -1);

    sOverlayProps props;
    props.flags = 1;
    m_overlay = gOverlayManager.GetOverlay(props);
    m_overlay->SetVisibility(0);
    m_overlay->SetLayer(8);

    switch (m_mode) {
    case 0: {
        sPoint pos;
        pos = position;
        pos.x += RaceDetailsHalfWidth;
        for (i = 0; i < 8; i++) {
            m_texts[line++]->SetPosition(pos, -1);
            pos.y += RaceDetailsRowHeight;
        }

        sPoint iconPos = position;
        iconPos += WorldIconOffset;
        iconPos += MenuTabOffset;
        m_overlay->SetPosition(iconPos);
        sPoint iconSize(0.125f, 0.16666667f);
        m_overlay->SetSize(iconSize);

        sPoint trackPos = position;
        trackPos += TrackNameOffset;
        trackPos += MenuTabOffset;
        m_texts[8]->SetPosition(trackPos, -1);
        m_texts[8]->SetScale(TrackNameScale);

        sPoint typePos = position;
        typePos += RaceTypeStringOffset;
        typePos += MenuTabOffset;
        m_texts[9]->SetPosition(typePos, -1);
        m_texts[9]->SetScale(RaceTypeScale);

        for (i = 0; i < 2; i++) {
            m_texts[10 + i]->SetPosition(sPoint(trackPos.x, trackPos.y + RaceOptionsGap + (float)i * RaceOptionsRowHeight), -1);
            m_texts[10 + i]->SetScale(RaceOptionsScale);
        }

        // Centre the three on the tab, whose size depends on the texts.
        FindMenuItemBounds();
        float centre = (bounds2Max.x - bounds2Min.x) * 0.5f;
        centre += boundsMax.x;
        centre += MenuTabOffset.x;
        sPoint centred;
        centred = m_overlay->props.corner[0];
        centred.x = centre;
        centred.y += iconSize.y * 0.5f;
        m_overlay->SetPosition(centred);
        for (i = 8; i < 12; i++) {
            centred = m_texts[i]->props.position;
            centred.x = centre;
            m_texts[i]->SetPosition(centred, -1);
        }
        break;
    }
    case 1:
        m_texts[0]->SetPosition(position, -1);
        m_texts[0]->SetColour(NiceRedColour);
        m_texts[0]->SetScale(ServerDetailsScale);
        m_texts[1]->SetPosition(position, -1);
        m_texts[1]->SetColour(NiceRedColour);
        m_texts[1]->SetScale(ServerDetailsScale);
        break;
    case 2: {
        sPoint pos = position;
        for (i = 0; i < 10; i++) {
            m_texts[i]->SetScale(ChatScale);
            m_texts[i]->SetPosition(pos, -1);
            pos.y += PlayerRowHeight;
        }
        break;
    }
    }
    FindMenuItemBounds();
}

// cLobbyDetailsDisplay::End()  (OG 0x00425d70, 0x4b bytes; PS2 0x0032d480)
void cLobbyDetailsDisplay::End()
{
    if (m_overlay != 0) {
        m_overlay->Free();
        m_overlay = 0;
    }
    for (int i = 11; i >= 0; i--) {
        if (m_texts[i] != 0) {
            m_texts[i]->Free();
            m_texts[i] = 0;
        }
    }
    cMenuItem::End();
}

// cLobbyDetailsDisplay::Update(int &, const sEdgeControlData &)  (OG 0x00425dc0, 0x360 bytes; PS2 0x0032d500) -- fill
// the panel: the players' names with the track and the race type, the line being typed with the cursor behind it, or the
// chat lines.
int cLobbyDetailsDisplay::Update(int &result, const sEdgeControlData &/*ec*/)
{
    result = -1;
    cNetworkControl *network = gTheGameManager.m_networkControl;
    int line = 0;
    int i;
    switch (m_mode) {
    case 0: {
        for (i = 0; i < 8; i++) {
            sPlayerName *name = network->GetPlayerName(i);
            if (name != 0)
                m_texts[line++]->SetText(name->name, 1, 0.0f);
            else
                m_texts[line++]->SetText((const unsigned char *)"---", 1, 0.0f);
        }
        int world = network->m_raceSetting27f4;
        int track = network->m_raceSetting27f8;
        if (world < 0 || world >= 5 || track < 1 || track > 5) {
            m_overlay->SetVisibility(0);
            m_texts[line++]->SetText(-1, 0, 0.0f);
            m_texts[line++]->SetText(-1, 0, 0.0f);
        } else {
            m_overlay->props.texture = gTheGameManager.m_overlayTextureMgr->m_tex[0x106 + world];
            m_overlay->SetVisibility(1);
            int id;
            switch (world) {
            case 1:  id = 0x8d; break;
            case 2:  id = 0x97; break;
            case 3:  id = 0x9c; break;
            case 4:  id = 0xa1; break;
            default: id = 0x92; break;
            }
            m_texts[line++]->SetText(network->m_gameMode == 3 ? -1 : id + track - 1, 9, 0.0f);       // port: a battle has no track
            switch (network->m_gameMode) {
            case 0:  id = 0x68; break;
            case 2:  id = 0x78; break;
            case 3:  id = 0x79; break;
            default: id = -1;   break;
            }
            m_texts[line++]->SetText(id, 9, 0.0f);
        }
        for (const eRaceOption option : { RACE_OPTION_COMPUTERS, RACE_OPTION_LAPS }) {       // port: what the host has chosen
            if (world >= 0 && network->HasRaceOption(option))
                m_texts[line++]->SetText((const unsigned short *)GetRaceOptionText(option, network->GetRaceOption(option), true).c_str(), 9, 0.0f);
            else
                m_texts[line++]->SetText(-1, 0, 0.0f);
        }
        break;
    }
    case 1: {
        int typing;
        unsigned short *text = network->m_chat.GetEditLine(typing);
        m_texts[line++]->SetText(text, 8, 0.0f);
        typing = typing && gTheGameManager.m_networkControl->ChatIsOpen();
        if (typing) {
            sPoint oldPosition = m_texts[1]->props.position;
            sPoint position = m_texts[0]->props.position;
            position.x += m_texts[0]->GetStringWidth();
            if (m_texts[1]->text[0] != ChatCursorString[0] || !(oldPosition == position)) {
                m_texts[line]->SetPosition(position, -1);
                m_texts[line]->SetText((const unsigned char *)ChatCursorString, 0x48, 0.0f);
            }
        } else {
            m_texts[line++]->SetText(-1, 0, 0.0f);
        }
        break;
    }
    case 2:
        for (i = 0; i < 10; i++) {
            unsigned short *text = network->m_chat.GetChatLine(i);
            m_texts[line++]->SetText(text, 8, 0.0f);
        }
        break;
    }
    return 0;
}

// cLobbyDetailsDisplay::FindRaceDetailsTabBounds(sPoint &, sPoint &)  (OG 0x00426130, 0x1f1 bytes; PS2 0x0032d990) --
// the smallest box that holds the overlay, every race type, and the widest track name.
void cLobbyDetailsDisplay::FindRaceDetailsTabBounds(sPoint &mn, sPoint &mx)
{
    static const int GameModeTextIDs[3] = { 0x68, 0x78, 0x79 };   // 0x00530454

    mn = sPoint(1.0f, 1.0f);
    mx = sPoint(0.0f, 0.0f);
    m_overlay->GetOverlayBounds(mn, mx);

    sPoint textMin, textMax;
    cTextString *text = m_texts[8];
    for (int i = 0; i < 3; i++) {
        text->SetText(GameModeTextIDs[i], 9, 0.0f);
        text->GetStringBounds(textMin, textMax);
        if (textMin.x < mn.x)
            mn.x = textMin.x;
        if (textMin.y < mn.y)
            mn.y = textMin.y;
        if (textMax.x > mx.x)
            mx.x = textMax.x;
        if (textMax.y > mx.y)
            mx.y = textMax.y;
    }
    text->SetText(-1, 0, 0.0f);

    text = m_texts[9];
    text->SetText(0x92, 9, 0.0f);
    text->GetStringBounds(textMin, textMax);
    if (textMin.x < mn.x)
        mn.x = textMin.x;
    if (textMin.y < mn.y)
        mn.y = textMin.y;
    if (textMax.x > mx.x)
        mx.x = textMax.x;
    if (textMax.y > mx.y)
        mx.y = textMax.y;

    float width = gTheGameManager.m_menuMgr->GetMaxTrackNameWidth(-1, text) * TrackNameScale;
    textMin = text->props.position;
    textMin.x -= width * 0.5f;
    textMax = textMin;
    textMax.x += width;
    if (textMin.x < mn.x)
        mn.x = textMin.x;
    if (textMax.x > mx.x)
        mx.x = textMax.x;
    text->SetText(-1, 0, 0.0f);

    for (const eRaceOption option : { RACE_OPTION_COMPUTERS, RACE_OPTION_LAPS }) {       // port
        text = m_texts[option == RACE_OPTION_COMPUTERS ? 10 : 11];
        text->SetText((const unsigned short *)GetRaceOptionText(option, MOST_RACERS - 1, true).c_str(), 9, 0.0f);
        text->GetStringBounds(textMin, textMax);
        mn.x = textMin.x < mn.x ? textMin.x : mn.x;
        mx.x = textMax.x > mx.x ? textMax.x : mx.x;
        mx.y = textMax.y > mx.y ? textMax.y : mx.y;
        text->SetText(-1, 0, 0.0f);
    }
}

// cLobbyDetailsDisplay::FindMenuItemBounds()  (OG 0x00426330, 0xd9 bytes; PS2 0x0032dc20)
void cLobbyDetailsDisplay::FindMenuItemBounds()
{
    switch (m_mode) {
    case 2:
        boundsMin = m_position;
        boundsMax = m_position;
        boundsMax.x += PlayerDetailsWidth;
        boundsMax.y += PlayerRowHeight * 9.0f;
        boundsMax.y += m_texts[11]->GetStringHeight();
        break;
    case 1:
        boundsMin = m_position;
        boundsMax = m_position;
        boundsMax.x += ServerDetailsWidth;
        boundsMax.y += m_texts[0]->GetStringHeight();
        break;
    case 0:
        boundsMin = m_position;
        boundsMax = m_position;
        boundsMax.x += RaceDetailsHalfWidth + RaceDetailsHalfWidth;
        boundsMax.y += RaceDetailsRowHeight * 8.0f;
        FindRaceDetailsTabBounds(bounds2Min, bounds2Max);
        break;
    }
}
