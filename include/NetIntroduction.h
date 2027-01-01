#ifndef LR2_NETINTRODUCTION_H
#define LR2_NETINTRODUCTION_H

// The players' side of the server that introduces them to each other (NetServer.h, docs/INTERNET.md). Port only. It knows neither sockets nor a clock, but
// it has to use the same socket as the session: the routers let in only what comes back to the port that something was sent from.
//
// The host signs in and stays signed in. When it hears of a guest it sends a few packets there, which open its own router; they do not have to arrive. The
// guest asks for a code until it knows the address, and then searches for the game there as it does everywhere (cNetSession). If the game does not
// answer there for some seconds, the guest asks for a relay as well. For the session that is one more address, which exists only here: what it sends
// there has to go through SendRelayed, and what comes from there through TakeRelayed.

#include "NetServerPackets.h"

// A host can offer its game to everybody. The server then has it in the list that others get with StartListing. Who has chosen a game there goes on with
// StartAsking and its code.
struct cNetIntroductionUser {
    virtual void SendPacket(const sPlatformAddress &to, const unsigned char *packet, int size) = 0;
    virtual void GetRandomBytes(unsigned char *bytes, int size) = 0;        // that nobody can guess
protected:
    ~cNetIntroductionUser() = default;
};

enum eNetIntroduction {
    NET_INTRODUCTION_NONE,
    NET_INTRODUCTION_WAITING,       // the server has not answered yet
    NET_INTRODUCTION_DONE,          // the host is signed in; the guest knows the host, or the list
    NET_INTRODUCTION_UNKNOWN,       // the guest: no game with this code. It goes on asking
    NET_INTRODUCTION_OTHER_NETWORK, // the guest: the host cannot be reached over IPv4, or not over IPv6
    NET_INTRODUCTION_FULL           // the host: the server takes no more
};

struct cNetIntroduction {
    static constexpr int MOST_ADDRESSES = 6;        // of the host, for the guest

    explicit cNetIntroduction(cNetIntroductionUser &user);

    // Of all the addresses of the server, the first one of IPv4 and the first one of IPv6 are used, both at the same time.
    void StartHosting(const sPlatformAddress *servers, int count, const unsigned char *secretKey, unsigned int now);
    void StartAsking(const sPlatformAddress *servers, int count, const unsigned char *code, unsigned int now);
    // The code of a room on the server leads to the room itself, see GetRoom. Zeros as a code: any free room.
    void StartListing(const sPlatformAddress *servers, int count, unsigned int dataSum, unsigned int now);
    void Stop();
    void Offer(const sNetListing *game);                        // of the host, each round; 0 = not for everybody (any more)
    // Each round: TakePacket for every packet that has come, then Update. True: it was one of these and for nobody else.
    bool TakePacket(const sPlatformAddress &from, const unsigned char *packet, int size, unsigned int now);
    void Update(unsigned int now);

    // A packet through the relay: what is in it, with its size and the address for the session. 0 = it is not one.
    const unsigned char *TakeRelayed(sPlatformAddress &from, const unsigned char *packet, int &size) const;
    static bool IsRelayed(const sPlatformAddress &address);
    void SendRelayed(const sPlatformAddress &to, const unsigned char *packet, int size);        // also after Stop, for the game that was joined
    void SetReached() { m_isReached = true; }                   // the guest has found the game, so it needs no (other) way

    eNetIntroduction GetState() const;
    bool IsAsking() const { return m_kind == ASKING; }
    bool IsListing() const { return m_kind == LISTING; }
    int  GetListedCount() const { return m_listedCount; }       // public games
    const sNetListed &GetListed(int i) const { return m_listed[i]; }
    int  GetAddresses(sPlatformAddress *addresses) const;       // of the host, MOST_ADDRESSES at most; for the guest
    // The room that was asked for: the server's address, the public key and the number for the connection. False: it is no room, or not known yet.
    bool GetRoom(sPlatformAddress &address, unsigned char *key, unsigned int &ticket) const;
    const unsigned char *GetHostKey() const { return m_hostKey; }       // fits the code; for the guest once there is an address

private:
    enum eKind { NOTHING, HOSTING, ASKING, LISTING };
    struct sLine {                              // to the server over IPv4, or over IPv6
        bool             isUsed;
        sPlatformAddress server;
        unsigned int     number;
        eNetIntroduction state;
        unsigned int     askedAt;
        unsigned int     wait;                  // until it asks again
        unsigned int     answeredAt;
        unsigned char    cookie[NET_COOKIE_SIZE];
        bool             isFound;
        sPlatformAddress host;                  // for the guest: what the server says
        unsigned short   otherPort;             // and the port from which the host really sends, if it is another one; or 0
        unsigned int     ticket;                // of a room; 0 = it is none
        bool             isRelayNeeded;
        unsigned int     knownAt;               // since when the server knows the host
        bool             isHostKnown;
        bool             hasRelay;
        unsigned int     relay;                 // its number
        unsigned int     offeredAt;             // by the host
        int              listedCount;
        sNetListed       listed[NET_MOST_LISTED];
    };
    struct sGuest {
        sPlatformAddress address;
        int              hellos;                // still to be sent
        unsigned int     saidAt;
    };
    static constexpr int MOST_GUESTS = 16;

    void Start(eKind kind, const sPlatformAddress *servers, int count);
    void Ask(sLine &line, unsigned int now);
    void AskRelay(const sLine &line);
    void SendGame(sLine &line, const sNetListing &game, unsigned int now);
    void TakeGames(sLine &line, const unsigned char *packet, int size);
    void Prove(const sLine &line, const unsigned char *check);
    void TakeFound(sLine &line, const unsigned char *packet, unsigned int now);
    void AddGuest(const sPlatformAddress &address, unsigned int now);
    void SayHello(sGuest &guest, unsigned int now);

    cNetIntroductionUser &m_user;
    eKind         m_kind;
    unsigned char m_secretKey[NET_KEY_SIZE];
    unsigned char m_hostKey[NET_KEY_SIZE];      // the public one
    unsigned char m_code[NET_CODE_SIZE];
    sLine         m_lines[2];
    sPlatformAddress m_servers[2];              // of the lines; stay after Stop
    bool          m_hasServer[2];
    bool          m_isReached;
    sGuest        m_guests[MOST_GUESTS];
    int           m_nextGuest;
    bool          m_isOffered, m_isOfferNew;
    sNetListing   m_offered;
    unsigned int  m_dataSum;                    // for the list
    sNetListed    m_listed[2 * NET_MOST_LISTED];        // from both lines, each game once
    int           m_listedCount;
};

#endif // LR2_NETINTRODUCTION_H
