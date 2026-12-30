// Game Data.cpp — sGameData (the top-level game-data singleton, gpGameData @0x53e3bc). Holds the live
// player-name table mirrored on adventure start. Backend base.

#include "PlayerName.h"   // sPlayerName (20-byte name buffer)
#include "GameData.h"
#include "FileName.h"     // sFileName (128-byte path value type; ctor 0x004a2320)
#include "Maths.h"        // Vector (value class, 3 floats)
#include "GameControl.h"  // cGameManager spine (this method is emitted into the Game Data.cpp .obj)
#include "Overlay.h"      // gOverlayManager.specialMgr (+0x2494c = 0x00679b74)
#include "Application.h"      // cApplication::GetApp
#include "Timing.h"           // gpTimer
#include "FileData.h"
#include "Renderer.h"         // gpRenderer
#include "Secondaries.h"      // cSecondaryManager, DefaultNumberOfLapsPerTrack
#include "PlatformInput.h"
#include "ControlGeneric.h"   // cController::AddNewMapping (sLegoControllerMappings::MapController)
#include "BrickBuilder.h"   // cBrickManager::LoadInCarCreationData


// sGameData::SetPlayerName(const sPlayerName& name, int i)  (OG 0x0040ad30, 0x30 bytes; PS2 0x00325xxx) —
// copy the 20-byte name into the table slot @+0x04+i*0x14 (rep movsd), then, if a special-char manager is
// registered (gOverlayManager.specialMgr, 0x00679b74), forward the name to it. PS2 0x00324cc4 loads
// gOverlayManager+0x2494c and calls cLegoSpecialCharManager::SetPlayerName (0x0033eb30) on it unadjusted:
// the registered manager is the cLegoSpecialCharManager, reached by a single-inheritance downcast.
void sGameData::SetPlayerName(const sPlayerName &name, int i)
{
    m_names[i] = name;
    if (gOverlayManager.specialMgr != 0)
        ((cLegoSpecialCharManager *)gOverlayManager.specialMgr)->SetPlayerName(name, i);
}

// Everything but the players' names is a number of 4 bytes.
void sGameData::ConvertFileNumbers()
{
    static_assert(sizeof(sGameData) == 0x7fbc && offsetof(sGameData, m_savedCars) == 0x94c, "the saved game holds the structure as it is");
    ConvertFileInts(&m_version, 1);
    ConvertFileShorts(m_names, sizeof(m_names) / 2);
    ConvertFileInts(m_laps, (offsetof(sGameData, m_bestTimes) - offsetof(sGameData, m_laps)) / 4);
    sBestTime *tables[] = { m_bestTimes.lap, m_bestTimes.times258, m_bestTimes.bonus };
    for (sBestTime *times : tables)
        for (int i = 0; i < 25; i++) {
            ConvertFileShorts(&times[i].holderName, sizeof(sPlayerName) / 2);
            ConvertFileInts(&times[i].time, 1);
        }
    ConvertFileInts(m_savedCars, (sizeof(sGameData) - offsetof(sGameData, m_savedCars)) / 4);
}

// cGameManager::InitialiseGameData()  (OG 0x0040a970, 0x244 bytes; PS2 0x00324750) -- the game data's defaults:
// names, lap counts, options, controller bindings, unlocked tracks and selections; then start the menu music and
// hand the sound options on.
void cGameManager::InitialiseGameData()
{
    int i;
    m_gameData.m_version = cApplication::GetApp()->GetVersionNumber();
    m_gameData.m_marker = 0xf00cf00c;
    m_gameData.SetPlayerName(sPlayerName("1UP"), 0);
    m_gameData.SetPlayerName(sPlayerName("2UP"), 1);
    for (i = 0; i < 25; i++)
        m_gameData.m_laps[i / 5][i % 5] = DefaultNumberOfLapsPerTrack[i / 5][i % 5];
    m_gameData.m_option90 = 1;
    m_gameData.m_option94 = 1;
    m_gameData.m_soundSetting98 = 0.8f;
    m_gameData.m_soundSetting9c = 0.8f;
    m_gameData.m_soundQuality = 1;
    m_gameData.m_iA4 = 1;
    m_gameData.m_playerFlagA8[0] = 0;
    m_gameData.m_playerFlagA8[1] = 0;
    m_gameData.m_language = 2;
    if (cApplication::GetApp()->IsNTSCBuild())
        m_gameData.m_language = 3;
    m_gameData.m_playerFlagA8[0] = 1;
    m_gameData.m_playerFlagA8[1] = 1;
    int language;
    if (LanguageSetting(0, &language))
        m_gameData.m_language = language;
    // Port: the best graphics, unless settings.ini has something else. Retail takes 8, 3 (some compression of the textures) and for the first
    // slider what it thinks of the processor, and until a game is loaded or the menu changed it draws with 8, 8 and 3 whatever the sliders show.
    GraphicsSettings(0);
    m_gameData.m_i218 = 0;
    m_gameData._unk21c = 0;
    for (i = 0; i < 2; i++) {
        m_gameData.m_curMiniFig[i] = 0;
        m_gameData.m_curCar[i] = 0;
    }
    m_gameData.m_lastWorld = 0;
    for (i = 0; i < 5; i++)
        m_gameData.m_lastTrack[i] = 1;
    for (i = 0; i < 2; i++)
        SetDefaultControllerMappings(&m_gameData.m_mappings[i], 1, i);
    m_gameData.m_runtimeTrackLock.UnlockWorld(0);
    m_gameData.m_runtimeTrackLock.UnlockAllTracksForUnlockedWorlds(1, 0);
    for (i = 0; i < 40; i++)
        m_gameData.m_savedCars[i / 8][i % 8].m_lead = 0;
    for (i = 0; i < 2; i++)
        m_gameData.m_characters[i].head = m_gameData.m_characters[i].face = m_gameData.m_characters[i].torso = m_gameData.m_characters[i].legs = -1;
    PlayMusic(0, -1);
    cSecondaryManager::SetSoundSettings();   // the manager itself does not exist yet
    cSecondaryManager::SetSoundQuality();
    cSoundInterface::GetSoundSystem(1)->MasterSetReverb(0.0f, 0.0f);
}

