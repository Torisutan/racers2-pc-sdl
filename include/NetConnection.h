#ifndef LR2_NETCONNECTION_H
#define LR2_NETCONNECTION_H

// One connection to another player on top of packets that can get lost, arrive twice or in another order. Port only; retail had
// DirectPlay for this. The format of the packets is in docs/NETWORK.md. It knows neither sockets nor a clock, needs no thread and
// allocates nothing.
//
// Nobody on the way can read or change what is sent. The guest opens the connection and has to know the public key of the host; see NetCipher.h.

#include <bitset>
#include <optional>
#include "NetCipher.h"

const int NET_PACKET_SIZE = 1192;       // PLATFORM_PACKET_SIZE without the header that a relayed packet has around it, see NetServerPackets.h
const int NET_PART_SIZE = 512;          // longer messages are sent in pieces
const int NET_MESSAGE_SIZE = 2048;      // the longest one that arrives surely
const int NET_WINDOW = 32;              // parts that may be on their way at the same time
const int NET_QUEUE = 64;               // parts that may wait for being sent or confirmed

const int NET_PACKET_HEADER = 8;        // the same for all packets of the port, see WriteNetHeader
const unsigned char NET_PROTOCOL = 8;   // goes up with every change that others would not understand
enum eNetPacketKind {
    NET_PACKET_DATA = 0, NET_PACKET_END = 1,                                // of a connection
    NET_PACKET_SEARCH = 2, NET_PACKET_OFFER = 3, NET_PACKET_REFUSED = 4,    // without one, see NetSession.h
    NET_PACKET_OPEN = 5, NET_PACKET_ANSWER = 6,                             // how a connection begins: from the guest, from the host
    NET_PACKET_SIGN_IN = 7, NET_PACKET_CHECK = 8, NET_PACKET_PROOF = 9,     // between a player and the server, see NetServer.h
    NET_PACKET_SIGNED_IN = 10, NET_PACKET_ASK = 11, NET_PACKET_COOKIE = 12, NET_PACKET_FOUND = 13, NET_PACKET_GUEST = 14,
    NET_PACKET_HELLO = 15,                                                  // from the host to a guest, only so that the routers let the guest in
    NET_PACKET_ASK_RELAY = 16, NET_PACKET_RELAY = 17, NET_PACKET_RELAYED = 18,  // through the server, if there is no other way
    NET_PACKET_GAME = 19, NET_PACKET_ASK_GAMES = 20, NET_PACKET_GAMES = 21  // the list of public games at the server
};
const int NET_SEALED_HEADER = NET_PACKET_HEADER + 8;                        // of a data or end packet, with its counter
const int NET_OPEN_SIZE = NET_PACKET_HEADER + NET_HANDSHAKE_SIZE;           // of an open or answer packet
const int NET_END_SIZE = NET_SEALED_HEADER + NET_TAG_SIZE;

struct sNetHeader {
    unsigned char protocol;
    unsigned char kind;             // eNetPacketKind
    unsigned int  connection;       // chosen at random by the one who joins; tells an old connection from a new one
};
// All numbers are sent with the highest byte first.
void           WriteNet16(unsigned char *to, unsigned int value);
void           WriteNet32(unsigned char *to, unsigned int value);
unsigned short ReadNet16(const unsigned char *from);
unsigned int   ReadNet32(const unsigned char *from);
void           WriteNet64(unsigned char *to, uint64_t value);
uint64_t       ReadNet64(const unsigned char *from);
void WriteNetHeader(unsigned char *packet, const sNetHeader &header);
int  ReadNetHeader(const unsigned char *packet, int size, sNetHeader &header);       // 0 = not a packet of this game

enum eNetDelivery {
    NET_SURELY,         // arrives once, after those sent before it
    NET_ONCE_AT_MOST    // may get lost or arrive late; NET_PART_SIZE bytes at most
};
enum eNetState {
    NET_OPEN,
    NET_ENDED_HERE,     // by End()
    NET_ENDED_THERE,    // the other side said so
    NET_SILENT,         // nothing was heard for too long
    NET_BROKEN          // the other side does not keep to the protocol
};

struct sNetKeys {
    unsigned char host[NET_KEY_SIZE];       // of the host: the guest has the public key, the host itself the secret one
    unsigned char fresh[NET_KEY_SIZE];      // random, secret and used for this connection only
};

struct cNetConnection;
struct cNetConnectionUser {
    virtual void SendPacket(cNetConnection &connection, const unsigned char *packet, int size) = 0;
    // May call Send and End, but must not delete the connection.
    virtual void TakeMessage(cNetConnection &connection, const unsigned char *message, int size, eNetDelivery delivery) = 0;
protected:
    ~cNetConnectionUser() = default;
};

