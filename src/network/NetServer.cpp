// NetServer.cpp -- include/NetServer.h. Port only.
#include "NetServer.h"
#include <string.h>

static const unsigned int PERIOD = 30000;
static const unsigned int ASKED_AT_ONCE = 40;           // questions that those behind one address may have at once
static const unsigned int ASKED_EVERY = 100;            // milliseconds until they may ask one more

static_assert(NET_CHECK_SIZE <= NET_SIGN_IN_SIZE && NET_SIGNED_IN_SIZE <= NET_PROOF_SIZE && NET_COOKIE_ANSWER_SIZE <= NET_ASK_SIZE && NET_FOUND_SIZE <= NET_ASK_SIZE,
              "nobody can be made to get more than somebody else has sent");

void NetCode(unsigned char *code, const unsigned char *publicKey)
{
    unsigned char hash[NET_KEY_SIZE];
    static const unsigned char NAME[] = { 'L', 'R', '2', ' ', 'h', 'o', 's', 't' };
    NetKeyedHash(hash, NAME, sizeof(NAME), publicKey, NET_KEY_SIZE);
    memcpy(code, hash, (size_t)NET_CODE_SIZE);
}

void WriteNetAddress(unsigned char *to, const sPlatformAddress &address)
{
    for (int i = 0; i < 4; i++)
        WriteNet32(to + 4 * i, address.host[i]);
    WriteNet16(to + 16, address.port);
}

sPlatformAddress ReadNetAddress(const unsigned char *from)
{
    sPlatformAddress address = { { 0, 0, 0, 0 }, 0, 0 };
    for (int i = 0; i < 4; i++)
        address.host[i] = ReadNet32(from + 4 * i);
    address.port = ReadNet16(from + 16);
    return address;
}

static bool IsIPv4(const sPlatformAddress &address) { return address.host[0] == 0 && address.host[1] == 0 && address.host[2] == 0xffff; }

// A house has one IPv4 address, or at least one IPv6 network of 64 bits, in which it can choose the rest.
static bool IsSamePlace(const sPlatformAddress &a, const sPlatformAddress &b)
{
    if (IsIPv4(a) || IsIPv4(b))
        return IsIPv4(a) && IsIPv4(b) && a.host[3] == b.host[3];
    return a.host[0] == b.host[0] && a.host[1] == b.host[1];
}

cNetServer::cNetServer(cNetServerUser &user, const unsigned char *secret, unsigned int now)
    : m_user(user), m_secret(), m_period(1), m_periodAt(now), m_hosts(), m_senders()
{
    memcpy(m_secret, secret, sizeof(m_secret));
    for (sSender &sender : m_senders)
        sender.askedAt = now;
}

void cNetServer::MakeSecret(unsigned char *hash, unsigned char purpose, const sPlatformAddress &from, const sNetHeader &header, unsigned int period,
                            const unsigned char *key) const
{
    unsigned char data[1 + NET_ADDRESS_SIZE + 4 + 1 + 4 + 4 + NET_KEY_SIZE] = { purpose };
    WriteNetAddress(data + 1, from);
    unsigned char *at = data + 1 + NET_ADDRESS_SIZE;
    WriteNet32(at, from.network);
    at[4] = header.protocol;
    WriteNet32(at + 5, header.connection);
    WriteNet32(at + 9, period);
    memcpy(at + 13, key, (size_t)NET_KEY_SIZE);
    NetKeyedHash(hash, m_secret, sizeof(m_secret), data, sizeof(data));
}

// Made from what is in the question, so that nothing has to be kept for somebody who may never answer.
void cNetServer::MakeFreshKey(unsigned char *freshKey, const sPlatformAddress &from, const sNetHeader &header, const unsigned char *key, unsigned int period) const
{
    MakeSecret(freshKey, 1, from, header, period, key);
}

void cNetServer::MakeCookie(unsigned char *cookie, const sPlatformAddress &from, const sNetHeader &header, unsigned int period) const
{
    static const unsigned char NO_KEY[NET_KEY_SIZE] = {};
    unsigned char hash[NET_KEY_SIZE];
    MakeSecret(hash, 2, from, header, period, NO_KEY);
    memcpy(cookie, hash, (size_t)NET_COOKIE_SIZE);
}

