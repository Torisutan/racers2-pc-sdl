#ifndef LR2_NETSESSION_H
#define LR2_NETSESSION_H

// A game over the network: opening one, finding those of others, joining, who is in it, and messages between the players. Port only;
// retail had DirectPlay for this. Every player has one connection, to the host, who passes messages on. Described in docs/NETWORK.md.
// Like NetConnection.h it knows neither sockets nor a clock and needs no thread. It is about half a megabyte large, too much for the stack.

#include <optional>
#include <vector>
#include "NetConnection.h"
#include "PlatformNetwork.h"    // only sPlatformAddress

const int NET_MOST_PLAYERS = 8;
const int NET_MOST_GAMES = 16;              // in the list of games that were found
const int NET_NAME_SIZE = 32;               // of a game, with the 0 at the end
const int NET_EVERYONE = 0;                 // as a player: all others
const int NET_ROOM = 0xffff;                // as a player: the server whose room it is; nobody else hears that
const int NET_DATA_HEADER = 3;              // before a message to a player
const int NET_LONGEST_DATA = NET_MESSAGE_SIZE - NET_DATA_HEADER;
const int NET_LONGEST_LOSSY_DATA = NET_PART_SIZE - NET_DATA_HEADER;

enum eNetSession { NET_SESSION_NONE, NET_SESSION_JOINING, NET_SESSION_JOINED, NET_SESSION_HOSTING };
enum eNetEnd {                  // why there is no session any more; also sent to those who may not join, so the numbers are fixed
    NET_END_NONE = 0,
    NET_END_FULL = 1,
    NET_END_LOCKED = 2,         // the host takes nobody at the moment
    NET_END_OTHER_VERSION = 3,
    NET_END_OTHER_DATA = 4,     // the race data differ
    NET_END_LEFT,               // by Leave
    NET_END_HOST_LEFT,
    NET_END_LOST,               // no answer (any more)
    NET_END_BROKEN              // the other side does not keep to the protocol
};

struct sNetGame {               // a game that was found
    unsigned int     id;
    sPlatformAddress address;
    char             name[NET_NAME_SIZE];
    int              players, mostPlayers;
    bool             otherVersion;  // of the protocol
    bool             otherData;
    unsigned int     seenAt;
    unsigned int     addressSeenAt; // the last answer from `address`
    unsigned char    key[NET_KEY_SIZE];     // the public one of the host, for the connection; zeros if it has another version
    unsigned int     ticket;        // the number that the connection has to have, from the server whose room it is; 0 = any
};
struct sNetPlayerNumber {
    int  number;                // from 1 on; the same for everyone, not used again soon
    bool isHost;
};

struct cNetSessionUser {
    virtual void SendPacket(const sPlatformAddress &to, const unsigned char *packet, int size) = 0;
    virtual void SendPacketToEveryone(const unsigned char *packet, int size) = 0;      // who may have a game: in the local networks, or wherever else the user knows of one
    virtual void GetRandomBytes(unsigned char *bytes, int size) = 0;        // that nobody can guess
    // These may call Send, but nothing else.
    virtual void PlayerCame(int player) = 0;
    virtual void PlayerGone(int player) = 0;
    virtual void HostChanged(int player) = 0;       // in a room: this player chooses the race from now on
    virtual void TakeMessage(int from, const unsigned char *message, int size) = 0;
protected:
    ~cNetSessionUser() = default;
};

struct cNetSession final : private cNetConnectionUser {
    // `dataSum` stands for everything that has to be the same for all players of a race.
    cNetSession(cNetSessionUser &user, unsigned int dataSum);
    void SetDataSum(unsigned int dataSum) { m_dataSum = dataSum; }     // while there is no game

    // Each of them ends the session there was before.
    void Host(const char *name, int mostPlayers);
    // A room on a server, which is no player itself. The first player is the host for the others, as far as they can see; if that one leaves, it is the next one.
    // Until somebody is in it, it is for any race data.
    void HostRoom(const char *name, int mostPlayers);
    bool IsRoom() const { return m_isRoom; }                    // also for the players in it
    void NameRoom(const char *name, bool isPublic);             // by its first player; before that it has no name and is in no list
    bool IsPublic() const { return m_isPublic; }
    bool Knows(const sPlatformAddress &from, unsigned int connection) const;       // it is one of its connections, or was a short while ago
    const unsigned char *GetPublicKey() const { return m_publicKey; }
    void Join(const sNetGame &game, unsigned int now);
    const unsigned char *GetSecretKey() const { return m_secretKey; }       // of the host, NET_KEY_SIZE bytes
    unsigned int GetDataSum() const { return m_dataSum; }
    const char  *GetName() const { return m_name; }             // of the host, NET_NAME_SIZE bytes
    int          GetMostPlayers() const { return m_mostPlayers; }
    bool         IsLocked() const { return m_isLocked; }
    void Leave();
    // Both for the host. In a room the server does it.
    void Dismiss(int number);                                   // ends the connection of this player
    // During a race a connection may be silent for longer before it is given up: whoever comes back in time goes on.
    static constexpr unsigned int LONGEST_SILENCE = 20000;      // milliseconds
    void SetPatient(bool isPatient);
    void SetLocked(bool locked);                                // the game is not found then, and nobody can join

