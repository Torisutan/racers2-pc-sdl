// NetServer.cpp -- include/NetServer.h. Port only.
#include "NetServer.h"
#include <initializer_list>
#include <string.h>

static const unsigned int PERIOD = 30000;
static const unsigned int ASKED_AT_ONCE = 40;           // questions that those behind one address may have at once
static const unsigned int ASKED_EVERY = 100;            // milliseconds until they may ask one more
static const unsigned int RELAY_SPEED = 100;            // bytes per millisecond for one guest, both directions; a race with 8 players needs 18
static const unsigned int RELAY_AT_ONCE = 1000;         // milliseconds: so much may come at once after a pause

static_assert(NET_CHECK_SIZE <= NET_SIGN_IN_SIZE && NET_SIGNED_IN_SIZE <= NET_PROOF_SIZE && NET_COOKIE_ANSWER_SIZE <= NET_ASK_SIZE && NET_FOUND_SIZE <= NET_ASK_SIZE
              && NET_RELAY_SIZE <= NET_ASK_SIZE && NET_COOKIE_ANSWER_SIZE <= NET_GAMES_SIZE,
              "nobody can be made to get more than somebody else has sent");

cNetServer::cNetServer(cNetServerUser &user, const unsigned char *secret, unsigned int relaySpeed, unsigned int now, cNetRooms *rooms)
    : m_user(user), m_rooms(rooms), m_secret(), m_period(1), m_periodAt(now), m_hosts(), m_senders(), m_relays(), m_relaysOpened(0), m_relaySpeed(relaySpeed),
      m_relayBudget{ relaySpeed * RELAY_AT_ONCE, now }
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
    if (!IsNetIPv4(from))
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
    if (header.kind == NET_PACKET_RELAYED) {
        TakeRelayed(from, header.connection, packet, size, now);
        return;
    }
    // The form of these packets is the same in all versions of the game; the answer has the version of the question.
    const bool isSignIn = header.kind == NET_PACKET_SIGN_IN && size == NET_SIGN_IN_SIZE, isProof = header.kind == NET_PACKET_PROOF && size == NET_PROOF_SIZE,
               isAsk = header.kind == NET_PACKET_ASK && size == NET_ASK_SIZE, isAskRelay = header.kind == NET_PACKET_ASK_RELAY && size == NET_ASK_SIZE,
               isGame = header.kind == NET_PACKET_GAME && size == NET_GAME_SIZE, isAskGames = header.kind == NET_PACKET_ASK_GAMES && size == NET_GAMES_SIZE;
    if ((!isSignIn && !isProof && !isAsk && !isAskRelay && !isGame && !isAskGames) || IsTooMuch(from, now))
        return;
    if (isSignIn)
        TakeSignIn(from, header, packet);
    else if (isProof)
        TakeProof(from, header, packet, now);
    else if (isAsk)
        TakeAsk(from, header, packet, now);
    else if (isGame)
        TakeGame(from, header, packet, now);
    else if (isAskGames)
        TakeAskGames(from, header, packet);
    else
        TakeAskRelay(from, header, packet, now);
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
                neighbours += place.isUsed && IsSameNetPlace(place.address, from);
        }
    }
    if (found == 0) {
        if (unused == 0)
            return NET_ANSWER_SERVER_FULL;
        found = unused;
        found->isPublic = false;
        memcpy(found->key, key, sizeof(found->key));
        NetCode(found->code, key);
    }
    sPlace &place = found->places[IsNetIPv4(from) ? 0 : 1];
    if (place.isUsed && !(place.address == from)) {         // the router of the host has given it another port, or it is somewhere else
        for (sRelay &relay : m_relays) {
            if (relay.isUsed && relay.host == place.address)
                relay.host = from;
        }
    }
    if (!place.isUsed && neighbours >= MOST_HOSTS_AT_ONE_PLACE)
        return NET_ANSWER_SERVER_FULL;
    place.isUsed = true;
    place.signedAt = now;
    place.number = header.connection;
    place.protocol = header.protocol;
    place.address = from;
    return NET_ANSWER_YES;
}

// If not, the sender gets one.
bool cNetServer::HasCookie(const sPlatformAddress &from, const sNetHeader &header, const unsigned char *cookie)
{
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
    }
    return isKnown;
}

cNetServer::sHost *cNetServer::FindHost(const unsigned char *code)
{
    for (sHost &host : m_hosts) {
        if ((host.places[0].isUsed || host.places[1].isUsed) && memcmp(host.code, code, sizeof(host.code)) == 0)
            return &host;
    }
    return 0;
}