// The addresses share the places of the table, so somebody may now and then have to wait for others. It is not worth more: who asks again gets the answer.
bool cNetServer::IsTooMuch(const sPlatformAddress &from, unsigned int now)
{
    sPlatformAddress place = from;
    if (!IsIPv4(from))
        place.host[2] = place.host[3] = 0;
    place.port = 0;
    place.network = 0;
    const sNetHeader header = { 0, 0, 0 };
    unsigned char hash[NET_KEY_SIZE];
    static const unsigned char NO_KEY[NET_KEY_SIZE] = {};
    MakeSecret(hash, 3, place, header, 0, NO_KEY);
    sSender &sender = m_senders[ReadNet32(hash) % (unsigned int)SENDERS];
    const unsigned int again = (now - sender.askedAt) / ASKED_EVERY;
    sender.askedAt += again * ASKED_EVERY;
    sender.used = again < sender.used ? sender.used - again : 0;
    if (sender.used >= ASKED_AT_ONCE)
        return true;
    sender.used++;
    return false;
}

void cNetServer::TakePacket(const sPlatformAddress &from, const unsigned char *packet, int size, unsigned int now)
{
    sNetHeader header;
    if (!ReadNetHeader(packet, size, header))
        return;
    // The form of these packets is the same in all versions of the game; the answer has the version of the question.
    const bool isSignIn = header.kind == NET_PACKET_SIGN_IN && size == NET_SIGN_IN_SIZE, isProof = header.kind == NET_PACKET_PROOF && size == NET_PROOF_SIZE,
               isAsk = header.kind == NET_PACKET_ASK && size == NET_ASK_SIZE;
    if ((!isSignIn && !isProof && !isAsk) || IsTooMuch(from, now))
        return;
    if (isSignIn)
        TakeSignIn(from, header, packet);
    else if (isProof)
        TakeProof(from, header, packet, now);
    else
        TakeAsk(from, header, packet);
}

// The server begins a handshake as if it wanted to join the game: only who has the secret key can answer.
void cNetServer::TakeSignIn(const sPlatformAddress &from, const sNetHeader &header, const unsigned char *packet)
{
    const unsigned char *key = packet + NET_PACKET_HEADER;
    unsigned char check[NET_CHECK_SIZE], freshKey[NET_KEY_SIZE];
    const sNetHeader answer = { header.protocol, NET_PACKET_CHECK, header.connection };
    WriteNetHeader(check, answer);
    MakeFreshKey(freshKey, from, header, key, m_period);
    cNetHandshake handshake(true, check, NET_PACKET_HEADER, key, freshKey);
    if (handshake.Write(check + NET_PACKET_HEADER, 0, 0))
        m_user.SendPacket(from, check, sizeof(check));
}

void cNetServer::TakeProof(const sPlatformAddress &from, const sNetHeader &header, const unsigned char *packet, unsigned int now)
{
    const unsigned char *key = packet + NET_PACKET_HEADER;
    bool isProven = false;
    for (unsigned int age = 0; age < 2 && !isProven; age++) {
        unsigned char check[NET_CHECK_SIZE], freshKey[NET_KEY_SIZE], nothing[1];
        const sNetHeader answer = { header.protocol, NET_PACKET_CHECK, header.connection };
        WriteNetHeader(check, answer);
        MakeFreshKey(freshKey, from, header, key, m_period - age);
        cNetHandshake handshake(true, check, NET_PACKET_HEADER, key, freshKey);
        isProven = handshake.Write(check + NET_PACKET_HEADER, 0, 0) && handshake.Read(nothing, key + NET_KEY_SIZE, NET_HANDSHAKE_SIZE);
    }
    if (!isProven)
        return;
    unsigned char signedIn[NET_SIGNED_IN_SIZE];
    const sNetHeader answer = { header.protocol, NET_PACKET_SIGNED_IN, header.connection };
    WriteNetHeader(signedIn, answer);
    signedIn[NET_PACKET_HEADER] = Remember(from, header, key, now);
    WriteNetAddress(signedIn + NET_PACKET_HEADER + 1, from);
    m_user.SendPacket(from, signedIn, sizeof(signedIn));
}

