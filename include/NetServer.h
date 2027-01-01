#ifndef LR2_NETSERVER_H
#define LR2_NETSERVER_H

// The server that introduces players over the internet to each other, see docs/INTERNET.md; the packets are in docs/NETWORK.md. Port only. It is
// a program of its own (tools/server) and knows nothing of the game. It knows neither sockets nor a clock.
//
// A host signs in with its public key and has to show that it has the secret one. A guest names the code of the host and gets the key and the
// address; the host gets the address of the guest. Then both send to each other, and the routers of both let that in.
//
// Anybody can send packets here, also with the address of somebody else. So the server remembers nothing and tells nobody anything before the sender
// has shown that it gets what is sent to its address, and no answer is larger than the question.
//
// A host can also make its game public. Then it is in the list that everybody can ask for: with the code and what the host says about the game, but
// without the address.
//
// Some routers do not let the two through to each other. Then the guest asks for a relay, and the server passes on what they send. It cannot read
// that; it only knows between whom it goes.

#include "NetRooms.h"
#include "NetServerPackets.h"

struct cNetServerUser {
    virtual void SendPacket(const sPlatformAddress &to, const unsigned char *packet, int size) = 0;
protected:
    ~cNetServerUser() = default;
};

// Large: not for the stack.
struct cNetServer {
    static constexpr int MOST_HOSTS = 1024;
    static constexpr int MOST_HOSTS_AT_ONE_PLACE = 16;              // behind one IPv4 address or in one IPv6 network
    static const unsigned int REMEMBERED = 60000;               // milliseconds; a host signs in again every 20 seconds
    static const unsigned int LISTED = 20000;                   // milliseconds; a host says every 5 seconds that its game is still open
    static constexpr int MOST_RELAYS = 256;
    static constexpr int MOST_RELAYS_AT_ONE_PLACE = 16;             // for the guests there
    static const unsigned int RELAY_REMEMBERED = 30000;         // after the last packet of the guest

    // `secret`: NET_KEY_SIZE random bytes. `relaySpeed`: bytes per millisecond that all relays together may pass on; 0 = none.
    cNetServer(cNetServerUser &user, const unsigned char *secret, unsigned int relaySpeed, unsigned int now, cNetRooms *rooms = 0);     // `rooms`: races that this server runs itself; 0 = none
    // Each round: TakePacket for every packet that has come, then Update.
    void TakePacket(const sPlatformAddress &from, const unsigned char *packet, int size, unsigned int now);
    void Update(unsigned int now);
    int  GetHostCount() const;
    int  GetPublicCount() const;
    int  GetRelayCount() const;

private:
    struct sPlace {                             // of a host, over IPv4 or over IPv6
        bool             isUsed;
        unsigned int     signedAt;
        unsigned int     number;                // of the packets with which the host signed in; it tells those of the server from others by it
        unsigned char    protocol;
        sPlatformAddress address;
    };
    struct sHost {
        unsigned char    key[NET_KEY_SIZE];
        unsigned char    code[NET_CODE_SIZE];
        sPlace           places[2];             // IPv4, IPv6
        bool             isPublic;
        unsigned int     listedAt;
        sNetListing      game;                  // if it is public
    };
    struct sSender {                            // how much those behind one address may ask for
        unsigned int     askedAt;
        unsigned int     used;
    };
    struct sBudget {                            // of bytes
        unsigned int     left;
        unsigned int     filledAt;
    };
    struct sRelay {
        bool             isUsed;
        unsigned int     number;
        sPlatformAddress host, guest;
        unsigned int     usedAt;
        sBudget          budget;
    };
    static constexpr int SENDERS = 4096;

    void TakeSignIn(const sPlatformAddress &from, const sNetHeader &header, const unsigned char *packet);
    void TakeProof(const sPlatformAddress &from, const sNetHeader &header, const unsigned char *packet, unsigned int now);
    bool HasCookie(const sPlatformAddress &from, const sNetHeader &header, const unsigned char *cookie);
    sHost *FindHost(const unsigned char *code);
    void TakeAsk(const sPlatformAddress &from, const sNetHeader &header, const unsigned char *packet, unsigned int now);
    void TakeGame(const sPlatformAddress &from, const sNetHeader &header, const unsigned char *packet, unsigned int now);
    void TakeAskGames(const sPlatformAddress &from, const sNetHeader &header, const unsigned char *packet);
    void TakeAskRelay(const sPlatformAddress &from, const sNetHeader &header, const unsigned char *packet, unsigned int now);
    sRelay *OpenRelay(const sPlatformAddress &host, const sPlatformAddress &guest, const sNetHeader &header, unsigned int now);
    void TakeRelayed(const sPlatformAddress &from, unsigned int number, const unsigned char *packet, int size, unsigned int now);
    static bool Spend(sBudget &budget, unsigned int speed, unsigned int size, unsigned int now);
    eNetAnswer Remember(const sPlatformAddress &from, const sNetHeader &header, const unsigned char *key, unsigned int now);
    bool IsTooMuch(const sPlatformAddress &from, unsigned int now);
    void MakeCheck(unsigned char *check, cNetHandshake &handshake) const;
    void MakeFreshKey(unsigned char *freshKey, const sPlatformAddress &from, const sNetHeader &header, const unsigned char *key, unsigned int period) const;
    void MakeCookie(unsigned char *cookie, const sPlatformAddress &from, const sNetHeader &header, unsigned int period) const;
    void MakeSecret(unsigned char *hash, unsigned char purpose, const sPlatformAddress &from, const sNetHeader &header, unsigned int period,
                    const unsigned char *key) const;

    cNetServerUser &m_user;
    cNetRooms      *m_rooms;
    unsigned char   m_secret[NET_KEY_SIZE];
    unsigned int    m_period;                   // goes up now and then; what was made in the one before the last is no longer valid
    unsigned int    m_periodAt;
    sHost           m_hosts[MOST_HOSTS];
    sSender         m_senders[SENDERS];
    sRelay          m_relays[MOST_RELAYS];
    unsigned int    m_relaysOpened;             // so that each one has another number
    unsigned int    m_relaySpeed;
    sBudget         m_relayBudget;
};

#endif // LR2_NETSERVER_H
