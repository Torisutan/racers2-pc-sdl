#ifndef LR2_NETWORKMANAGER_H
#define LR2_NETWORKMANAGER_H

// cNetworkManager: the network as the game sees it. The names are those of the PS2 version. Retail had DirectPlay 8 below it, the port has
// include/NetSession.h, which is described in docs/NETWORK.md.

#include "NetSteps.h"
#include "ControlData.h"        // cControlData
#include "NetSession.h"         // eNetEnd
#include "MostRacers.h"
#include "PlatformNetwork.h"    // ePlatformReach

struct cController;
struct cNetworkTransport;       // Network.cpp

struct cNetworkSessionDescription {     // 0x8c, cNetworkControl has five of them
    char name[0x80];
    int  maxPlayers;
    int  currentPlayers;
    int  reserved88;                    // always 0
};

struct cNetPlayerRecord {
    int          gameId;                // from 1 on, the same on every computer
    cController *controller;            // 0 until RegisterController
    bool         hasGone;               // during a race the record stays
};

enum eTransmitResult { TRANSMIT_SENT = 2, TRANSMIT_FAILED = 3 };

enum eNetGames {
    NET_GAMES_BY_CODE,          // in the local networks, and for friends who have the code, if there is a server
    NET_GAMES_LOCAL,            // only in the local networks
    NET_GAMES_PUBLIC            // everybody's, from the list of the server
};

struct cNetworkManager {
    cNetworkManager() = default;
    ~cNetworkManager() { Shutdown(); }
    cNetworkManager(const cNetworkManager &) = delete;
    cNetworkManager &operator=(const cNetworkManager &) = delete;

    // `handler` gets the messages of the others: the message, its size, the GameID of the sender. `findDataSum` calculates a number for everything
    // that has to be the same for all players of a race; it is called when the network is used for the first time. Before this and after
    // Shutdown the other functions do nothing.
    void Initialise(void (*handler)(void *, int, int), ePlatformReach reach, unsigned int (*findDataSum)());
    void Shutdown();
    eNetEnd GetEnd() const;             // why the last game is over, or could not be joined

    // Searches ask only this computer then, which may be outside of the local networks. A name or an address, with or without a port. "" = everyone
    // in the local networks again. After Initialise.
    void SearchOnlyAt(const char *name);
    // The server for games over the internet, a name or an address (docs/INTERNET.md). The host signs in there and has a code, 20 characters with the 0; who knows
    // it finds the game. "" = no server, or no code any more. 0 = that is not a code. After Initialise.
    void SetServer(const char *name);
    bool HasServer() const;
    bool TellServerSilent();                                    // once, if it has been asked for a while and does not answer
    void SetGames(eNetGames games);                             // which ones are searched for and what an own one is, from now on
    eNetGames GetGames() const;
    int  SearchForCode(const char *code);
    int  GetCode(char *text) const;                             // of the own game; 0 = there is none
    int  EnumerateSessions();                                   // goes on until it is cancelled; 0 = no network
    void CancelSessionEnumeration();
    int  GetSessions(cNetworkSessionDescription *out, int &count);      // count: room for so many, then how many there are
    int  CreateSession(const unsigned char *name);
    int  ConnectToSession(int index);                           // of the last GetSessions
    void CloseClient();
    void CloseServer();
    void Dismiss(int gameId);                                   // port: the host takes this player out of the game
    void ServerIsReady(int ready);                              // others can find the game and join
    int  IsServerReady() const { return m_serverIsReady; }
    int  GetConnectionStatus() const;                           // 0 none, 1 being made, 2 in a game

    // To one player (GameID `dest`), to the host (type 0x10) or to everyone (type 8). Type bits: 1 has to arrive, 0x40 not to ourselves. The
    // other bits of retail (2 in sequence, 4 only if there is room, 0x20 wait) make no difference here. Returns eTransmitResult.
    // `tracker` gets a number for GetMessageStatus.
    int  TransmitMessage(const unsigned char *msg, int len, int type, int dest, unsigned int &tracker);
    int  GetMessageStatus(unsigned int /*tracker*/) const { return TRANSMIT_SENT; }     // nothing is left to do for the caller
    // Takes what has come and calls the handlers. Every step.
    int  Update();
    // While a level loads: the others hear that we are still there, but no handler is called. The next Update does that.
    void KeepAlive();

