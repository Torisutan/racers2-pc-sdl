// NetIntroduction.cpp -- include/NetIntroduction.h. Port only.
#include "NetIntroduction.h"
#include <string.h>

static const unsigned int AGAIN = 1000;                 // the server has not answered
static const unsigned int SIGN_IN_AGAIN = 20000;        // before it forgets the host
static const unsigned int UNKNOWN_AGAIN = 3000;         // the friend may not have opened the game yet
static const unsigned int FOUND_AGAIN = 3000;           // until the guest has joined; the host says hello once more each time, as some may have got lost
static const unsigned int SERVER_SILENT = 60000;        // by then it has forgotten the host
static const unsigned int RELAY_AFTER = 4000;           // so long the guest tries to get there without one
static const unsigned int OFFER_AGAIN = 5000;
static const unsigned int LIST_AGAIN = 3000;
static const int          HELLOS = 10;

// The addresses of relayed players: 100::/64, which no computer has (RFC 6666), with the number of the relay; the port tells the server.
static const unsigned int RELAYED = 0x01000000;
static const unsigned int HELLO_AGAIN = 200;

cNetIntroduction::cNetIntroduction(cNetIntroductionUser &user)
    : m_user(user), m_kind(NOTHING), m_secretKey(), m_hostKey(), m_code(), m_lines(), m_servers(), m_hasServer(), m_isReached(false),
      m_guests(), m_nextGuest(0), m_isOffered(false), m_isOfferNew(false), m_offered(), m_dataSum(0), m_listed(), m_listedCount(0) {}

void cNetIntroduction::Stop()
{
    Offer(0);
    m_isOfferNew = false;
    m_listedCount = 0;
    m_kind = NOTHING;
    for (sLine &line : m_lines)
        line = {};
    for (sGuest &guest : m_guests)
        guest = {};
    memset(m_secretKey, 0, sizeof(m_secretKey));
}

// If the last packet gets lost, the server finds out after some seconds that the game is no longer there.
void cNetIntroduction::Offer(const sNetListing *game)
{
    if (game == 0) {
        for (sLine &line : m_lines) {
            if (m_isOffered && line.isUsed && line.state == NET_INTRODUCTION_DONE)
                SendGame(line, {}, line.offeredAt);
        }
        m_isOffered = false;
        return;
    }
    if (m_isOffered && m_offered.dataSum == game->dataSum && m_offered.players == game->players && m_offered.mostPlayers == game->mostPlayers
        && memcmp(m_offered.name, game->name, sizeof(m_offered.name)) == 0)
        return;
    m_isOffered = m_isOfferNew = true;
    m_offered = *game;
}

void cNetIntroduction::SendGame(sLine &line, const sNetListing &game, unsigned int now)
{
    unsigned char packet[NET_GAME_SIZE];
    const sNetHeader header = { NET_PROTOCOL, NET_PACKET_GAME, line.number };
    WriteNetHeader(packet, header);
    WriteNetListing(packet + NET_PACKET_HEADER, game);
    m_user.SendPacket(line.server, packet, sizeof(packet));
    line.offeredAt = now;
}

void cNetIntroduction::Start(eKind kind, const sPlatformAddress *servers, int count)
{
    Stop();
    m_kind = kind;
    m_isReached = false;
    m_hasServer[0] = m_hasServer[1] = false;
    for (int i = 0; i < count; i++) {
        sLine &line = m_lines[IsNetIPv4(servers[i]) ? 0 : 1];
        if (line.isUsed)
            continue;
        unsigned char number[4];
        m_user.GetRandomBytes(number, sizeof(number));
        line.isUsed = true;
        line.server = servers[i];
        m_servers[&line - m_lines] = servers[i];
        m_hasServer[&line - m_lines] = true;
        line.number = ReadNet32(number);
        line.state = NET_INTRODUCTION_WAITING;
    }
}