void cNetServer::TakeAsk(const sPlatformAddress &from, const sNetHeader &header, const unsigned char *packet, unsigned int now)
{
    const unsigned char *code = packet + NET_PACKET_HEADER;
    if (!HasCookie(from, header, code + NET_CODE_SIZE))
        return;
    unsigned char found[NET_FOUND_SIZE] = {};
    const sNetHeader answerHeader = { header.protocol, NET_PACKET_FOUND, header.connection };
    WriteNetHeader(found, answerHeader);
    found[NET_PACKET_HEADER] = NET_ANSWER_UNKNOWN;
    unsigned int ticket;
    if (m_rooms != 0 && header.protocol == NET_PROTOCOL && m_rooms->GetTicket(from, code, now, found + NET_PACKET_HEADER + 1, ticket)) {
        found[NET_PACKET_HEADER] = NET_ANSWER_ROOM;
        WriteNet32(found + NET_PACKET_HEADER + 1 + NET_KEY_SIZE, ticket);
    } else if (const sHost *const host = FindHost(code)) {
        memcpy(found + NET_PACKET_HEADER + 1, host->key, sizeof(host->key));
        const sPlace &place = host->places[IsNetIPv4(from) ? 0 : 1];
        found[NET_PACKET_HEADER] = place.isUsed ? NET_ANSWER_YES : NET_ANSWER_OTHER_NETWORK;
        if (place.isUsed) {
            WriteNetAddress(found + NET_PACKET_HEADER + 1 + NET_KEY_SIZE, place.address);
            unsigned char guest[NET_GUEST_SIZE];
            const sNetHeader guestHeader = { place.protocol, NET_PACKET_GUEST, place.number };
            WriteNetHeader(guest, guestHeader);
            WriteNetAddress(guest + NET_PACKET_HEADER, from);
            m_user.SendPacket(place.address, guest, sizeof(guest));
        }
    }
    m_user.SendPacket(from, found, sizeof(found));
}

// It has no answer. The number is the one of the sign in, which nobody else has seen, so the sender is the host.
void cNetServer::TakeGame(const sPlatformAddress &from, const sNetHeader &header, const unsigned char *packet, unsigned int now)
{
    for (sHost &host : m_hosts) {
        const sPlace &place = host.places[IsNetIPv4(from) ? 0 : 1];
        if (!place.isUsed || !(place.address == from) || place.number != header.connection || place.protocol != header.protocol)
            continue;
        host.isPublic = ReadNetListing(host.game, packet + NET_PACKET_HEADER);
        host.listedAt = now;
        return;
    }
}

// Those that the guest can join come first, as there may be more games than room.
void cNetServer::TakeAskGames(const sPlatformAddress &from, const sNetHeader &header, const unsigned char *packet)
{
    if (!HasCookie(from, header, packet + NET_PACKET_HEADER))
        return;
    const unsigned int dataSum = ReadNet32(packet + NET_PACKET_HEADER + NET_COOKIE_SIZE);
    unsigned char answer[NET_GAMES_SIZE] = {};
    const sNetHeader answerHeader = { header.protocol, NET_PACKET_GAMES, header.connection };
    WriteNetHeader(answer, answerHeader);
    int count = 0;
    for (const bool isForOpen : { true, false }) {
        const auto Add = [&](const unsigned char *code, unsigned char protocol, const sNetListing &game) {
            const bool isOpen = protocol == header.protocol && game.dataSum == dataSum && game.players < game.mostPlayers;
            if (isOpen != isForOpen || count == NET_MOST_LISTED)
                return;
            unsigned char *const at = answer + NET_PACKET_HEADER + 1 + count++ * NET_LISTED_SIZE;
            memcpy(at, code, (size_t)NET_CODE_SIZE);
            at[NET_CODE_SIZE] = protocol;
            WriteNetListing(at + NET_CODE_SIZE + 1, game);
        };
        for (const sHost &host : m_hosts) {
            if (host.isPublic)
                Add(host.code, host.places[host.places[0].isUsed ? 0 : 1].protocol, host.game);
        }
        for (int room = 0; m_rooms != 0 && room < m_rooms->GetCount(); room++) {
            unsigned char code[NET_CODE_SIZE];
            sNetListing game;
            if (m_rooms->GetListing(room, code, game))
                Add(code, NET_PROTOCOL, game);
        }
    }
    answer[NET_PACKET_HEADER] = (unsigned char)count;
    m_user.SendPacket(from, answer, NET_PACKET_HEADER + 1 + count * NET_LISTED_SIZE);
}

