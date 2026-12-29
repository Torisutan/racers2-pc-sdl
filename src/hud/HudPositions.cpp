// HUD Positions.cpp — cHUDPositions, the HUD layout table embedded at cHUDManager+0x64.
// PS2 oracle: HUD Positions.cpp (LR2.MAP), which lists cHUDPositions::{InitialiseHUDPositions,
// GetHUDPosFileName, ReadHUDPositionsFromFile, ConvertStringToFloat, GetHUDPosition}.
//
// This TU was FOUND on 2026-07-31 while collapsing two invented names (cHUDItemSet::Get and
// sTagTable::GetTag) onto the attested cHUDPositions::GetHUDPosition — see include/Hud.h.
//
// PLATFORM NOTE, and it is the whole reason the two builds differ in size here: the PS2 GetHUDPosition
// is 0x98 bytes because it applies a 0.925 safe-area scale and, for entries flagged at +0x248, adds the
// overscan correction PS2_SCREEN_OFFSET (a file-local in the PS2 TU), returning a pointer to a static
// scratch pair. The PC has no overscan problem, so it returns the raw table record and is 10 bytes.
// That is a genuine behavioural difference between the builds, NOT an inlining or attribution artifact.

#include <stdio.h>
#include <string.h>

#include "AsciiParser.h"
#include "File.h"
#include "FileName.h"   // sFileName
#include "GameData.h"   // gpGameData, gpRaceData
#include "Hud.h"        // cHUDPositions + sHUDPosition
#include "MathsConstants.h"
#include "MemorySystem.h"
#include "Point.h"
#include <iterator>      // std::size

// Screen border a television may hide, as a fraction of the screen. Names of the two floats [inferred].
static const float TV_SAFE_AREA = 0.925f;                                   // 0x00530728
static const float TV_SAFE_MARGIN = (1.0f - TV_SAFE_AREA) * 0.5f;           // 0x0056bb50
static const sPoint PS2_SCREEN_OFFSET(TV_SAFE_MARGIN, TV_SAFE_MARGIN);      // 0x0056bb48

// cHUDPositions::InitialiseHUDPositions()  (OG 0x0042d9c0, 0x32 bytes). Bare `ret` = no arguments.
void cHUDPositions::InitialiseHUDPositions()
{
    sFileName name;
    GetHUDPosFileName(name);
    ReadHUDPositionsFromFile(name);
}

// cHUDPositions::GetHUDPosFileName(sFileName &)  (PC 0x0042da00, PAL 0x00336b20) -- the positions file depends on
// the split-screen mode and on the language. The PS2 MAP lists both 16-byte statics. Languages 2 and 3 have no
// file of their own.
void cHUDPositions::GetHUDPosFileName(sFileName &name)
{
    static char SplitScreen[16];   // 0x0056bb58
    static char Language[16];      // 0x0056bb68

    SplitScreen[0] = 0;
    Language[0] = 0;
    switch (gpRaceData->m_viewportLayout) {
    case 1:
        strcpy(SplitScreen, " SplitH");
        break;
    }
    switch (gpGameData->m_language) {
    case 0:
        strcpy(Language, " Danish");
        break;
    case 1:
        strcpy(Language, " Dutch");
        break;
    case 4:
        strcpy(Language, " French");
        break;
    case 5:
        strcpy(Language, " German");
        break;
    case 6:
        strcpy(Language, " Italian");
        break;
    case 7:
        strcpy(Language, " Spanish");
        break;
    case 8:
        strcpy(Language, " Swedish");
        break;
    }
    snprintf(name.name, std::size(name.name), "game data\\HUD\\Positions\\HUD Positions%s%s.txt", SplitScreen, Language);
}

// cHUDPositions::ReadHUDPositionsFromFile(const sFileName &)  (PC 0x0042db40, PAL 0x00336c90) -- one position to a line:
// x, y and whether the entry keeps clear of the television's border ("POS"). A line without a number is no entry.
void cHUDPositions::ReadHUDPositionsFromFile(const sFileName &name)
{
    cFile file(name.name, kFileRead, 0);
    int size = file.Size();
    char *buffer = (char *)cMemorySystem::GetMemorySys()->GetMemoryHigh((size_t)size, "HUD positions read-in");
    file.Read(buffer, size, 1);

    char *pos = buffer;
    char *end = buffer + size - 1;
    int entry = 0;
    while (pos < end) {
        char *text = pos;
        if (cAsciiParser::LineChecker(pos, end) != 0)
            continue;

        char word[256];
        int count = 0;
        int done;
        do {
            done = 1;
            word[0] = 0;
            cAsciiParser::GetNextString(text, end, word, 0, 1, 1);
            if (word[0] != 0 && (word[0] != '/' || word[1] != '/')) {
                if (word[0] >= '0' && word[0] <= '9') {
                    float value = ConvertStringToFloat(word);
                    if (count == 0)
                        m_positions[entry].x = value;
                    else if (count == 1)
                        m_positions[entry].y = value;
                    count++;
                    done = 0;
                } else {
                    m_overscan[entry] = strncmp(word, "POS", 3) == 0;
                }
            }
        } while (!done);
        if (count > 0) {
            entry++;
            if (entry >= NUM_HUD_POSITIONS)
                break;
        }
    }
    cMemorySystem::GetMemorySys()->FreeMemory(buffer);
}

// cHUDPositions::ConvertStringToFloat(const char *)  (PC 0x0042dcb0, PAL 0x00336e60) -- reads "123.456"; no sign
// and no exponent.
float cHUDPositions::ConvertStringToFloat(const char *text)
{
    float whole = 0.0f;
    while (*text != '.' && *text != 0 && *text >= '0' && *text <= '9') {
        int digit = *text - '0';
        whole = whole * 10.0f + (float)digit;
        text++;
    }
    float fraction = 0.0f;
    float scale = 1.0f;
    if (*text == '.') {
        text++;
        while (*text != 0 && *text >= '0' && *text <= '9') {
            int digit = *text - '0';
            scale *= 0.1f;
            fraction = fraction + (float)digit * scale;
            text++;
        }
    }
    return fraction + whole;
}

// cHUDPositions::GetHUDPosition(eHUDPositionType)  (OG 0x0042dd40, 0x0a; PS2
// GetHUDPosition__13cHUDPositionsF16eHUDPositionType 0x00336f30) -- body-confirmed.
// The table is stored inline at `this` (m_positions, 8 bytes per entry); the PC returns the record itself.
sHUDPosition *cHUDPositions::GetHUDPosition(int type)
{
    return &m_positions[type];
}

