// NetConnection.cpp -- include/NetConnection.h. Port only.
#include "NetConnection.h"
#include <string.h>

static const int CONFIRMATION_SIZE = 6;     // behind the header of a data packet
static const int PART_HEADER = 5;
static const int LOSSY_MEMORY = 64;         // bits of m_seenLossy

static const unsigned char PART_SURE = 1, PART_FIRST = 2, PART_LAST = 4;

static const unsigned int FIRST_REPEAT = 250;       // until the round trip is known
static const unsigned int SHORTEST_REPEAT = 50;
static const unsigned int LONGEST_REPEAT = 1000;
static const unsigned int SIGN_OF_LIFE = 500;
static const int          END_PACKETS = 3;          // one of them should arrive; otherwise the other side notices the silence

static_assert(NET_PACKET_HEADER + CONFIRMATION_SIZE + 2 * (PART_HEADER + NET_PART_SIZE) <= NET_PACKET_SIZE, "two parts fit");
static_assert(0x10000 % NET_QUEUE == 0 && 0x10000 % NET_WINDOW == 0, "the numbers of the parts start again at 0");
static_assert(NET_MESSAGE_SIZE <= NET_WINDOW * NET_PART_SIZE, "a message fits into the window");

// The first byte is the highest one, on every system.
void WriteNet16(unsigned char *to, unsigned int value)
{
    to[0] = (unsigned char)(value >> 8 & 0xff);
    to[1] = (unsigned char)(value & 0xff);
}
void WriteNet32(unsigned char *to, unsigned int value)
{
    WriteNet16(to, value >> 16);
    WriteNet16(to + 2, value & 0xffff);
}
unsigned short ReadNet16(const unsigned char *from) { return (unsigned short)(from[0] << 8 | from[1]); }
unsigned int   ReadNet32(const unsigned char *from) { return (unsigned int)ReadNet16(from) << 16 | ReadNet16(from + 2); }

// How far `to` is behind `from`; 0x8000 and more: it is before it.
static unsigned int Distance(unsigned short from, unsigned short to) { return (unsigned int)(to - from) & 0xffffu; }

void WriteNetHeader(unsigned char *packet, const sNetHeader &header)
{
    packet[0] = 'L';
    packet[1] = 'R';
    packet[2] = header.protocol;
    packet[3] = header.kind;
    WriteNet32(packet + 4, header.connection);
}

int ReadNetHeader(const unsigned char *packet, int size, sNetHeader &header)
{
    if (size < NET_PACKET_HEADER || packet[0] != 'L' || packet[1] != 'R')
        return 0;
    header.protocol = packet[2];
    header.kind = packet[3];
    header.connection = ReadNet32(packet + 4);
    return 1;
}

cNetConnection::cNetConnection(cNetConnectionUser &user, unsigned int number, unsigned int silenceLimit, unsigned int now)
    : m_user(user), m_number(number), m_silenceLimit(silenceLimit), m_state(NET_OPEN), m_hasAnswered(0), m_heardAt(now),
      m_sentAt(now), m_mustAnswer(false), m_roundTrip(0), m_roundTripChange(0), m_repeatAfter(FIRST_REPEAT), m_oldest(0),
      m_next(0), m_expected(0), m_messageSize(0), m_messageStarted(false), m_lossySize(0), m_nextLossy(0),
      m_newestLossy(0xffff), m_seenLossy(0)
{
    memset(m_outgoing, 0, sizeof(m_outgoing));
    memset(m_incoming, 0, sizeof(m_incoming));
    memset(m_message, 0, sizeof(m_message));
    memset(m_lossy, 0, sizeof(m_lossy));
}

static void WritePartHeader(unsigned char *to, unsigned char flags, unsigned short sequence, int size)
{
    to[0] = flags;
    WriteNet16(to + 1, sequence);
    WriteNet16(to + 3, (unsigned int)size);
}

static int CountParts(int size) { return size > 0 ? (size + NET_PART_SIZE - 1) / NET_PART_SIZE : 1; }

bool cNetConnection::HasRoom(int size) const { return (int)Distance(m_oldest, m_next) + CountParts(size) <= NET_QUEUE; }

int cNetConnection::Send(const void *message, int size, eNetDelivery delivery)
{
    const unsigned char *data = (const unsigned char *)message;
    if (m_state != NET_OPEN || size < 0)
        return 0;
    if (delivery == NET_ONCE_AT_MOST) {
        if (size > NET_PART_SIZE || m_lossySize + PART_HEADER + size > (int)sizeof(m_lossy))
            return 0;
        WritePartHeader(m_lossy + m_lossySize, 0, m_nextLossy++, size);
        if (size > 0)
            memcpy(m_lossy + m_lossySize + PART_HEADER, data, (size_t)size);
        m_lossySize += PART_HEADER + size;
        return 1;
    }

    const int parts = CountParts(size);
    if (size > NET_MESSAGE_SIZE || !HasRoom(size))
        return 0;
    for (int i = 0; i < parts; i++) {
        sOutgoing &part = m_outgoing[m_next % NET_QUEUE];
        const int left = size - i * NET_PART_SIZE;
        part.size = left < NET_PART_SIZE ? left : NET_PART_SIZE;
        if (part.size > 0)
            memcpy(part.data, data + i * NET_PART_SIZE, (size_t)part.size);
        part.flags = (unsigned char)(PART_SURE | (i == 0 ? PART_FIRST : 0) | (i == parts - 1 ? PART_LAST : 0));
        part.confirmed = false;
        part.timesSent = 0;
        part.holdsUp = false;
        m_next++;
    }
    return 1;
}