void cNetIntroduction::StartHosting(const sPlatformAddress *servers, int count, const unsigned char *secretKey, unsigned int now)
{
    Start(HOSTING, servers, count);
    memcpy(m_secretKey, secretKey, sizeof(m_secretKey));
    NetPublicKey(m_hostKey, m_secretKey);
    for (sLine &line : m_lines) {
        if (line.isUsed)
            Ask(line, now);
    }
}

void cNetIntroduction::StartAsking(const sPlatformAddress *servers, int count, const unsigned char *code, unsigned int now)
{
    Start(ASKING, servers, count);
    memcpy(m_code, code, sizeof(m_code));
    for (sLine &line : m_lines) {
        if (line.isUsed)
            Ask(line, now);
    }
}

void cNetIntroduction::StartListing(const sPlatformAddress *servers, int count, unsigned int dataSum, unsigned int now)
{
    Start(LISTING, servers, count);
    m_dataSum = dataSum;
    for (sLine &line : m_lines) {
        if (line.isUsed)
            Ask(line, now);
    }
}

// Begins again from the start each time, because the server does not remember what has been said.
void cNetIntroduction::Ask(sLine &line, unsigned int now)
{
    line.askedAt = now;
    line.wait = AGAIN;
    unsigned char packet[NET_SIGN_IN_SIZE > NET_ASK_SIZE ? NET_SIGN_IN_SIZE : NET_ASK_SIZE] = {};
    if (m_kind == HOSTING) {
        const sNetHeader header = { NET_PROTOCOL, NET_PACKET_SIGN_IN, line.number };
        WriteNetHeader(packet, header);
        memcpy(packet + NET_PACKET_HEADER, m_hostKey, sizeof(m_hostKey));
        m_user.SendPacket(line.server, packet, NET_SIGN_IN_SIZE);
    } else if (m_kind == LISTING) {
        unsigned char question[NET_GAMES_SIZE] = {};
        const sNetHeader header = { NET_PROTOCOL, NET_PACKET_ASK_GAMES, line.number };
        WriteNetHeader(question, header);
        memcpy(question + NET_PACKET_HEADER, line.cookie, sizeof(line.cookie));
        WriteNet32(question + NET_PACKET_HEADER + NET_COOKIE_SIZE, m_dataSum);
        m_user.SendPacket(line.server, question, sizeof(question));
    } else {
        const sNetHeader header = { NET_PROTOCOL, NET_PACKET_ASK, line.number };
        WriteNetHeader(packet, header);
        memcpy(packet + NET_PACKET_HEADER, m_code, sizeof(m_code));
        memcpy(packet + NET_PACKET_HEADER + NET_CODE_SIZE, line.cookie, sizeof(line.cookie));
        m_user.SendPacket(line.server, packet, NET_ASK_SIZE);
        if (line.isRelayNeeded && !m_isReached)
            AskRelay(line);
    }
}

void cNetIntroduction::AskRelay(const sLine &line)
{
    unsigned char packet[NET_ASK_SIZE] = {};
    const sNetHeader header = { NET_PROTOCOL, NET_PACKET_ASK_RELAY, line.number };
    WriteNetHeader(packet, header);
    memcpy(packet + NET_PACKET_HEADER, m_code, sizeof(m_code));
    memcpy(packet + NET_PACKET_HEADER + NET_CODE_SIZE, line.cookie, sizeof(line.cookie));
    m_user.SendPacket(line.server, packet, sizeof(packet));
}

void cNetIntroduction::Prove(const sLine &line, const unsigned char *check)
{
    unsigned char packet[NET_PROOF_SIZE], fresh[NET_KEY_SIZE], nothing[1];
    m_user.GetRandomBytes(fresh, sizeof(fresh));
    const sNetHeader header = { NET_PROTOCOL, NET_PACKET_PROOF, line.number };
    WriteNetHeader(packet, header);
    memcpy(packet + NET_PACKET_HEADER, m_hostKey, sizeof(m_hostKey));
    cNetHandshake handshake(false, check, NET_PACKET_HEADER, m_secretKey, fresh);
    if (handshake.Read(nothing, check + NET_PACKET_HEADER, NET_HANDSHAKE_SIZE) && handshake.Write(packet + NET_PACKET_HEADER + NET_KEY_SIZE, 0, 0))
        m_user.SendPacket(line.server, packet, sizeof(packet));
}