    void StartSearch(unsigned int now);                         // forgets those found before
    void StopSearch() { m_isSearching = false; }
    bool IsSearching() const { return m_isSearching; }
    int  GetGameCount() const { return m_gameCount; }
    const sNetGame &GetGame(int i) const { return m_games[i]; }

    // To one player, NET_EVERYONE or NET_ROOM. 0 = it cannot be sent.
    int  Send(int to, const void *message, int size, eNetDelivery delivery);
    bool MustWait(int size) const;      // for the player of a game: no room for a message that has to arrive. A host keeps some for each player, and gives up one for whom they are too many
    // Each round: TakePacket for every packet that has come, then Update.
    void TakePacket(const sPlatformAddress &from, const unsigned char *packet, int size, unsigned int now);
    void Update(unsigned int now);

    eNetSession GetState() const { return m_state; }
    eNetEnd     GetEnd() const { return m_end; }
    int         GetOwnNumber() const { return m_ownNumber; }     // 0 = none yet
    int         GetPlayerCount() const { return m_playerCount; }
    const sNetPlayerNumber &GetPlayer(int i) const { return m_players[i]; }
    unsigned int GetSlowestRoundTrip() const;                    // milliseconds, of the connections there are

private:
    struct sPeer {
        std::optional<cNetConnection> connection;
        sPlatformAddress address;
        int              number;        // 0 = has not joined yet
        unsigned int     since;
        eNetEnd          refused;       // why it may not join, or NET_END_NONE
        std::vector<unsigned char> waiting;     // sure messages for which the connection has no room: two bytes for the size of each, then itself
    };
    struct sEnded {
        sPlatformAddress address;
        unsigned int     number;
        eNetEnd          refused;
        bool             hasEndPacket;
        unsigned char    endPacket[NET_END_SIZE];
    };

    void SendPacket(cNetConnection &connection, const unsigned char *packet, int size) override;
    void TakeMessage(cNetConnection &connection, const unsigned char *message, int size, eNetDelivery delivery) override;

    void TakeFromHost(cNetConnection &host, const unsigned char *message, int size);
    void TakeFromPlayer(sPeer &peer, const unsigned char *message, int size, eNetDelivery delivery);
    void TakeJoin(sPeer &peer, const unsigned char *message, int size);
    void TakeOffer(const sPlatformAddress &from, const unsigned char *packet, int size, bool sameVersion, unsigned int now);
    void SendOffer(const sPlatformAddress &to, unsigned int search);
    void Refuse(const sPlatformAddress &to, unsigned int connection, eNetEnd why);
    void SendSearch(unsigned int now);
    void SendSurely(sPeer &peer, const unsigned char *message, int size);
    void SendWaiting(sPeer &peer);
    void Announce(sPeer &peer, unsigned char kind, int player);
    void AddPlayer(int number, bool isHost);
    void RemovePlayer(int number);
    bool IsPlayer(int number) const;
    bool IsOwnHost() const;         // in a room
    void StartHosting(const char *name, int mostPlayers);
    void NameHost(int number);
    void TakeOrder(const sPeer &peer, const unsigned char *message, int size);
    void OpenPeer(sPeer &peer, const sPlatformAddress &address, unsigned int number, const unsigned char *hostKey, unsigned int now);
    unsigned int GetRandom();
    void ClosePeer(sPeer &peer);
    void DropPeer(sPeer &peer);     // the same, and the others hear that the player is gone
    void EndSession(eNetEnd why);

    cNetSessionUser &m_user;
    unsigned int     m_dataSum;
    eNetSession      m_state;
    eNetEnd          m_end;
    int              m_ownNumber;
    int              m_nextNumber;
    bool             m_isLocked;
    bool             m_isPatient;
    bool             m_isRoom, m_isPublic;
    int              m_mostPlayers;
    unsigned int     m_gameId;
    char             m_name[NET_NAME_SIZE];
    unsigned char    m_secretKey[NET_KEY_SIZE];         // of the host, new for each game
    unsigned char    m_publicKey[NET_KEY_SIZE];

    sPeer            m_peers[NET_MOST_PLAYERS];         // those of the host; [0] is the host for the others
    sEnded           m_ended[NET_MOST_PLAYERS * 2];     // late packets of these do not open a connection again
    int              m_nextEnded;
    sNetPlayerNumber m_players[NET_MOST_PLAYERS];
    int              m_playerCount;

    bool             m_isSearching;
    unsigned int     m_search;
    unsigned int     m_searchedAt;
    sNetGame         m_games[NET_MOST_GAMES];
    int              m_gameCount;
};

#endif // LR2_NETSESSION_H