void cNetConnection::MeasureRoundTrip(unsigned int time)
{
    // Smoothed as in TCP (RFC 6298).
    if (m_roundTrip == 0) {
        m_roundTrip = time > 0 ? time : 1;
        m_roundTripChange = time / 2;
    } else {
        const unsigned int difference = time > m_roundTrip ? time - m_roundTrip : m_roundTrip - time;
        m_roundTripChange = (3 * m_roundTripChange + difference + 2) / 4;
        m_roundTrip = (7 * m_roundTrip + time + 4) / 8;
        if (m_roundTrip == 0)
            m_roundTrip = 1;
    }
    m_repeatAfter = m_roundTrip + 4 * m_roundTripChange;
    if (m_repeatAfter < SHORTEST_REPEAT)
        m_repeatAfter = SHORTEST_REPEAT;
    if (m_repeatAfter > LONGEST_REPEAT)
        m_repeatAfter = LONGEST_REPEAT;
}

void cNetConnection::TakeConfirmation(unsigned short expected, unsigned int bits, unsigned int now)
{
    const unsigned int before = Distance(m_oldest, expected);
    const unsigned int waiting = Distance(m_oldest, m_next);
    if (before > waiting)
        return;     // an old packet that came late
    for (unsigned int i = 0; i < waiting; i++) {
        const bool confirmed = i < before || (i > before && i - before <= 32 && (bits >> (i - before - 1) & 1) != 0);
        sOutgoing &part = m_outgoing[(m_oldest + i) % NET_QUEUE];
        if (!confirmed || part.confirmed || part.timesSent == 0)
            continue;
        part.confirmed = true;
        if (part.timesSent == 1)        // otherwise it is not known which of them was answered
            MeasureRoundTrip(now - part.sentAt);
        for (unsigned int j = 0; j < i; j++)
            m_outgoing[(m_oldest + j) % NET_QUEUE].holdsUp = true;
    }
    while (m_oldest != m_next && m_outgoing[m_oldest % NET_QUEUE].confirmed)
        m_oldest++;
}

void cNetConnection::DeliverSureParts()
{
    while (m_state == NET_OPEN) {
        sIncoming &part = m_incoming[m_expected % NET_WINDOW];
        if (!part.present)
            return;
        const bool first = (part.flags & PART_FIRST) != 0, last = (part.flags & PART_LAST) != 0;
        if (first == m_messageStarted || (first ? 0 : m_messageSize) + part.size > NET_MESSAGE_SIZE) {
            m_state = NET_BROKEN;
            return;
        }
        if (first)
            m_messageSize = 0;
        memcpy(m_message + m_messageSize, part.data, (size_t)part.size);
        m_messageSize += part.size;
        m_messageStarted = !last;
        part.present = false;
        m_expected++;
        if (last)
            m_user.TakeMessage(*this, m_message, m_messageSize, NET_SURELY);
    }
}

void cNetConnection::TakeSurePart(unsigned short sequence, unsigned char flags, const unsigned char *data, int size)
{
    m_mustAnswer = true;        // also if it has come before: then the confirmation was lost
    if (Distance(m_expected, sequence) >= (unsigned int)NET_WINDOW)
        return;
    sIncoming &part = m_incoming[sequence % NET_WINDOW];
    if (part.present)
        return;
    memcpy(part.data, data, (size_t)size);
    part.size = size;
    part.flags = flags;
    part.present = true;
}

void cNetConnection::TakeLossyPart(unsigned short sequence, const unsigned char *data, int size)
{
    const unsigned int newer = Distance(m_newestLossy, sequence);
    if (newer != 0 && newer < 0x8000u) {
        m_seenLossy = newer < (unsigned int)LOSSY_MEMORY ? m_seenLossy << newer | 1 : 1;
        m_newestLossy = sequence;
    } else {
        const unsigned int older = Distance(sequence, m_newestLossy);
        if (older >= (unsigned int)LOSSY_MEMORY || (m_seenLossy >> older & 1) != 0)
            return;
        m_seenLossy |= 1ull << older;
    }
    m_user.TakeMessage(*this, data, size, NET_ONCE_AT_MOST);
}

// The parts of a packet are only taken if all of them are in order.
static bool AreParts(const unsigned char *packet, int size)
{
    int at = NET_PACKET_HEADER + CONFIRMATION_SIZE;
    if (at > size)
        return false;
    while (at < size) {
        if (size - at < PART_HEADER)
            return false;
        const int length = ReadNet16(packet + at + 3);
        const unsigned char flags = packet[at];
        if (length > NET_PART_SIZE || length > size - at - PART_HEADER || (flags & ~(PART_SURE | PART_FIRST | PART_LAST)) != 0
            || (flags != 0 && (flags & PART_SURE) == 0))
            return false;
        at += PART_HEADER + length;
    }
    return true;
}