void cNetIntroduction::TakeFound(sLine &line, const unsigned char *packet, unsigned int now)
{
    const unsigned char answer = packet[NET_PACKET_HEADER], *key = packet + NET_PACKET_HEADER + 1;
    static const unsigned char ANY[NET_CODE_SIZE] = {};
    if (answer == NET_ANSWER_ROOM) {
        unsigned char code[NET_CODE_SIZE];
        NetCode(code, key);
        if (memcmp(code, m_code, sizeof(code)) != 0 && memcmp(m_code, ANY, sizeof(ANY)) != 0)
            return;
        memcpy(m_hostKey, key, sizeof(m_hostKey));
        for (sLine &other : m_lines)
            other.ticket = 0;           // the key is of this one
        line.ticket = ReadNet32(key + NET_KEY_SIZE);
        line.wait = FOUND_AGAIN;
        line.state = NET_INTRODUCTION_DONE;
        return;
    }
    if (answer != NET_ANSWER_YES) {
        line.isFound = false;
        line.wait = UNKNOWN_AGAIN;
        line.state = answer == NET_ANSWER_OTHER_NETWORK ? NET_INTRODUCTION_OTHER_NETWORK : NET_INTRODUCTION_UNKNOWN;
        if (answer != NET_ANSWER_OTHER_NETWORK) {
            line.isHostKnown = line.isRelayNeeded = line.hasRelay = false;
            return;
        }
    }
    unsigned char code[NET_CODE_SIZE];
    NetCode(code, key);
    if (memcmp(code, m_code, sizeof(code)) != 0)
        return;         // whoever answers here, it is not the host that was asked for
    memcpy(m_hostKey, key, sizeof(m_hostKey));
    if (answer != NET_ANSWER_YES) {
        line.isHostKnown = true;
        if (!line.isRelayNeeded && !m_isReached)
            AskRelay(line);         // there is nothing else to try
        line.isRelayNeeded = true;
        return;
    }
    const sPlatformAddress host = ReadNetAddress(key + NET_KEY_SIZE);
    if (!line.isFound || !(line.host == host))
        line.otherPort = 0;
    line.host = host;
    line.isFound = true;
    if (!line.isHostKnown)
        line.knownAt = now;
    line.isHostKnown = true;
    line.wait = FOUND_AGAIN;
    line.state = NET_INTRODUCTION_DONE;
}

void cNetIntroduction::TakeGames(sLine &line, const unsigned char *packet, int size)
{
    const int count = packet[NET_PACKET_HEADER];
    if (count > NET_MOST_LISTED || size != NET_PACKET_HEADER + 1 + count * NET_LISTED_SIZE)
        return;
    line.listedCount = 0;
    for (int i = 0; i < count; i++) {
        const unsigned char *const at = packet + NET_PACKET_HEADER + 1 + i * NET_LISTED_SIZE;
        sNetListed &listed = line.listed[line.listedCount];
        memcpy(listed.code, at, sizeof(listed.code));
        listed.protocol = at[NET_CODE_SIZE];
        line.listedCount += ReadNetListing(listed.game, at + NET_CODE_SIZE + 1);
    }
    line.state = NET_INTRODUCTION_DONE;
    line.wait = LIST_AGAIN;
    m_listedCount = 0;
    for (const sLine &from : m_lines) {
        for (int i = 0; i < from.listedCount; i++) {
            int known = 0;
            while (known < m_listedCount && memcmp(m_listed[known].code, from.listed[i].code, NET_CODE_SIZE) != 0)
                known++;
            if (known == m_listedCount)
                m_listed[m_listedCount++] = from.listed[i];
        }
    }
}

