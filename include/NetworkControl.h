#ifndef LR2_NETWORKCONTROL_H
#define LR2_NETWORKCONTROL_H
#include "LayoutCheck.h"

// Network Control.cpp — cNetworkControl: LAN player-record table + race-flow state. PS2 oracle:
// Network Control.cpp (0x303a40-0x305e00). PC cluster 0x004935b0-0x00495ff0 (vtable 0x5342bc).
// LAYOUT VERIFIED to match PS2: player records stride 0x334 (name @+0xe54, active-flag @+0xe70 bit0,
// finished @+0xe6c); player count @+0x2800; net-state @+0x5c.
//
// Only the CLEAN (non-DirectPlay-I/O) methods are reconstructed here.

#include "PS2Network.h"   // cNetworkManager + gpNetworkManager @0x00549fbc (the manager every net call dispatches through)

// cChatHandler (embedded @cNetworkControl+0xb74) and cPacketTracker (@+0x2804): the REAL sub-object types
// (include/NetworkHelper.h, promoted 27.11.2026). Replaces the former cChatHandlerCtl / cNetSession /
// sB74View / cNetCtlMemberDC0 views (four extra names for two classes).
#include "NetworkHelper.h"

#include "String24.h"                // String24 name buffer (value type; ctor 0x004a2130)
// The server-name prefix bytes at +4/+6/+8 are read out of the game-data object, i.e. gpGameData.
// This header used to declare its own `char *g_serverNamePrefix` for 0x0053e3bc -- a second symbol on the
// same pointer. Collapsed 2026-07-30; StartServer now indexes ((char *)gpGameData).
#include "GameData.h"   // sGameData + gpGameData @0x0053e3bc (ORACLE-ATTESTED name; LR2.MAP .sdata)

#include "ControlInterface.h"   // g_controlInterface + its input delay (DeadPlayerCallback, RemoveDeadPlayers)

// The global random-number wrapper singleton (lazy Meyers init); LoadingComplete seeds its two
// state words @+0x40/+0x44 (cRandomWrapper::m_netSeed) with the current network frame counter.
#include "Random.h"   // cRandomWrapper::GetRandomWrapper() @0x004b99b0 -- the canonical static getter

// A normalised 2D screen point; the "connecting" message box is opened via a cMessageBox reached through
// (char *)g_secondaryManager +0x8c.  cMessageBox::Begin(mode, centre, scale).
#include "Point.h"   // sPoint (spine value type)
#include "MessageBox.h"   // cMessageBox (the secondary manager's +0x8c box)
// WAS `struct cStringThing { void FreeStrings(); };` ON 0x00423a00 UNTIL 2026-09-02 (tick 197), AND THAT
// NAME WAS INVENTED -- `cStringThing` appears nowhere in LR2.MAP. It sat one line below a cMessageBox
// view that already documented the SAME object at the SAME g_secondaryManager+0x8c slot: two names for
// one class, side by side in one header, for weeks. 0x00423a00 Free()s the two cTextString slots that
// the byte-matched cMessageBox ctor at 0x004239f0 nulls, so it is a cMessageBox teardown method; the
// ledger row records it as an ICF fold hub because the oracle has three teardown symbols for this class
// and the PC image has exactly one such body. The definition now lives in src/messagebox/MessageBox.cpp.
#include "Secondaries.h"   // cSecondaryManager + g_secondaryManager @0x00554470

#include "NetMessages.h"   // eNetStrength
#include "PlayerName.h"    // sPlayerName (20-byte name buffer, record +0x04)
#include "CharacterInfo.h" // sCharacterInfo (record +0x30)
#include "Object.h"        // cObject grand-base (vptr @+0, size 0x58) -- consumed, NOT edited
#include "RaceData.h"      // sBrickCreationWrapper (record +0x40)

// Port: what the host can choose for a network race.
enum eRaceOption { RACE_OPTION_COMPUTERS, RACE_OPTION_STRENGTH, RACE_OPTION_CATCH_UP, RACE_OPTION_LAPS, RACE_OPTIONS };