// `now` is a clock in milliseconds that may start again at 0. Each round: TakePacket for every packet that has come, then Update.
struct cNetConnection {
    cNetConnection(cNetConnectionUser &user, unsigned int number, bool isGuest, const sNetKeys &keys, unsigned int silenceLimit, unsigned int now);
    void SetSilenceLimit(unsigned int silenceLimit) { m_silenceLimit = silenceLimit; }

    // Only puts it into the queue. 0 = too long, no room at the moment, or the connection has ended.
    int  Send(const void *message, int size, eNetDelivery delivery);
    bool HasRoom(int size) const;               // for a message that has to arrive
    void TakePacket(const unsigned char *packet, int size, unsigned int now);      // others than its own are ignored
    void Update(unsigned int now);                                                 // sends what is due
    void End();

    eNetState    GetState() const { return m_state; }
    unsigned int GetNumber() const { return m_number; }
    bool         HasKeys() const { return m_hasKeys; }               // the greetings fit; for the host that says nothing about who the guest is
    int          HasAnswered() const { return m_hasAnswered; }       // something came that only the other side can have sealed
    // The packet that says that it has ended, NET_END_SIZE bytes, always the same one. 0 = no keys, so there is none.
    int          GetEndPacket(unsigned char *packet);
    int          IsAllConfirmed() const { return m_oldest == m_next; }
    unsigned int GetRoundTrip() const { return m_roundTrip; }        // milliseconds, smoothed; 0 = not measured yet

private:
    struct sOutgoing {
        unsigned char data[NET_PART_SIZE];
        int           size;
        unsigned char flags;
        bool          confirmed;
        int           timesSent;
        unsigned int  sentAt;
        bool          holdsUp;          // others behind it have come
    };
    struct sIncoming {
        unsigned char data[NET_PART_SIZE];
        int           size;
        unsigned char flags;
        bool          present;
    };

    void TakeOpening(const unsigned char *packet);
    void TakeAnswer(const unsigned char *packet);
    int  OpenPacket(unsigned char *content, const unsigned char *packet, int size);
    void SealPacket(unsigned char *packet, int size, unsigned char kind);
    void TakeConfirmation(unsigned short expected, unsigned int bits, unsigned int now);
    void TakeSurePart(unsigned short sequence, unsigned char flags, const unsigned char *data, int size);
    void TakeLossyPart(unsigned short sequence, const unsigned char *data, int size);
    void DeliverSureParts();
    void MeasureRoundTrip(unsigned int time);
    bool IsDue(const sOutgoing &part, unsigned int now) const;
    int  StartPacket(unsigned char *packet) const;
    void FinishPacket(unsigned char *packet, int size, unsigned int now);

    cNetConnectionUser &m_user;
    unsigned int   m_number;
    unsigned int   m_silenceLimit;      // milliseconds
    const bool     m_isGuest;
    bool           m_hasKeys;
    bool           m_hasGreeted;
    bool           m_hasEndPacket;
    std::optional<cNetHandshake> m_handshake;   // until there are keys
    unsigned char  m_greeting[NET_OPEN_SIZE];   // our open or answer packet; it is repeated as it is
    unsigned char  m_endPacket[NET_END_SIZE];
    cNetCipher     m_sending, m_receiving;
    uint64_t       m_nextCounter;               // of the packets that we send
    uint64_t       m_newestCounter;             // of those that have come
    std::bitset<256> m_seenCounters;            // bit n: the packet n before the newest has come
    eNetState      m_state;
    int            m_hasAnswered;
    unsigned int   m_heardAt;
    unsigned int   m_sentAt;
    bool           m_mustAnswer;

    unsigned int   m_roundTrip;
    unsigned int   m_roundTripChange;
    unsigned int   m_repeatAfter;

    sOutgoing      m_outgoing[NET_QUEUE];       // at sequence % NET_QUEUE
    unsigned short m_oldest;                    // the oldest part that is not confirmed
    unsigned short m_next;                      // the number of the next part

    sIncoming      m_incoming[NET_WINDOW];      // at sequence % NET_WINDOW
    unsigned short m_expected;                  // all parts before this one have come
    unsigned char  m_message[NET_MESSAGE_SIZE]; // put together from its pieces
    int            m_messageSize;
    bool           m_messageStarted;

    unsigned char  m_lossy[NET_PACKET_SIZE * 2];    // parts as they go into a packet
    int            m_lossySize;
    unsigned short m_nextLossy;
    unsigned short m_newestLossy;
    unsigned long long m_seenLossy;             // bit n: the part n before the newest has come
};

#endif // LR2_NETCONNECTION_H