bool cNetIntroduction::TakePacket(const sPlatformAddress &from, const unsigned char *packet, int size, unsigned int now)
{
    sNetHeader header;
    if (!ReadNetHeader(packet, size, header) || header.kind < NET_PACKET_SIGN_IN || header.kind > NET_PACKET_GAMES)
        return false;
    if (header.kind == NET_PACKET_HELLO) {
        // Some routers use another port than the one the server has seen. It is worth a try; the session finds out whether it is the host.
        for (sLine &line : m_lines) {
            sPlatformAddress host = line.host;
            host.port = from.port;
            if (m_kind == ASKING && line.isFound && host == from)
                line.otherPort = from.port == line.host.port ? (unsigned short)0 : from.port;
        }
        return true;
    }
    for (sLine &line : m_lines) {
        if (!line.isUsed || !(line.server == from) || line.number != header.connection || header.protocol != NET_PROTOCOL)
            continue;
        if (m_kind == HOSTING) {
            if (header.kind == NET_PACKET_CHECK && size == NET_CHECK_SIZE) {
                Prove(line, packet);
            } else if (header.kind == NET_PACKET_SIGNED_IN && size == NET_SIGNED_IN_SIZE) {
                line.state = packet[NET_PACKET_HEADER] == NET_ANSWER_YES ? NET_INTRODUCTION_DONE : NET_INTRODUCTION_FULL;
                line.wait = SIGN_IN_AGAIN;
                line.answeredAt = now;
                if (m_isOffered && line.state == NET_INTRODUCTION_DONE)
                    SendGame(line, m_offered, now);
            } else if (header.kind == NET_PACKET_GUEST && size == NET_GUEST_SIZE) {
                AddGuest(ReadNetAddress(packet + NET_PACKET_HEADER), now);
            }
        } else if (header.kind == NET_PACKET_COOKIE && size == NET_COOKIE_ANSWER_SIZE) {
            if (memcmp(line.cookie, packet + NET_PACKET_HEADER, sizeof(line.cookie)) == 0)
                break;          // the packet has come twice
            memcpy(line.cookie, packet + NET_PACKET_HEADER, sizeof(line.cookie));
            Ask(line, now);
        } else if (m_kind == LISTING) {
            if (header.kind == NET_PACKET_GAMES && size > NET_PACKET_HEADER) {
                TakeGames(line, packet, size);
                line.answeredAt = now;
            }
        } else if (header.kind == NET_PACKET_FOUND && size == NET_FOUND_SIZE) {
            TakeFound(line, packet, now);
            line.answeredAt = now;
        } else if (header.kind == NET_PACKET_RELAY && size == NET_RELAY_SIZE) {
            line.hasRelay = packet[NET_PACKET_HEADER] == NET_ANSWER_YES;
            line.relay = ReadNet32(packet + NET_PACKET_HEADER + 1);
        }
        break;
    }
    return true;
}

void cNetIntroduction::SayHello(sGuest &guest, unsigned int now)
{
    unsigned char packet[NET_PACKET_HEADER];
    const sNetHeader header = { NET_PROTOCOL, NET_PACKET_HELLO, 0 };
    WriteNetHeader(packet, header);
    m_user.SendPacket(guest.address, packet, sizeof(packet));
    guest.hellos--;
    guest.saidAt = now;
}

void cNetIntroduction::AddGuest(const sPlatformAddress &address, unsigned int now)
{
    if (address.port == 0)
        return;
    for (const sGuest &guest : m_guests) {
        if (guest.hellos > 0 && guest.address == address)
            return;
    }
    sGuest &guest = m_guests[m_nextGuest];
    m_nextGuest = (m_nextGuest + 1) % MOST_GUESTS;
    guest.address = address;
    guest.hellos = HELLOS;
    SayHello(guest, now);
}