    int  GetLocalPlayerGameID() const { return m_localGameId; }         // 0 = none
    int  GetHostPlayerGameID() const { return m_hostGameId; }           // also after the host has gone
    bool IsRoom() const;                                        // the game is on a server, so another player takes over when the host leaves
    void SetHostCallback(void (*callback)()) { m_hostCallback = callback; }     // called in Update when that has happened
    void GetActiveGameIDs(int *ids, int &outCount) const;

    void RegisterController(int gameId, cController *controller);
    int  AreWeBroadcastingControlData() const { return m_isBroadcasting; }
    // 1: the race begins here, with step 0. The host closes the steps from now on (docs/DEDICATED.md). 0 also ends the race.
    void SetBroadcastingControlData(int isBroadcasting);
    // Before a race, and before the host begins it. `race` is another number for each one and the same on all computers: packets of the last race do not
    // count. `ids`: the GameIDs of the players in the order that all computers have, also of those who have gone since the last race.
    void BeginControlData(unsigned int race, const int *ids, int count);
    bool IsRacing(const cController *controller) const;         // it belongs to a player of the race that runs
    // The inputs of all in this step, the same on all computers. Waits until they are here, only for our own connection, never for a player. The clock of the
    // race follows that of the host. Asked for as often as wanted.
    const cControlData &ReadStep(const cController *controller, unsigned int step);
    void KeepInStep(unsigned int step);
    void SetDriving(bool isDriving) const;                      // false: from now on our own inputs are empty
    bool HasLeft(int gameId, unsigned int step);                // the computer drives in this step
    bool IsAbsent(int gameId, unsigned int step);               // nothing comes from this player at the moment
    // Asked again and again while the game waits. 0 = the program is to end: nothing is waited for from then on.
    unsigned int WaitForNextStep();     // for the inputs after those read last, a moment. If they are not here by then: for how many milliseconds already, else 0
    void SetHeldCallback(int (*callback)()) { m_heldCallback = callback; m_isLeaving = false; }

private:
    static constexpr int MOST_PLAYERS = NET_MOST_PLAYERS;
    static_assert(MOST_PLAYERS <= MOST_RACERS, "each player has a car");

    cNetPlayerRecord *FindPlayer(int gameId);
    const cNetPlayerRecord *FindPlayer(int gameId) const;
    const cNetPlayerRecord *FindPlayer(const cController *controller) const;
    void AddPlayer(int gameId, bool isHost, bool isLocal);
    void RemovePlayer(int gameId);
    void CloseSession();
    void ForgetSession();
    void HandleEvents();
    void HandleMessage(int sender, const unsigned char *sent, int size);
    void CountWait(unsigned int waited);
    bool IsFrom(eStepSource source, int gameId, unsigned int step);
    void LoseHost();
    void BeginStep(unsigned int step);
    bool WaitForStep(unsigned int step);
    void TellWaits();
    void RemoveRecord(cNetPlayerRecord *player);

    cNetworkTransport *m_transport = nullptr;
    void (*m_messageHandler)(void *, int, int) = nullptr;
    cNetPlayerRecord   m_players[MOST_PLAYERS] = {};
    int                m_playerCount = 0;
    int                m_localGameId = 0;
    int                m_hostGameId = 0;
    int                m_serverIsReady = 0;
    int                m_isBroadcasting = 0;
    bool               m_isInRace = false;
    bool               m_isAlone = false;       // nobody closes the steps any more: the host has gone, or in a room we have
    bool               m_isInRoom = false;      // the race
    void (*m_hostCallback)() = nullptr;
    cController       *m_ownController = nullptr;
    int                m_places[MOST_PLAYERS] = {};     // GameIDs, as in the steps
    int                m_placeCount = 0;
    unsigned int       m_begunStep = 0;         // + 1
    unsigned int       m_step = 0;              // that m_inputs has, + 1
    sClosedStep        m_inputs;
    unsigned int       m_lastTracker = 0;
    int (*m_heldCallback)() = nullptr;
    unsigned int       m_behind = 0;            // steps that have come and are not calculated yet
    bool               m_isLeaving = false;     // what the held callback has said
    unsigned int       m_waits = 0, m_waited = 0, m_longestWait = 0;        // for inputs since the log was told: how often, and milliseconds
    bool         m_isHeld = false;
    unsigned int m_heldSince = 0;
};

#endif // LR2_NETWORKMANAGER_H