// cGameManager::InitialiseRaceData()  (OG 0x0040abc0, 0x69 bytes; PS2 0x00324a90) -- reset the embedded
// race/session block (m_raceData @+0x80ec) to its defaults, in the PS2 store order.
void cGameManager::InitialiseRaceData()
{
    m_raceData.m_mode = 0;
    m_raceData.m_gameMode = 0;
    m_raceData.m_world = 0;
    m_raceData.m_track = 1;
    m_raceData.m_numLaps = 1;
    m_raceData.m_numRacers = 1;
    m_raceData.m_difficulty = 1.0f;
    m_raceData.m_catchUp = 0;
    for (int i = 0; i < MOST_RACERS; i++)
        m_raceData.m_racers[i] = 0;
    m_raceData.m_terrain = 0;
    m_raceData.m_viewportLayout = 0;
    m_raceData.m_numLeagueRaces = 0;
    m_raceData.m_leagueRace = 0;
}

// cGameManager::InitialiseInitRaceData()  (OG 0x0040ac30, 0xfe bytes; PS2 0x00324b60, 276 bytes) —
// seed the 8 per-player race-data records (sRacePlayerRecord, stride 0x344 @+0x4c) with defaults.
// All-integer: the float constants 0.1f / -0.4f are materialised as bit patterns, no x87 at all. The seat
// is ONE Vector copy from the stack Vector, and m_character is reset with the inline zeroing ctor
// (`mov ecx,eax; xor eax,eax` + four stores) -- both read off the OG listing.
void cGameManager::InitialiseInitRaceData()
{
    // Loop-invariant: built ONCE on the stack before the loop, then copied into each record. The OG
    // holds it in three stack slots and re-reads them every iteration.
    // **`i` IS DECLARED AND ZEROED *BEFORE* startOffset ON PURPOSE -- DO NOT FOLD IT BACK INTO THE `for`.**
    // The OG stores startOffset.x from a REGISTER (`xor eax,eax` / `mov [esp+16],eax`, 4 bytes), reusing
    // the same zeroed register it needs for the loop counter. With `for (int i = 0; ...)` the counter is
    // zeroed AFTER the Vector is built, so MSVC has no register-zero to hand and emits an 8-byte immediate
    // store (`mov dword ptr [esp+16],0`) instead. Measured 25f, base: 64.2 -> 66.7 skeleton, 35.0 -> 36.2
    // register-normalized; the immediate store left the diff entirely.
    // This is the 25b/25d constant-materialisation family INVERTED: there the OG used immediates where we
    // loaded a value; here the OG uses a REGISTER where we emitted the immediate. Same axis, both signs.
    int i = 0;
    Vector startOffset(0.0f, 0.1f, -0.4f);

    for (; i < MOST_RACERS; i++) {
        sRacePlayerRecord &r = gpRaceData->m_players[i];
        r.m_playerIndex = i;
        r.m_unk04 = -1;
        r.m_racerKind = 1;
        r.m_control = 2;
        r.m_viewport = -1;
        r.m_racerNumber = i + 1;
        r.m_unk18 = 0;
        r.m_playerFlag = 0;
        if (i == 0)
            r.m_unk18 = 9;
        cBrickManager::LoadInCarCreationData(sFileName(DefaultCarNames[i]), (sBrickCreationWrapper *)&r.m_carData);
        // Flat sequential tail, in the oracle's source order (PS2 +0x360..+0x38c == PC +0x314..+0x340).
        r.m_seat = startOffset;                // +0x314  (0.0f, 0.1f, -0.4f)
        r.m_wheelData = &WheelData[0];   // +0x320
        r.m_character = sCharacterInfo();      // +0x324
        r.m_characterId = 1;                   // +0x334
        r.m_upgrades[0] = 0.0f;                // +0x338
        r.m_upgrades[1] = 0.0f;
        r.m_upgrades[2] = 0.0f;
    }

    gpRaceData->m_players[0].m_control = 1;
    gpRaceData->m_players[0].m_viewport = 0;
}

