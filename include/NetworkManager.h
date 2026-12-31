#ifndef LR2_NETWORKMANAGER_H
#define LR2_NETWORKMANAGER_H

// cNetworkManager: the network as the game sees it. The names are those of the PS2 version. Retail had DirectPlay 8 below it, the port has
// include/NetSession.h, which is described in docs/NETWORK.md.

#include "NetDelay.h"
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

const int NET_INPUTS_AGAIN = 2;

// The inputs of one player in one step.
struct sNetworkControlMessage {
    sNetworkControlMessage() : type(-100), gameId(0), frame(0), race(0), delays(), held(0), heard(0) {}

    int          type;
    int          gameId;                // whose inputs
    cControlData data;
    unsigned int frame;
    unsigned int race;                  // port: of BeginControlData
    // Port: the two steps before once more, in case their packets got lost. And what the host needs to find the delay, see NetDelay.h.
    cControlData  before[NET_INPUTS_AGAIN];     // one step before, two steps before
    unsigned char delays[1 + NET_INPUTS_AGAIN]; // that the host wants, with this step and with those before; 0 = that one is not here
    unsigned char held;                 // milliseconds since the inputs `heard` have come
    unsigned int  heard;                // to the host: the newest step that came from there, 0 = none
};

// The last steps that came from a player, or that went out for one.
struct cNetFrames {
    void         Reset();
    void         Add(unsigned int frame);
    bool         Has(unsigned int frame) const;
    unsigned int GetNewest() const;     // 0 = none

private:
    unsigned int m_frames[0x40];
    int          m_cursor;
};

struct cNetPlayerRecord {
    int          gameId;                // from 1 on, the same on every computer
    cController *controller;            // 0 until RegisterController
    cNetFrames   received;
    cNetFrames   sent;
    bool         hasGone;               // during a race the record stays
    unsigned int emptyFrom;             // the first step without inputs of somebody who has gone; all computers need the same one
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
    // Called with the GameID of a player who has gone, and the newest step that came from there. In a race it is the first step without inputs.
    eNetEnd GetEnd() const;             // why the last game is over, or could not be joined
    void SetDeadPlayerCallback(void (*callback)(int, unsigned int)) { m_deadPlayerCallback = callback; }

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
    void GetActiveGameIDs(int *ids, int &outCount) const;

    void RegisterController(int gameId, cController *controller);
    void BroadcastControlData(cController *controller, cControlData &data, unsigned int frame);
    void RequestControlData(cController *controller, unsigned int frame);
    int  IsFrameAvailable(cController *controller, unsigned int frame) const;
    void StopForData(cController *controller, unsigned int frame);      // holds the game until this step has come
    // Asked again and again while the game is held. 0 = the program is to end: StopForData returns without the step, now and from then on.
    void SetHeldCallback(int (*callback)()) { m_heldCallback = callback; m_isLeaving = false; }
    int  AreWeBroadcastingControlData() const { return m_isBroadcasting; }
    void SetBroadcastingControlData(int isBroadcasting);        // 0 also ends the race
    // The steps of a race count from 0 again. `race` is another number for each one and the same on all computers: inputs of the last race
    // that come late, and those of a player who has begun the next one already, do not count. From here on somebody who leaves is waited
    // for until EndControlData says up to which step there are inputs. The host finds that out by itself; it has everything that anybody
    // has used already.
    void BeginControlData(unsigned int race);
    void EndControlData(int gameId, unsigned int frame);
    // The delay of the inputs, see NetDelay.h. The first one comes from the host with the start of the race.
    int  FindStartDelay() const;
    void SetStartDelay(int delay);
    void BeginStep(unsigned int step);                          // before its inputs are read; may change the delay
    bool HasSentInputs(unsigned int step) const;                // our own
    void UsedInputs(const cController *controller, unsigned int step, unsigned int frame);     // in `step` those of `frame`
    bool IsFrameEmpty(const cController *controller, unsigned int frame) const;     // nobody drives any more

private:
    static const int MOST_PLAYERS = NET_MOST_PLAYERS;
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
    void SendControlData(int gameId, const cControlData &data, unsigned int frame, int type, int dest);
    void ReceiveControlData(const sNetworkControlMessage &message, int sender);
    void TakeControlData(cNetPlayerRecord &player, const cControlData &data, unsigned int frame, unsigned char delay);
    unsigned char GetWantedDelay(unsigned int frame) const;
    void SendRequestedControlData(int gameId, unsigned int frame, int sender);
    unsigned int FindFirstMissing(const cNetPlayerRecord &player) const;
    void LoseHost();
    void TellWaits();
    void RemoveRecord(cNetPlayerRecord *player);

    cNetworkTransport *m_transport = nullptr;
    void (*m_messageHandler)(void *, int, int) = nullptr;
    void (*m_deadPlayerCallback)(int, unsigned int) = nullptr;
    cNetPlayerRecord   m_players[MOST_PLAYERS] = {};
    int                m_playerCount = 0;
    int                m_localGameId = 0;
    int                m_hostGameId = 0;
    int                m_serverIsReady = 0;
    int                m_isBroadcasting = 0;
    bool               m_isInRace = false;
    unsigned int       m_race = 0;
    int                m_stopGameId = 0;        // whose step StopForData waits for, 0 = nobody's
    unsigned int       m_lastTracker = 0;
    int (*m_heldCallback)() = nullptr;
    bool               m_isLeaving = false;     // what the held callback has said
    // The delay that the host wants, by the step whose inputs said so.
    static const int   DELAYS = 64;
    unsigned int       m_delaySteps[DELAYS] = {};
    unsigned char      m_delays[DELAYS] = {};
    cNetDelayMeter     m_meter;                 // of the host
    int                m_startDelay = 0;
    int                m_nextDelay = 0;         // from the step after m_nextDelayAfter on, 0 = no other one
    unsigned int       m_nextDelayAfter = 0;
    unsigned int       m_cameAt = 0;                        // the message that is looked at
    unsigned int       m_heardStep = 0, m_heardAt = 0;      // the newest inputs of the host
    unsigned int       m_waits = 0, m_waited = 0, m_longestWait = 0;        // for inputs since the log was told: how often, and milliseconds
    unsigned int       m_waitsToldAt = 0;                   // the step
};

#endif // LR2_NETWORKMANAGER_H