void cNetConnection::TakePacket(const unsigned char *packet, int size, unsigned int now)
{
    sNetHeader header;
    if (m_state != NET_OPEN || size > NET_PACKET_SIZE || !ReadNetHeader(packet, size, header) || header.protocol != NET_PROTOCOL
        || header.connection != m_number)
        return;
    if (header.kind == NET_PACKET_END) {
        m_state = NET_ENDED_THERE;
        return;
    }
    if (header.kind != NET_PACKET_DATA || !AreParts(packet, size))
        return;
    m_heardAt = now;
    m_hasAnswered = 1;
    TakeConfirmation(ReadNet16(packet + NET_PACKET_HEADER), ReadNet32(packet + NET_PACKET_HEADER + 2), now);
    for (int at = NET_PACKET_HEADER + CONFIRMATION_SIZE; at < size && m_state == NET_OPEN;) {
        const unsigned char flags = packet[at];
        const unsigned short sequence = ReadNet16(packet + at + 1);
        const int length = ReadNet16(packet + at + 3);
        at += PART_HEADER;
        if ((flags & PART_SURE) != 0) {
            TakeSurePart(sequence, flags, packet + at, length);
            DeliverSureParts();
        } else {
            TakeLossyPart(sequence, packet + at, length);
        }
        at += length;
    }
}

bool cNetConnection::IsDue(const sOutgoing &part, unsigned int now) const
{
    if (part.confirmed)
        return false;
    if (part.timesSent == 0)
        return true;
    unsigned int wait = m_repeatAfter;
    if (part.holdsUp) {             // the network works, and the other side cannot go on without this one
        wait = m_roundTrip + m_roundTripChange;
        if (wait < SHORTEST_REPEAT)
            wait = SHORTEST_REPEAT;
    } else if (part.timesSent > 1) {
        wait = 2 * m_repeatAfter;   // perhaps the network is only slower now
    }
    return now - part.sentAt >= (wait < LONGEST_REPEAT ? wait : LONGEST_REPEAT);
}

int cNetConnection::StartPacket(unsigned char *packet) const
{
    const sNetHeader header = { NET_PROTOCOL, NET_PACKET_DATA, m_number };
    unsigned int bits = 0;
    for (int i = 1; i < NET_WINDOW; i++) {
        if (m_incoming[(m_expected + i) % NET_WINDOW].present)
            bits |= 1u << (i - 1);
    }
    WriteNetHeader(packet, header);
    WriteNet16(packet + NET_PACKET_HEADER, m_expected);
    WriteNet32(packet + NET_PACKET_HEADER + 2, bits);
    return NET_PACKET_HEADER + CONFIRMATION_SIZE;
}

void cNetConnection::FinishPacket(const unsigned char *packet, int size, unsigned int now)
{
    m_mustAnswer = false;
    m_sentAt = now;
    m_user.SendPacket(*this, packet, size);
}

void cNetConnection::Update(unsigned int now)
{
    if (m_state != NET_OPEN)
        return;
    if (now - m_heardAt > m_silenceLimit) {
        m_state = NET_SILENT;
        return;
    }
    unsigned char packet[NET_PACKET_SIZE];
    const int empty = StartPacket(packet);
    int size = empty;

    // Those that may get lost first: they are the urgent ones.
    for (int at = 0; at < m_lossySize;) {
        const int length = PART_HEADER + ReadNet16(m_lossy + at + 3);
        if (size + length > NET_PACKET_SIZE) {
            FinishPacket(packet, size, now);
            size = empty;
        }
        memcpy(packet + size, m_lossy + at, (size_t)length);
        size += length;
        at += length;
    }
    m_lossySize = 0;

    for (unsigned int i = 0; i < Distance(m_oldest, m_next) && i < (unsigned int)NET_WINDOW; i++) {
        const unsigned short sequence = (unsigned short)(m_oldest + i);
        sOutgoing &part = m_outgoing[sequence % NET_QUEUE];
        if (!IsDue(part, now))
            continue;
        if (size + PART_HEADER + part.size > NET_PACKET_SIZE) {
            FinishPacket(packet, size, now);
            size = empty;
        }
        WritePartHeader(packet + size, part.flags, sequence, part.size);
        memcpy(packet + size + PART_HEADER, part.data, (size_t)part.size);
        size += PART_HEADER + part.size;
        part.sentAt = now;
        part.timesSent++;
    }
    if (size > empty || m_mustAnswer || now - m_sentAt >= SIGN_OF_LIFE)
        FinishPacket(packet, size, now);
}

void cNetConnection::End()
{
    if (m_state != NET_OPEN)
        return;
    m_state = NET_ENDED_HERE;
    unsigned char packet[NET_PACKET_HEADER];
    const sNetHeader header = { NET_PROTOCOL, NET_PACKET_END, m_number };
    WriteNetHeader(packet, header);
    for (int i = 0; i < END_PACKETS; i++)
        m_user.SendPacket(*this, packet, NET_PACKET_HEADER);
}
