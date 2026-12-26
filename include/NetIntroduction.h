#ifndef LR2_NETINTRODUCTION_H
#define LR2_NETINTRODUCTION_H

// The players' side of the server that introduces them to each other (NetServer.h, docs/INTERNET.md). Port only. It knows neither sockets nor a clock, but
// it has to use the same socket as the session: the routers let in only what comes back to the port that something was sent from.
//
// The host signs in and stays signed in. When it hears of a guest it sends a few packets there, which open its own router; they do not have to arrive. The
// guest asks for a code until it knows the address, and then searches for the game there as it does everywhere (cNetSession).

#include "NetServerPackets.h"

struct cNetIntroductionUser {
    virtual void SendPacket(const sPlatformAddress &to, const unsigned char *packet, int size) = 0;
    virtual void GetRandomBytes(unsigned char *bytes, int size) = 0;        // that nobody can guess
protected:
    ~cNetIntroductionUser() = default;
};

enum eNetIntroduction {
    NET_INTRODUCTION_NONE,
    NET_INTRODUCTION_WAITING,       // the server has not answered yet
    NET_INTRODUCTION_DONE,          // the host is signed in; the guest knows the host
    NET_INTRODUCTION_UNKNOWN,       // the guest: no game with this code. It goes on asking
    NET_INTRODUCTION_OTHER_NETWORK, // the guest: the host cannot be reached over IPv4, or not over IPv6
    NET_INTRODUCTION_FULL           // the host: the server takes no more
};

struct cNetIntroduction {
    static const int MOST_ADDRESSES = 4;        // of the host, for the guest

    explicit cNetIntroduction(cNetIntroductionUser &user);

    // Of all the addresses of the server, the first one of IPv4 and the first one of IPv6 are used, both at the same time.
    void StartHosting(const sPlatformAddress *servers, int count, const unsigned char *secretKey, unsigned int now);
    void StartAsking(const sPlatformAddress *servers, int count, const unsigned char *code, unsigned int now);
    void Stop();
    // Each round: TakePacket for every packet that has come, then Update. True: it was one of these and for nobody else.
    bool TakePacket(const sPlatformAddress &from, const unsigned char *packet, int size, unsigned int now);
    void Update(unsigned int now);

    eNetIntroduction GetState() const;
    bool IsAsking() const { return m_kind == ASKING; }
    int  GetAddresses(sPlatformAddress *addresses) const;       // of the host, MOST_ADDRESSES at most; for the guest
    const unsigned char *GetHostKey() const { return m_hostKey; }       // fits the code; for the guest once there is an address

private:
    enum eKind { NOTHING, HOSTING, ASKING };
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
    };
    struct sGuest {
        sPlatformAddress address;
        int              hellos;                // still to be sent
        unsigned int     saidAt;
    };
    static const int MOST_GUESTS = 16;

    void Start(eKind kind, const sPlatformAddress *servers, int count);
    void Ask(sLine &line, unsigned int now);
    void Prove(const sLine &line, const unsigned char *check);
    void TakeFound(sLine &line, const unsigned char *packet);
    void AddGuest(const sPlatformAddress &address, unsigned int now);
    void SayHello(sGuest &guest, unsigned int now);

    cNetIntroductionUser &m_user;
    eKind         m_kind;
    unsigned char m_secretKey[NET_KEY_SIZE];
    unsigned char m_hostKey[NET_KEY_SIZE];      // the public one
    unsigned char m_code[NET_CODE_SIZE];
    sLine         m_lines[2];
    sGuest        m_guests[MOST_GUESTS];
    int           m_nextGuest;
};

#endif // LR2_NETINTRODUCTION_H