eNetAnswer cNetServer::Remember(const sPlatformAddress &from, const sNetHeader &header, const unsigned char *key, unsigned int now)
{
    sHost *found = 0, *unused = 0;
    int neighbours = 0;
    for (sHost &host : m_hosts) {
        const bool isUsed = host.places[0].isUsed || host.places[1].isUsed;
        if (!isUsed) {
            if (unused == 0)
                unused = &host;
        } else if (memcmp(host.key, key, sizeof(host.key)) == 0) {
            found = &host;
        } else {
            for (const sPlace &place : host.places)
                neighbours += place.isUsed && IsSamePlace(place.address, from);
        }
    }
    if (found == 0) {
        if (unused == 0)
            return NET_ANSWER_SERVER_FULL;
        found = unused;
        memcpy(found->key, key, sizeof(found->key));
        NetCode(found->code, key);
    }
    sPlace &place = found->places[IsIPv4(from) ? 0 : 1];
    if (!place.isUsed && neighbours >= MOST_HOSTS_AT_ONE_PLACE)
        return NET_ANSWER_SERVER_FULL;
    place.isUsed = true;
    place.signedAt = now;
    place.number = header.connection;
    place.protocol = header.protocol;
    place.address = from;
    return NET_ANSWER_YES;
}

void cNetServer::TakeAsk(const sPlatformAddress &from, const sNetHeader &header, const unsigned char *packet)
{
    const unsigned char *code = packet + NET_PACKET_HEADER, *cookie = code + NET_CODE_SIZE;
    bool isKnown = false;
    for (unsigned int age = 0; age < 2 && !isKnown; age++) {
        unsigned char expected[NET_COOKIE_SIZE];
        MakeCookie(expected, from, header, m_period - age);
        isKnown = NetIsSame16(expected, cookie);
    }
    if (!isKnown) {
        unsigned char answer[NET_COOKIE_ANSWER_SIZE];
        const sNetHeader answerHeader = { header.protocol, NET_PACKET_COOKIE, header.connection };
        WriteNetHeader(answer, answerHeader);
        MakeCookie(answer + NET_PACKET_HEADER, from, header, m_period);
        m_user.SendPacket(from, answer, sizeof(answer));
        return;
    }
    unsigned char found[NET_FOUND_SIZE] = {};
    const sNetHeader answerHeader = { header.protocol, NET_PACKET_FOUND, header.connection };
    WriteNetHeader(found, answerHeader);
    found[NET_PACKET_HEADER] = NET_ANSWER_UNKNOWN;
    for (const sHost &host : m_hosts) {
        if ((!host.places[0].isUsed && !host.places[1].isUsed) || memcmp(host.code, code, sizeof(host.code)) != 0)
            continue;
        memcpy(found + NET_PACKET_HEADER + 1, host.key, sizeof(host.key));
        const sPlace &place = host.places[IsIPv4(from) ? 0 : 1];
        if (!place.isUsed) {
            found[NET_PACKET_HEADER] = NET_ANSWER_OTHER_NETWORK;
            break;
        }
        found[NET_PACKET_HEADER] = NET_ANSWER_YES;
        WriteNetAddress(found + NET_PACKET_HEADER + 1 + NET_KEY_SIZE, place.address);
        unsigned char guest[NET_GUEST_SIZE];
        const sNetHeader guestHeader = { place.protocol, NET_PACKET_GUEST, place.number };
        WriteNetHeader(guest, guestHeader);
        WriteNetAddress(guest + NET_PACKET_HEADER, from);
        m_user.SendPacket(place.address, guest, sizeof(guest));
        break;
    }
    m_user.SendPacket(from, found, sizeof(found));
}

void cNetServer::Update(unsigned int now)
{
    if (now - m_periodAt >= PERIOD) {
        m_period += now - m_periodAt >= 2 * PERIOD ? 2 : 1;
        m_periodAt = now;
    }
    for (sHost &host : m_hosts) {
        for (sPlace &place : host.places) {
            if (place.isUsed && now - place.signedAt > REMEMBERED)
                place.isUsed = false;
        }
    }
}

int cNetServer::GetHostCount() const
{
    int count = 0;
    for (const sHost &host : m_hosts)
        count += host.places[0].isUsed || host.places[1].isUsed;
    return count;
}
