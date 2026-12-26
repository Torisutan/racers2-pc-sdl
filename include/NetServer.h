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

#include "NetConnection.h"
#include "PlatformNetwork.h"

const unsigned short NET_SERVER_PORT = 2310;
const int NET_CODE_SIZE = 10;           // the code of a host is the beginning of a hash of its public key: nobody can find another key for it
const int NET_COOKIE_SIZE = 16;
const int NET_ADDRESS_SIZE = 18;        // 16 bytes as in IPv6, 2 bytes port

const int NET_SIGN_IN_SIZE = NET_PACKET_HEADER + NET_KEY_SIZE + 16;                         // 16 zeros, so that the answer is not larger
const int NET_CHECK_SIZE = NET_PACKET_HEADER + NET_HANDSHAKE_SIZE;
const int NET_PROOF_SIZE = NET_PACKET_HEADER + NET_KEY_SIZE + NET_HANDSHAKE_SIZE;
const int NET_SIGNED_IN_SIZE = NET_PACKET_HEADER + 1 + NET_ADDRESS_SIZE;
const int NET_ASK_SIZE = NET_PACKET_HEADER + NET_CODE_SIZE + NET_COOKIE_SIZE + 32;          // 32 zeros, for the same reason
const int NET_COOKIE_ANSWER_SIZE = NET_PACKET_HEADER + NET_COOKIE_SIZE;
const int NET_FOUND_SIZE = NET_PACKET_HEADER + 1 + NET_KEY_SIZE + NET_ADDRESS_SIZE;
const int NET_GUEST_SIZE = NET_PACKET_HEADER + NET_ADDRESS_SIZE;

enum eNetAnswer : unsigned char {
    NET_ANSWER_YES = 0,
    NET_ANSWER_UNKNOWN = 1,         // no host with this code is signed in
    NET_ANSWER_OTHER_NETWORK = 2,   // the host can only be reached over the other one of IPv4 and IPv6
    NET_ANSWER_SERVER_FULL = 3
};

void NetCode(unsigned char *code, const unsigned char *publicKey);
void WriteNetAddress(unsigned char *to, const sPlatformAddress &address);
sPlatformAddress ReadNetAddress(const unsigned char *from);

struct cNetServerUser {
    virtual void SendPacket(const sPlatformAddress &to, const unsigned char *packet, int size) = 0;
protected:
    ~cNetServerUser() = default;
};

// Large: not for the stack.
struct cNetServer {
    static const int MOST_HOSTS = 1024;
    static const int MOST_HOSTS_AT_ONE_PLACE = 16;              // behind one IPv4 address or in one IPv6 network
    static const unsigned int REMEMBERED = 60000;               // milliseconds; a host signs in again every 20 seconds

    // `secret`: NET_KEY_SIZE random bytes.
    cNetServer(cNetServerUser &user, const unsigned char *secret, unsigned int now);
    // Each round: TakePacket for every packet that has come, then Update.
    void TakePacket(const sPlatformAddress &from, const unsigned char *packet, int size, unsigned int now);
    void Update(unsigned int now);
    int  GetHostCount() const;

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
    };
    struct sSender {                            // how much those behind one address may ask for
        unsigned int     askedAt;
        unsigned int     used;
    };
    static const int SENDERS = 4096;

    void TakeSignIn(const sPlatformAddress &from, const sNetHeader &header, const unsigned char *packet);
    void TakeProof(const sPlatformAddress &from, const sNetHeader &header, const unsigned char *packet, unsigned int now);
    void TakeAsk(const sPlatformAddress &from, const sNetHeader &header, const unsigned char *packet);
    eNetAnswer Remember(const sPlatformAddress &from, const sNetHeader &header, const unsigned char *key, unsigned int now);
    bool IsTooMuch(const sPlatformAddress &from, unsigned int now);
    void MakeCheck(unsigned char *check, cNetHandshake &handshake) const;
    void MakeFreshKey(unsigned char *freshKey, const sPlatformAddress &from, const sNetHeader &header, const unsigned char *key, unsigned int period) const;
    void MakeCookie(unsigned char *cookie, const sPlatformAddress &from, const sNetHeader &header, unsigned int period) const;
    void MakeSecret(unsigned char *hash, unsigned char purpose, const sPlatformAddress &from, const sNetHeader &header, unsigned int period,
                    const unsigned char *key) const;

    cNetServerUser &m_user;
    unsigned char   m_secret[NET_KEY_SIZE];
    unsigned int    m_period;                   // goes up now and then; what was made in the one before the last is no longer valid
    unsigned int    m_periodAt;
    sHost           m_hosts[MOST_HOSTS];
    sSender         m_senders[SENDERS];
};

#endif // LR2_NETSERVER_H