void cNetIntroduction::Update(unsigned int now)
{
    for (sLine &line : m_lines) {
        if (!line.isUsed)
            continue;
        if (line.state != NET_INTRODUCTION_WAITING && now - line.answeredAt > SERVER_SILENT)
            line.state = NET_INTRODUCTION_WAITING;
        if (m_isOffered && line.state == NET_INTRODUCTION_DONE && (m_isOfferNew || now - line.offeredAt >= OFFER_AGAIN))
            SendGame(line, m_offered, now);
        if (m_kind == ASKING && line.isHostKnown && !line.isRelayNeeded && !m_isReached && now - line.knownAt >= RELAY_AFTER) {
            line.isRelayNeeded = true;
            line.wait = 0;
        }
        if (now - line.askedAt >= line.wait)
            Ask(line, now);
    }
    m_isOfferNew = false;
    for (sGuest &guest : m_guests) {
        if (guest.hellos > 0 && now - guest.saidAt >= HELLO_AGAIN)
            SayHello(guest, now);
    }
}

bool cNetIntroduction::IsRelayed(const sPlatformAddress &address) { return address.host[0] == RELAYED && address.host[1] == 0 && address.host[2] == 0; }

const unsigned char *cNetIntroduction::TakeRelayed(sPlatformAddress &from, const unsigned char *packet, int &size) const
{
    sNetHeader header;
    if (!ReadNetHeader(packet, size, header) || header.kind != NET_PACKET_RELAYED)
        return 0;
    for (int i = 0; i < 2; i++) {
        if (!m_hasServer[i] || !(m_servers[i] == from))
            continue;
        from = { { RELAYED, 0, 0, header.connection }, 0, (unsigned short)(i + 1) };
        size -= NET_PACKET_HEADER;
        return packet + NET_PACKET_HEADER;
    }
    return 0;
}

void cNetIntroduction::SendRelayed(const sPlatformAddress &to, const unsigned char *packet, int size)
{
    if (size < 0 || size > NET_PACKET_SIZE || to.port < 1 || to.port > 2 || !m_hasServer[to.port - 1])
        return;
    unsigned char relayed[NET_PACKET_HEADER + NET_PACKET_SIZE];
    const sNetHeader header = { NET_PROTOCOL, NET_PACKET_RELAYED, to.host[3] };
    WriteNetHeader(relayed, header);
    memcpy(relayed + NET_PACKET_HEADER, packet, (size_t)size);
    m_user.SendPacket(m_servers[to.port - 1], relayed, NET_PACKET_HEADER + size);
}

// The better one of the two lines counts.
eNetIntroduction cNetIntroduction::GetState() const
{
    static const eNetIntroduction ORDER[] = { NET_INTRODUCTION_DONE, NET_INTRODUCTION_OTHER_NETWORK, NET_INTRODUCTION_UNKNOWN, NET_INTRODUCTION_FULL, NET_INTRODUCTION_WAITING };
    for (eNetIntroduction state : ORDER) {
        for (const sLine &line : m_lines) {
            if (line.isUsed && line.state == state)
                return state;
        }
    }
    return NET_INTRODUCTION_NONE;
}

bool cNetIntroduction::GetRoom(sPlatformAddress &address, unsigned char *key, unsigned int &ticket) const
{
    for (const sLine &line : m_lines) {
        if (m_kind != ASKING || !line.isUsed || line.ticket == 0)
            continue;
        address = line.server;
        memcpy(key, m_hostKey, sizeof(m_hostKey));
        ticket = line.ticket;
        return true;
    }
    return false;
}

int cNetIntroduction::GetAddresses(sPlatformAddress *addresses) const
{
    int count = 0;
    for (const sLine &line : m_lines) {
        if (m_kind == ASKING && line.hasRelay)
            addresses[count++] = { { RELAYED, 0, 0, line.relay }, 0, (unsigned short)(&line - m_lines + 1) };
        if (m_kind != ASKING || !line.isFound)
            continue;
        addresses[count++] = line.host;
        if (line.otherPort != 0) {
            addresses[count] = line.host;
            addresses[count++].port = line.otherPort;
        }
    }
    return count;
}