// sLegoControllerMappings::MapController(cController*)  (OG 0x0040ad60, 0x18f bytes; PS2 0x00324cf0) -- hand the
// controller this player's bindings: the two axis pairs (one analogue axis on a pad), the nine actions, then the
// fixed pause button.
void sLegoControllerMappings::MapController(cController *controller)
{
    const cControlLock lock(g_controlInterface);    // port: the input thread never sees half of the bindings
    cControllerMapper mapper;
    controller->mapCount = 0;
    mapper.b = 0;
    mapper.key = m_device;
    if (m_device == 1)
        mapper.b = 0;
    else if (m_device == 3)
        mapper.b = m_player;

    if (m_device == 3) {
        mapper.type = 0;
        mapper.a = 0;
        mapper.c = m_enabled ? 3 : 0;
        mapper.d = 0;
        controller->AddNewMapping(mapper);
    } else {
        for (int i = 0; i < 2; i++) {
            mapper.type = (i & 1) ? 2 : 1;
            mapper.a = (i & 2) ? 1 : 0;
            switch (m_pair[i].axis) {
            case 1:
                mapper.c = m_enabled ? 5 : 2;
                break;
            case 2:
                mapper.c = m_enabled ? 4 : 1;
                break;
            default:
                mapper.c = 6;
                break;
            }
            mapper.d = m_pair[i].button;
            controller->AddNewMapping(mapper);
        }
    }

    sMapping *action = (m_device == 1) ? m_action : m_altAction;
    mapper.type = 3;
    for (int i = 0; i < 9; i++) {
        mapper.a = i;
        mapper.d = action[i].button;
        switch (action[i].axis) {
        case 1:
            mapper.c = m_enabled ? 5 : 2;
            break;
        case 2:
            mapper.c = m_enabled ? 4 : 1;
            break;
        default:
            mapper.c = 6;
            break;
        }
        controller->AddNewMapping(mapper);
    }

    unsigned char pauseButton = m_device == 1 ? 1 : 8;   // 1: keyboard, 3: controller; nothing else is used
    mapper.a = 9;
    mapper.d = pauseButton;
    mapper.type = 3;
    mapper.c = 6;
    controller->AddNewMapping(mapper);
    MapGamepad(controller);
}

int sLegoControllerMappings::GetGamepad() const
{
    if (m_device != DEVICE_TYPE_KEYBOARD)
        return m_device == DEVICE_TYPE_JOYPAD ? m_player : -1;
    const int own = this == &gpGameData->m_mappings[1];
    int humans = 0;
    for (int i = 0; i < gpRaceData->m_numRacers; i++)
        humans += gpRaceData->m_players[i].m_control == 1;
    const sLegoControllerMappings &other = gpGameData->m_mappings[1 - own];
    return humans > 1 && other.m_device == DEVICE_TYPE_JOYPAD && other.m_player == own ? 1 - own : own;
}

// Port only. Who has not chosen a controller in the menu can use one all the same, beside the keyboard. And with the triggers one drives as in the games of
// today, unless they do something else.
void sLegoControllerMappings::MapGamepad(cController *controller) const
{
    controller->gamepad = GetGamepad();
    controller->gamepadCount = 0;
    if (controller->gamepad < 0)
        return;
    controller->steersToo = m_device == DEVICE_TYPE_KEYBOARD;
    if (controller->steersToo) {
        for (int i = 0; i < 9; i++)
            controller->AddGamepadButton(i, m_altAction[i].button, m_altAction[i].axis);
        controller->AddGamepadButton(9, 8, 0);      // pause
    }
    static const struct { int action, button; } triggers[] = { { DRIVE_ACCELERATE, PLATFORM_RIGHT_TRIGGER }, { DRIVE_REVERSE, PLATFORM_LEFT_TRIGGER } };
    for (const auto &trigger : triggers) {
        bool isFree = true;
        for (const sMapping &action : m_altAction)
            isFree = isFree && (action.axis != 0 || action.button != trigger.button);
        if (isFree)
            controller->AddGamepadButton(trigger.action, trigger.button, 0);
    }
}