// The spawn record (PS2 __ct__15cNetworkControlFP19sInitNetworkControl). Passed straight to the cObject base
// ctor, so it is (or begins with) an sInitCObject; no own field is read by the ctor.
struct sInitNetworkControl : sInitCObject {
    sInitNetworkControl(const sInitCObject &base) : sInitCObject(base) {}
};

// One LAN player record (0x334 bytes; 8 of them @cNetworkControl+0xe50). Offsets from the PC bodies, layout
// cross-checked against the PS2 ctor 0x303a40 (sPlayerName ctor on rec+4, zeroes rec+0x30..+0x3c) and
// ClearNetPlayerData (id=-1 @+0, finished=0 @+0x1c, deathTime=-1 @+0x2c). Field names are [inferred]
// from their uses (no PS2 debug field names exist).
struct sNetPlayer {
    int         m_id;             // +0x00  network player id (-1 = empty slot)
    sPlayerName m_name;           // +0x04  (cNetworkControl+0xe54)
    float       m_absentTime;     // +0x18  [inferred] seconds since this player was last in the active-ID list
    int         m_finished;       // +0x1c  (cNetworkControl+0xe6c) race-finished / present flag
    int         m_dataFlags;      // +0x20  (cNetworkControl+0xe70) bit0 = record active; 7 = all data ready
    float       m_timer;          // +0x24  (cNetworkControl+0xe74) per-record timer (aged by ProcessServer)
    int         m_timerArmed;     // +0x28  (cNetworkControl+0xe78)
    unsigned int m_deathTime;     // +0x2c  (cNetworkControl+0xe7c) network tick of death (-1 = alive); unsigned:
                                  //        UpdateObject compares it with `ja`
    sCharacterInfo m_character;   // +0x30  (cNetworkControl+0xe80) the player's minifig; the PS2 ctor 0x303a40
                                  //        zeroes +0x30..+0x3c = sCharacterInfo's inline zeroing ctor
    sBrickCreationWrapper m_carData; // +0x40 (cNetworkControl+0xe90) the player's car, memcpy'd wholesale from
                                     //        sRaceData's per-player m_carData; its 36-brick array is what the
                                     //        ctor's vector-ctor loop builds
};
LR2_CHECK(sizeof(sNetPlayer) == 0x334);

// cNetworkControl (0x2b0c bytes == GetObjectSize). PS2 ctor 0x303a40 attests +0x58/+0x5c/+0x60/+0x64,
// the String24 @+0xb5c, cChatHandler @+0xb74, the 8 records @+0xe50, +0x27f0..+0x27f8 and +0x2a84.
class cNetworkControl : public cObject {
public:
    int            m_initialised;     // +0x58  PS2 ctor: 0, then 1 at the end
    int            m_netMode;         // +0x5c  1 = server, 2 = client, 3 = neither (ctor default 3)
    int            m_serverState;     // +0x60  server state machine (ctor 0xb)
    int            m_clientState;     // +0x64  client state machine (ctor 0xd)
    float          m_connectTimeout;  // +0x68
    char           m_pad6c[0x89c - 0x6c];  // +0x6c  not touched by any reconstructed method
    cNetworkSessionDescription m_serverList[5];   // +0x89c  what GetSessions found
    int            m_numServers;      // +0xb58
    String24       m_serverName;      // +0xb5c
    cChatHandler   m_chat;            // +0xb74 (..+0xe4c)
    float          m_timer;           // +0xe4c  shared retry/countdown timer
    sNetPlayer     m_players[NET_MOST_PLAYERS]; // +0xe50 (..+0x27f0)
    int            m_gameMode;        // +0x27f0 race settings republished by the server (ctor -1)
    int            m_raceSetting27f4; // +0x27f4 (ctor -1)
    int            m_raceSetting27f8; // +0x27f8 (ctor -1)
    int            m_laps;            // +0x27fc
    int            m_numPlayers;      // +0x2800
    cPacketTracker m_tracker;         // +0x2804 (..+0x2a84)
    int            m_unk2a84;         // +0x2a84 (ctor 0)
    int            m_forceEndRace;    // +0x2a88
    int            m_numEntries;      // +0x2a8c game-mode-2 per-entry tables (count, then 3 x 10)
    int            m_entryA[10];      // +0x2a90
    int            m_entryB[10];      // +0x2ab8
    int            m_entryC[10];      // +0x2ae0
    int            m_frameCounter;    // +0x2b08
    int            m_numComputers = 0;                  // port: the options of the race, chosen by the host and shown to all
    int            m_strength = NET_STRENGTH_MEDIUM;
    int            m_catchUp = 1;