// The host may also be one that the guest could never reach by itself, because one has only IPv4 and the other one only IPv6.
void cNetServer::TakeAskRelay(const sPlatformAddress &from, const sNetHeader &header, const unsigned char *packet, unsigned int now)
{
    const unsigned char *code = packet + NET_PACKET_HEADER;
    if (!HasCookie(from, header, code + NET_CODE_SIZE))
        return;
    unsigned char answer[NET_RELAY_SIZE] = {};
    const sNetHeader answerHeader = { header.protocol, NET_PACKET_RELAY, header.connection };
    WriteNetHeader(answer, answerHeader);
    answer[NET_PACKET_HEADER] = NET_ANSWER_UNKNOWN;
    if (const sHost *const host = FindHost(code)) {
        const int own = IsNetIPv4(from) ? 0 : 1;
        const sRelay *const relay = OpenRelay(host->places[host->places[own].isUsed ? own : 1 - own].address, from, header, now);
        answer[NET_PACKET_HEADER] = relay ? NET_ANSWER_YES : NET_ANSWER_SERVER_FULL;
        if (relay)
            WriteNet32(answer + NET_PACKET_HEADER + 1, relay->number);
    }
    m_user.SendPacket(from, answer, sizeof(answer));
}

// Who asks again gets the same one. 0: there is no room for another one.
cNetServer::sRelay *cNetServer::OpenRelay(const sPlatformAddress &host, const sPlatformAddress &guest, const sNetHeader &header, unsigned int now)
{
    if (m_relaySpeed == 0)
        return 0;
    sRelay *unused = 0;
    int neighbours = 0;
    for (sRelay &relay : m_relays) {
        if (!relay.isUsed) {
            unused = &relay;
            continue;
        }
        if (relay.host == host && relay.guest == guest) {
            relay.usedAt = now;
            return &relay;
        }
        neighbours += IsSameNetPlace(relay.guest, guest);
    }
    if (!unused || neighbours >= MOST_RELAYS_AT_ONE_PLACE)
        return 0;
    static const unsigned char NO_KEY[NET_KEY_SIZE] = {};
    bool isNew = false;
    while (!isNew) {
        unsigned char hash[NET_KEY_SIZE];
        MakeSecret(hash, 4, guest, header, ++m_relaysOpened, NO_KEY);
        unused->number = ReadNet32(hash);
        isNew = true;
        for (const sRelay &relay : m_relays)
            isNew = isNew && !(relay.isUsed && relay.number == unused->number);
    }
    unused->isUsed = true;
    unused->host = host;
    unused->guest = guest;
    unused->usedAt = now;
    unused->budget = { RELAY_SPEED * RELAY_AT_ONCE, now };
    return unused;
}

bool cNetServer::Spend(sBudget &budget, unsigned int speed, unsigned int size, unsigned int now)
{
    const unsigned int most = speed * RELAY_AT_ONCE, passed = now - budget.filledAt;
    const unsigned int filled = budget.left + (passed < RELAY_AT_ONCE ? passed : RELAY_AT_ONCE) * speed;
    budget.left = filled < most ? filled : most;
    budget.filledAt = now;
    if (budget.left < size)
        return false;
    budget.left -= size;
    return true;
}

// Both ends have shown that they get what is sent to them, and each packet goes on as it is, to one of them.
void cNetServer::TakeRelayed(const sPlatformAddress &from, unsigned int number, const unsigned char *packet, int size, unsigned int now)
{
    sNetHeader inner;
    if (size > PLATFORM_PACKET_SIZE || !ReadNetHeader(packet + NET_PACKET_HEADER, size - NET_PACKET_HEADER, inner))
        return;
    for (sRelay &relay : m_relays) {
        if (!relay.isUsed || relay.number != number)
            continue;
        const bool isGuest = relay.guest == from;
        if (!isGuest && !(relay.host == from))
            return;
        if (isGuest)
            relay.usedAt = now;
        if (Spend(relay.budget, RELAY_SPEED, (unsigned int)size, now) && Spend(m_relayBudget, m_relaySpeed, (unsigned int)size, now))
            m_user.SendPacket(isGuest ? relay.host : relay.guest, packet, size);
        return;
    }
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
        if (now - host.listedAt > LISTED || (!host.places[0].isUsed && !host.places[1].isUsed))
            host.isPublic = false;
    }
    for (sRelay &relay : m_relays) {
        if (relay.isUsed && now - relay.usedAt > RELAY_REMEMBERED)
            relay.isUsed = false;
    }
}

int cNetServer::GetRelayCount() const
{
    int count = 0;
    for (const sRelay &relay : m_relays)
        count += relay.isUsed;
    return count;
}

int cNetServer::GetPublicCount() const
{
    int count = 0;
    for (const sHost &host : m_hosts)
        count += host.isPublic;
    return count;
}

int cNetServer::GetHostCount() const
{
    int count = 0;
    for (const sHost &host : m_hosts)
        count += host.places[0].isUsed || host.places[1].isUsed;
    return count;
}