    // The class's own destructor. Implicit body: restore the vptr, destroy m_chat (-> the empty
    // ~cKeyboardBuffer on +0xdc0), chain ~cObject 0x004a2ed0. Inline: the OG has no out-of-line copy, it is
    // expanded into the ??_G below.
    virtual ~cNetworkControl() {}
    cNetworkControl(sInitNetworkControl *init);   // 0x004935b0 (PS2 0x303a40)

    virtual int  GetObjectSize() { return sizeof(cNetworkControl); }              // 0x00493680
    int  FindPlayer(int id)
    {
        for (int i = 0; i < 8; i++) {
            if (m_players[i].m_id == id)
                return i;
        }
        return -1;
    }
    // [inferred] name of the player with this network id, 0 when it has no record (cChatHandler::AddMyLine 0x00495150)
    sPlayerName *FindPlayerName(int id)
    {
        int idx = FindPlayer(id);
        if (idx == -1)
            return 0;
        return &m_players[idx].m_name;
    }
    sPlayerName *GetPlayerName(int idx);       // 0x00494cd0
    // [inferred] name: the PS2 cLobbyDetailsDisplay::Update makes the answer first and tests it afterwards.
    int  ChatIsOpen() const { return (m_serverState == 2 || m_clientState == 4) && m_unk2a84 != 0; }
    void GetMyDataFromGameManager();   // 0x00494b20 (PS2 0x305980)
    void NeitherServerNorClient();     // 0x00493970
    void UpdateServerList();           // 0x00493990
    void RefreshServerList();          // port
    void ClearNetPlayerData();         // 0x004936d0
// Broadcast this station's player name. 0x1c-byte message: type 4, the 20-byte sPlayerName, and a flag
// that is set when a specific destination was given. First of three same-shape siblings
// (BroadcastMyCar 0x00494170, BroadcastMyMinifig 0x00494220).
void BroadcastMyName(int dest);                           // 0x004940c0 (PS2 0x00304a70)
    void BroadcastMyCar(int dest);                            // 0x00494170 (PS2 0x00304b80)
    void BroadcastMyMinifig(int dest);                        // 0x00494220 (PS2 0x00304c90)
    int  CheckDataIsPresent(float dt);                        // 0x004949a0 (PS2 0x00305710)
    // CheckDataIsPresent 0x004949a0 asks again for whatever a player has not sent yet. Names [inferred].
    void RequestName(unsigned int player);      // 0x004942f0
    void RequestCar(unsigned int player);       // 0x00494330
    void RequestMinifig(unsigned int player);   // 0x00494370
    int  StartServer();                // 0x004937f0
    int  StartClient();                // 0x004938f0
    void StopServer();                 // 0x004938b0
    void StopClient();                 // 0x00493930
    int  ConnectToServer(int idx);     // 0x004939c0
    void NetworkRacerFinished(int id); // 0x00494d10
    int  CanEndRace();                 // 0x00494d80
    void ServerStartingPreRace();      // 0x004943b0
    void ProcessServer(float dt);      // 0x00493c40 (PS2 0x304430) -- per-frame server state machine
    void ServerStartingRace();         // 0x00494420 (declared-only here; RNG/shuffle body, PS2 0x304e50)
    virtual int UpdateObject(float dt);   // 0x00493a40 (vtable slot 6)
    int  AddPlayer(int id);            // port, a piece of MaintainPlayerData: the record of a player in the game, -1 if there is none
    bool HasMyData();                  // port
    void SendAgain(int part, int player);   // port
    void ProcessClient(float dt);      // 0x00493dd0 (PS2 0x304640) 
    void MaintainPlayerData(float dt); // 0x00494670 (PS2 0x305260)
    void LoadingComplete();            // 0x00494a50
    void BroadcastSyncPulse();         // 0x00494ae0
    void ThatsItManGameOverManGameOver();      // 0x00494de0
    void LetsGoNextRaceDriverTypePeople();     // 0x00494e20
    void IQuiteEnjoyedThatSoLetsDoItAgain();   // 0x00494e60
    // 0x00493690 -- MSVC ??_G, VTABLE SLOT 0 of the class vtable 0x005342bc (the ONLY dword in the whole
    // image pointing here). The class's own ~cNetworkControl is INLINED into it: restore the vptr,
    // destroy the member @+0xdc0, then chain the cObject base dtor 0x004a2ed0.
    void *ScalarDeletingDtor(char flags);
    // Attested by LR2.MAP; no PC body of its own is identified (empty or folded, or not located). Return types [inferred].
    int  ReInitialisable() { return 0; }                        // PS2 0x00305de0
    void InitialiseObject();                       // PS2 0x00303be0
    int  ReadServer();                             // port: the one for games over the internet; 0 = none
    void ShutDownObject();                         // PS2 0x00303bd0
    // The receiver (NetworkReceiver.cpp). Retail has only the names of these, in LR2.MAP; return types and contents are ours.
    void MessageHandler(void *message, int size, int sender);
    void ReceiveCarData(int player, struct sPacket_CarData *packet);
    void ReceiveMinifigData(int player, struct sPacket_MinifigData *packet);
    void ReceiveName(int player, struct sPacket_NameData *packet);
    bool ReceiveRaceInformation(struct sPacket_RaceStarting *packet);
    void PrepareRace();                             // port
    int  CountComputers(int numPlayers) const;      // port: as many cars as the host wants to have besides
    void HandOverMyData();                          // port, a piece of ProcessClient
    bool ReceiveStart(struct sPacket_RaceStarting *packet);     // port
    bool CanChangeChoices() const;                  // port: in the lobby, and nobody has started the race
    void ShareMyself();                             // port: another car or figure
    void ShareRace();                               // port: the host has chosen another track
    void ShowChosenRace() const;                    // port: in the race data, where the menus have it
    void LeaveLobby();                              // port
    bool IsRaceOver() const;                        // port: this and all below; between the race and what the host chooses
    int  FindPresentRacers() const;                 // a bit for each racer whose player is still there
    void SameRace(int present);
    void NextRace(int present);
    void BackToLobby();
    void PrepareAgain(int present);
    void TakeOwnPlace();                            // our car and figure back to the first record, where the menus have them
    void EndLostRace();                             // the host has gone
    void LeaveRace();                               // the player wants to go, the others go on
    void QuitToMenus();                             // a piece of BackToLobby and LeaveRace
    void BeginRace();                               // port: all have loaded the level
    bool IsHeld();                                  // port: the inputs of the next step are still on the way; says so on the screen if it takes long
    void HostHasChanged();                          // port: this and the next two, in a room on a server
    void TakeOver();                                // from the host who has left: this computer chooses the races from now on
    void TellNewHost();                             // what the old one has heard from us already
    int  CountReady();                              // port: m_finished of those who are there
    bool IsHostHere() const;                        // port
    void TimeAnswers(unsigned int milliseconds);            // port, a piece of ProcessServer: so much time has passed since the last call
    void DismissLatePlayers(unsigned int milliseconds);     // port: so much time has passed since the last call
    void BeginInputs() const;                               // port
    bool HasLeftTheRace(const sNetPlayer &player) const;    // port: from this step on the computer drives
    void ReplaceUnknownCars(const class cLegoUniqueBlocks &blocks);     // port: the list of blocks of the race is there
    void RequestCarData(int);                                           // LR2.MAP, unused; return type [inferred]
    void RequestMinifigData(int);                                       // LR2.MAP, unused; return type [inferred]
    void SendPingResponse();
    void ReadRaceOptions();
    bool HasRaceOption(eRaceOption option) const;
    int  GetRaceOption(eRaceOption option) const;
    void ChangeRaceOption(eRaceOption option, int step);
    float GetStrengthFactor() const;
    void SendRaceInfo(int player);
    void StartTheRace();
};
void MessageHandlerPassthrough(void *message, int size, int sender);    // LR2.MAP; for cNetworkManager::Initialise
LR2_CHECK(sizeof(cNetworkControl) == 0x2b0c + 3 * sizeof(int));     // port: and the options of the race

#endif // LR2_NETWORKCONTROL_H
