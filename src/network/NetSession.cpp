// NetSession.cpp -- include/NetSession.h. Port only.
#include "NetSession.h"
#include <string.h>

// The first byte of a sure or lossy message between a player and the host. After the number of a player come 2 bytes for it.
enum eSessionMessage : unsigned char {
    SESSION_JOIN = 1,       // to the host, the first one: 4 bytes, the sum of the race data
    SESSION_WELCOME = 2,    // the number of the one who has joined
    SESSION_PLAYER = 3,     // somebody is in the game
    SESSION_HOST = 4,       // the same, and it is the host
    SESSION_GONE = 5,
    SESSION_DATA = 6,       // to the host: for whom; from the host: from whom. Then the message
    // Only in a room on a server:
    SESSION_ROOM = 7,       // to a player: this is one
    SESSION_LOCK = 8,       // 1 or 0; from the host of the room, and to a new one how it is
    SESSION_DISMISS = 9,    // from the host of the room: whom
    SESSION_NAME = 10       // from the host of the room: 1 = for everybody, 0 = not in the list; then the name, NET_NAME_SIZE bytes
};

static const unsigned int SILENCE_LIMIT = 10000;
static const size_t       MOST_WAITING = 32768;     // bytes for one player: enough for somebody who is silent for LONGEST_SILENCE, and a server with all rooms full can bear it
static const unsigned int JOIN_LIMIT = 5000;
static const unsigned int SEARCH_AGAIN = 1000;
static const unsigned int ADDRESS_SILENT = 2500;
static const unsigned int GAME_FORGOTTEN = 6000;        // since the last answer
static const int COMMON_OFFER_SIZE = NET_PACKET_HEADER + 4 + 4 + 2 + NET_NAME_SIZE;       // the same in all versions
static const int OFFER_SIZE = COMMON_OFFER_SIZE + NET_KEY_SIZE;
static const int HIGHEST_NUMBER = NET_ROOM - 1;

static_assert(NET_DATA_HEADER == 3, "kind and player");

cNetSession::cNetSession(cNetSessionUser &user, unsigned int dataSum)
    : m_user(user), m_dataSum(dataSum), m_state(NET_SESSION_NONE), m_end(NET_END_NONE), m_ownNumber(0), m_nextNumber(1), m_isLocked(false), m_isPatient(false), m_isRoom(false), m_isPublic(false),
      m_mostPlayers(0), m_gameId(0), m_name(), m_secretKey(), m_publicKey(), m_ended(), m_nextEnded(0), m_players(), m_playerCount(0), m_isSearching(false), m_search(0),
      m_searchedAt(0), m_games(), m_gameCount(0)
{
    for (sPeer &peer : m_peers) {
        peer.address = {};
        peer.number = 0;
        peer.since = 0;
        peer.refused = NET_END_NONE;
    }
}

unsigned int cNetSession::GetRandom()
{
    unsigned char bytes[4];
    m_user.GetRandomBytes(bytes, sizeof(bytes));
    return ReadNet32(bytes);
}

void cNetSession::OpenPeer(sPeer &peer, const sPlatformAddress &address, unsigned int number, const unsigned char *hostKey, unsigned int now)
{
    cNetConnectionUser &user = *this;
    sNetKeys keys;
    memcpy(keys.host, hostKey, sizeof(keys.host));
    m_user.GetRandomBytes(keys.fresh, sizeof(keys.fresh));
    peer.connection.emplace(user, number, m_state != NET_SESSION_HOSTING, keys, m_isPatient ? LONGEST_SILENCE : SILENCE_LIMIT, now);
    peer.address = address;
    peer.number = 0;
    peer.since = now;
    peer.refused = NET_END_NONE;
    peer.waiting.clear();
}

void cNetSession::ClosePeer(sPeer &peer)
{
    if (peer.refused == NET_END_NONE)       // otherwise it has been told already
        peer.connection->End();
    sEnded &ended = m_ended[m_nextEnded];
    ended.address = peer.address;
    ended.number = peer.connection->GetNumber();
    ended.refused = peer.refused;
    ended.hasEndPacket = peer.connection->GetEndPacket(ended.endPacket) != 0;
    m_nextEnded = (m_nextEnded + 1) % (NET_MOST_PLAYERS * 2);
    peer.connection.reset();
    peer.number = 0;
    std::vector<unsigned char>().swap(peer.waiting);
}

void cNetSession::EndSession(eNetEnd why)
{
    if (m_state == NET_SESSION_NONE)
        return;
    for (sPeer &peer : m_peers) {
        if (peer.connection)
            ClosePeer(peer);
    }
    m_state = NET_SESSION_NONE;
    m_end = why;
    m_ownNumber = 0;
    m_isRoom = false;
    while (m_playerCount > 0)
        RemovePlayer(m_players[m_playerCount - 1].number);
}

void cNetSession::Leave() { EndSession(NET_END_LEFT); }

static void CopyName(char *to, const char *from)
{
    size_t length = 0;
    while (length < (size_t)NET_NAME_SIZE - 1 && from[length] != 0)
        length++;
    memset(to, 0, (size_t)NET_NAME_SIZE);
    memcpy(to, from, length);
}

void cNetSession::StartHosting(const char *name, int mostPlayers)
{
    Leave();
    CopyName(m_name, name);
    m_mostPlayers = mostPlayers < NET_MOST_PLAYERS ? mostPlayers : NET_MOST_PLAYERS;
    m_gameId = GetRandom();
    m_user.GetRandomBytes(m_secretKey, sizeof(m_secretKey));
    NetPublicKey(m_publicKey, m_secretKey);
    m_state = NET_SESSION_HOSTING;
    m_end = NET_END_NONE;
}

void cNetSession::Host(const char *name, int mostPlayers)
{
    StartHosting(name, mostPlayers);
    m_ownNumber = 1;
    m_nextNumber = 2;
    AddPlayer(m_ownNumber, true);
}

void cNetSession::HostRoom(const char *name, int mostPlayers)
{
    StartHosting(name, mostPlayers);
    m_isRoom = true;
    m_isLocked = false;
    m_isPublic = false;
    m_dataSum = 0;
    m_ownNumber = NET_ROOM;
    m_nextNumber = 1;
}

void cNetSession::SetPatient(bool isPatient)
{
    if (m_isPatient == isPatient)
        return;
    m_isPatient = isPatient;
    for (sPeer &peer : m_peers) {
        if (peer.connection)
            peer.connection->SetSilenceLimit(isPatient ? LONGEST_SILENCE : SILENCE_LIMIT);
    }
}

void cNetSession::NameRoom(const char *name, bool isPublic)
{
    unsigned char message[NET_DATA_HEADER + NET_NAME_SIZE] = { SESSION_NAME };
    if (m_state != NET_SESSION_JOINED || !IsOwnHost())
        return;
    WriteNet16(message + 1, isPublic);
    CopyName((char *)message + NET_DATA_HEADER, name);
    SendSurely(m_peers[0], message, sizeof(message));
}

bool cNetSession::Knows(const sPlatformAddress &from, unsigned int connection) const
{
    for (const sPeer &peer : m_peers) {
        if (peer.connection && peer.address == from && peer.connection->GetNumber() == connection)
            return true;
    }
    for (const sEnded &ended : m_ended) {
        if (ended.address == from && ended.number == connection && connection != 0)
            return true;
    }
    return false;
}

bool cNetSession::IsOwnHost() const
{
    for (int i = 0; i < m_playerCount; i++) {
        if (m_players[i].isHost)
            return m_isRoom && m_players[i].number == m_ownNumber;
    }
    return false;
}

void cNetSession::NameHost(int number)
{
    for (int i = 0; i < m_playerCount; i++)
        m_players[i].isHost = m_players[i].number == number;
    m_user.HostChanged(number);
}

void cNetSession::SetLocked(bool locked)
{
    if (m_state == NET_SESSION_JOINED && IsOwnHost() && m_isLocked != locked)
        Announce(m_peers[0], SESSION_LOCK, locked);
    m_isLocked = locked;
}

void cNetSession::Join(const sNetGame &game, unsigned int now)
{
    Leave();
    if (game.otherVersion) {        // it said so in its offer, and there is no key to open a connection with
        m_end = NET_END_OTHER_VERSION;
        return;
    }
    sPeer &host = m_peers[0];
    unsigned char message[5] = { SESSION_JOIN };
    WriteNet32(message + 1, m_dataSum);
    OpenPeer(host, game.address, game.ticket != 0 ? game.ticket : GetRandom(), game.key, now);
    host.connection->Send(message, sizeof(message), NET_SURELY);
    m_state = NET_SESSION_JOINING;
    m_end = NET_END_NONE;
}

bool cNetSession::IsPlayer(int number) const
{
    for (int i = 0; i < m_playerCount; i++) {
        if (m_players[i].number == number)
            return true;
    }
    return false;
}

void cNetSession::AddPlayer(int number, bool isHost)
{
    if (m_playerCount == NET_MOST_PLAYERS || IsPlayer(number))
        return;
    m_players[m_playerCount].number = number;
    m_players[m_playerCount].isHost = isHost;
    m_playerCount++;
    m_user.PlayerCame(number);
}

void cNetSession::RemovePlayer(int number)
{
    for (int i = 0; i < m_playerCount; i++) {
        if (m_players[i].number != number)
            continue;
        m_playerCount--;
        for (; i < m_playerCount; i++)
            m_players[i] = m_players[i + 1];
        m_user.PlayerGone(number);
        return;
    }
}

// Update removes the player and tells the others.
void cNetSession::Dismiss(int number)
{
    if (m_state == NET_SESSION_JOINED && IsOwnHost() && number != m_ownNumber && IsPlayer(number))
        Announce(m_peers[0], SESSION_DISMISS, number);
    for (sPeer &peer : m_peers) {
        if (m_state == NET_SESSION_HOSTING && peer.connection && number != 0 && peer.number == number)
            peer.connection->End();
    }
}

unsigned int cNetSession::GetSlowestRoundTrip() const
{
    unsigned int slowest = 0;
    for (const sPeer &peer : m_peers) {
        if (peer.connection && peer.connection->GetRoundTrip() > slowest)
            slowest = peer.connection->GetRoundTrip();
    }
    return slowest;
}

// A player whom a sure message cannot reach any more knows less than the others, so the connection ends. Update removes the player.
void cNetSession::SendSurely(sPeer &peer, const unsigned char *message, int size)
{
    if (peer.connection->GetState() != NET_OPEN || (peer.waiting.empty() && peer.connection->Send(message, size, NET_SURELY)))
        return;
    if (peer.waiting.size() + 2 + (size_t)size > MOST_WAITING) {
        peer.connection->End();
        return;
    }
    unsigned char length[2];
    WriteNet16(length, (unsigned int)size);
    peer.waiting.insert(peer.waiting.end(), length, length + 2);
    peer.waiting.insert(peer.waiting.end(), message, message + size);
}

void cNetSession::SendWaiting(sPeer &peer)
{
    size_t at = 0;
    while (at < peer.waiting.size()) {
        const int size = ReadNet16(&peer.waiting[at]);
        if (!peer.connection->Send(&peer.waiting[at] + 2, size, NET_SURELY))
            break;
        at += 2 + (size_t)size;
    }
    peer.waiting.erase(peer.waiting.begin(), peer.waiting.begin() + (std::ptrdiff_t)at);
}

void cNetSession::Announce(sPeer &peer, unsigned char kind, int player)
{
    unsigned char message[3] = { kind };
    WriteNet16(message + 1, (unsigned int)player);
    SendSurely(peer, message, sizeof(message));
}

int cNetSession::Send(int to, const void *message, int size, eNetDelivery delivery)
{
    unsigned char data[NET_MESSAGE_SIZE] = { SESSION_DATA };
    if (size < 0 || size > (delivery == NET_SURELY ? NET_LONGEST_DATA : NET_LONGEST_LOSSY_DATA) || to < 0 || to == m_ownNumber
        || (to != NET_EVERYONE && !IsPlayer(to) && !(to == NET_ROOM && m_isRoom)))
        return 0;
    if (size > 0)
        memcpy(data + NET_DATA_HEADER, message, (size_t)size);
    size += NET_DATA_HEADER;
    if (m_state == NET_SESSION_JOINED) {
        WriteNet16(data + 1, (unsigned int)to);
        return m_peers[0].connection->Send(data, size, delivery);
    }
    if (m_state != NET_SESSION_HOSTING)
        return 0;
    WriteNet16(data + 1, (unsigned int)m_ownNumber);
    for (sPeer &peer : m_peers) {
        if (!peer.connection || peer.number == 0 || (to != NET_EVERYONE && peer.number != to))
            continue;
        if (delivery == NET_SURELY)
            SendSurely(peer, data, size);
        else
            peer.connection->Send(data, size, delivery);
    }
    return 1;
}

bool cNetSession::MustWait(int size) const
{
    return m_state == NET_SESSION_JOINED && !m_peers[0].connection->HasRoom(NET_DATA_HEADER + size);
}

void cNetSession::SendPacket(cNetConnection &connection, const unsigned char *packet, int size)
{
    for (const sPeer &peer : m_peers) {
        if (peer.connection && &*peer.connection == &connection)
            m_user.SendPacket(peer.address, packet, size);
    }
}

void cNetSession::DropPeer(sPeer &peer)
{
    const int number = peer.number;
    ClosePeer(peer);
    if (number == 0)
        return;
    for (sPeer &other : m_peers) {
        if (other.connection && other.number != 0)
            Announce(other, SESSION_GONE, number);
    }
    const bool wasHost = m_playerCount > 0 && m_players[0].number == number;
    RemovePlayer(number);
    if (!m_isRoom)
        return;
    if (m_playerCount == 0) {       // anybody can begin again
        m_dataSum = 0;
        m_isLocked = false;
    } else if (wasHost) {
        const int next = m_players[0].number;
        for (sPeer &other : m_peers) {
            if (!other.connection || other.number == 0)
                continue;
            if (other.number == next)
                Announce(other, SESSION_LOCK, m_isLocked);
            Announce(other, SESSION_HOST, next);
        }
        NameHost(next);
    }
}

void cNetSession::TakeMessage(cNetConnection &connection, const unsigned char *message, int size, eNetDelivery delivery)
{
    if (m_state != NET_SESSION_HOSTING) {
        TakeFromHost(connection, message, size);
        return;
    }
    for (sPeer &peer : m_peers) {
        if (!peer.connection || &*peer.connection != &connection)
            continue;
        if (peer.refused != NET_END_NONE)
            return;
        if (peer.number == 0)
            TakeJoin(peer, message, size);
        else
            TakeFromPlayer(peer, message, size, delivery);
        return;
    }
}

void cNetSession::TakeFromHost(cNetConnection &host, const unsigned char *message, int size)
{
    if (size < NET_DATA_HEADER)
        return;
    const int player = ReadNet16(message + 1);
    if (m_state == NET_SESSION_JOINING) {
        if (message[0] == SESSION_WELCOME && player != 0 && player != NET_ROOM) {
            m_state = NET_SESSION_JOINED;
            m_ownNumber = player;
            m_isLocked = false;
            AddPlayer(player, false);
        }
        return;
    }
    switch (message[0]) {
    case SESSION_HOST:
        if (m_isRoom && IsPlayer(player)) {
            NameHost(player);
            break;
        }
        [[fallthrough]];
    case SESSION_PLAYER:
        if (player != 0 && player != NET_ROOM)
            AddPlayer(player, message[0] == SESSION_HOST);
        break;
    case SESSION_ROOM:
        m_isRoom = true;
        break;
    case SESSION_LOCK:
        m_isLocked = player != 0;
        break;
    case SESSION_GONE:
        if (player != m_ownNumber)
            RemovePlayer(player);
        break;
    case SESSION_DATA:
        // One that may get lost can overtake the news that its sender has come, or come after the news that it has gone.
        if (player != m_ownNumber && (IsPlayer(player) || (player == NET_ROOM && m_isRoom)))
            m_user.TakeMessage(player, message + NET_DATA_HEADER, size - NET_DATA_HEADER);
        break;
    default:
        host.End();
        break;
    }
}

void cNetSession::Refuse(const sPlatformAddress &to, unsigned int connection, eNetEnd why)
{
    unsigned char packet[NET_PACKET_HEADER + 1];
    const sNetHeader header = { NET_PROTOCOL, NET_PACKET_REFUSED, connection };
    WriteNetHeader(packet, header);
    packet[NET_PACKET_HEADER] = (unsigned char)why;
    m_user.SendPacket(to, packet, sizeof(packet));
}

void cNetSession::TakeJoin(sPeer &peer, const unsigned char *message, int size)
{
    if (size != 5 || message[0] != SESSION_JOIN) {
        peer.connection->End();
        return;
    }
    if (m_isRoom && m_playerCount == 0)
        m_dataSum = ReadNet32(message + 1);
    if (ReadNet32(message + 1) != m_dataSum) {
        peer.refused = NET_END_OTHER_DATA;
        Refuse(peer.address, peer.connection->GetNumber(), peer.refused);
        return;
    }
    for (sPeer &old : m_peers) {
        if (old.connection && &old != &peer && old.address == peer.address)
            DropPeer(old);
    }
    do {
        peer.number = m_nextNumber;
        m_nextNumber = m_nextNumber < HIGHEST_NUMBER ? m_nextNumber + 1 : 1;
    } while (IsPlayer(peer.number));
    Announce(peer, SESSION_WELCOME, peer.number);
    if (m_isRoom)
        Announce(peer, SESSION_ROOM, 0);
    for (int i = 0; i < m_playerCount; i++)
        Announce(peer, m_players[i].isHost ? SESSION_HOST : SESSION_PLAYER, m_players[i].number);
    for (sPeer &other : m_peers) {
        if (other.connection && other.number != 0 && &other != &peer)
            Announce(other, SESSION_PLAYER, peer.number);
    }
    AddPlayer(peer.number, false);
    if (m_isRoom && m_playerCount == 1) {
        Announce(peer, SESSION_HOST, peer.number);
        NameHost(peer.number);
    }
}

// From the host of a room. One that has lost this part meanwhile, or never had it, is not listened to.
void cNetSession::TakeOrder(const sPeer &peer, const unsigned char *message, int size)
{
    if (m_playerCount == 0 || m_players[0].number != peer.number)
        return;
    const int what = ReadNet16(message + 1);
    if (size == NET_DATA_HEADER + NET_NAME_SIZE) {
        memcpy(m_name, message + NET_DATA_HEADER, sizeof(m_name));
        m_name[NET_NAME_SIZE - 1] = 0;
        m_isPublic = what != 0;
    } else if (message[0] == SESSION_LOCK)
        m_isLocked = what != 0;
    else if (what != peer.number)
        Dismiss(what);
}

void cNetSession::TakeFromPlayer(sPeer &peer, const unsigned char *message, int size, eNetDelivery delivery)
{
    if (m_isRoom && ((size == NET_DATA_HEADER && (message[0] == SESSION_LOCK || message[0] == SESSION_DISMISS))
                     || (size == NET_DATA_HEADER + NET_NAME_SIZE && message[0] == SESSION_NAME))) {
        TakeOrder(peer, message, size);
        return;
    }
    if (size < NET_DATA_HEADER || message[0] != SESSION_DATA) {
        peer.connection->End();
        return;
    }
    const int to = ReadNet16(message + 1);
    unsigned char passedOn[NET_MESSAGE_SIZE];
    memcpy(passedOn, message, (size_t)size);
    WriteNet16(passedOn + 1, (unsigned int)peer.number);
    for (sPeer &other : m_peers) {
        if (!other.connection || other.number == 0 || &other == &peer || (to != NET_EVERYONE && other.number != to))
            continue;
        if (delivery == NET_SURELY)
            SendSurely(other, passedOn, size);
        else
            other.connection->Send(passedOn, size, delivery);
    }
    if (to == NET_EVERYONE || to == m_ownNumber)
        m_user.TakeMessage(peer.number, message + NET_DATA_HEADER, size - NET_DATA_HEADER);
}

void cNetSession::StartSearch(unsigned int now)
{
    m_isSearching = true;
    m_search = GetRandom();
    m_gameCount = 0;
    SendSearch(now);
}

void cNetSession::SendSearch(unsigned int now)
{
    unsigned char packet[NET_PACKET_HEADER];
    const sNetHeader header = { NET_PROTOCOL, NET_PACKET_SEARCH, m_search };
    WriteNetHeader(packet, header);
    m_user.SendPacketToEveryone(packet, sizeof(packet));
    // In a wireless network packets to everyone often get lost, those to one computer hardly ever. So a game that has been found stays in the list.
    for (int i = 0; i < m_gameCount; i++)
        m_user.SendPacket(m_games[i].address, packet, sizeof(packet));
    m_searchedAt = now;
}

void cNetSession::SendOffer(const sPlatformAddress &to, unsigned int search)
{
    unsigned char packet[OFFER_SIZE];
    const sNetHeader header = { NET_PROTOCOL, NET_PACKET_OFFER, search };
    WriteNetHeader(packet, header);
    unsigned char *at = packet + NET_PACKET_HEADER;
    WriteNet32(at, m_gameId);
    WriteNet32(at + 4, m_dataSum);
    at[8] = (unsigned char)m_playerCount;
    at[9] = (unsigned char)m_mostPlayers;
    memcpy(at + 10, m_name, sizeof(m_name));
    memcpy(packet + COMMON_OFFER_SIZE, m_publicKey, sizeof(m_publicKey));
    m_user.SendPacket(to, packet, sizeof(packet));
}

void cNetSession::TakeOffer(const sPlatformAddress &from, const unsigned char *packet, int size, bool sameVersion, unsigned int now)
{
    if (sameVersion ? size != OFFER_SIZE : size < COMMON_OFFER_SIZE)       // a later version may have more to say
        return;
    const unsigned char *at = packet + NET_PACKET_HEADER;
    const unsigned int id = ReadNet32(at);
    unsigned char key[NET_KEY_SIZE] = {};
    if (sameVersion)
        memcpy(key, packet + COMMON_OFFER_SIZE, sizeof(key));
    int i = 0;
    while (i < m_gameCount && (m_games[i].id != id || memcmp(m_games[i].key, key, sizeof(key)) != 0))      // another key is not the same game
        i++;
    if (i == m_gameCount) {
        if (m_gameCount == NET_MOST_GAMES)
            return;
        m_gameCount++;
        m_games[i].id = id;
        memcpy(m_games[i].key, key, sizeof(key));
        m_games[i].address = from;
        m_games[i].addressSeenAt = now;
    }
    sNetGame &game = m_games[i];
    // A computer in two networks, such as one with a VPN, answers from both, and perhaps only one of them goes on working.
    if (game.address == from || now - game.addressSeenAt > ADDRESS_SILENT) {
        game.address = from;
        game.addressSeenAt = now;
    }
    game.otherVersion = !sameVersion;
    game.otherData = ReadNet32(at + 4) != m_dataSum && ReadNet32(at + 4) != 0;      // 0: an empty room
    game.players = at[8];
    game.mostPlayers = at[9];
    memcpy(game.name, at + 10, sizeof(game.name));
    game.name[NET_NAME_SIZE - 1] = 0;
    game.seenAt = now;
}

void cNetSession::TakePacket(const sPlatformAddress &from, const unsigned char *packet, int size, unsigned int now)
{
    sNetHeader header;
    if (!ReadNetHeader(packet, size, header))
        return;
    const bool sameVersion = header.protocol == NET_PROTOCOL;

    // Answers without a connection. The header and the beginning of these three packets have to stay as they are in later versions: a game of
    // another version is found too, and who wants to join it hears why that does not work.
    if (header.kind == NET_PACKET_REFUSED) {
        const sPeer &host = m_peers[0];
        if (m_state == NET_SESSION_JOINING && size > NET_PACKET_HEADER && from == host.address && header.connection == host.connection->GetNumber()) {
            const unsigned char why = packet[NET_PACKET_HEADER];
            EndSession(!sameVersion ? NET_END_OTHER_VERSION : why >= NET_END_FULL && why <= NET_END_OTHER_DATA ? (eNetEnd)why : NET_END_BROKEN);
        }
        return;
    }
    if (header.kind == NET_PACKET_SEARCH) {
        if (m_state == NET_SESSION_HOSTING && !m_isLocked)
            SendOffer(from, header.connection);
        return;
    }
    if (header.kind == NET_PACKET_OFFER) {
        if (m_isSearching && header.connection == m_search)
            TakeOffer(from, packet, size, sameVersion, now);
        return;
    }

    sPeer *unused = 0;
    for (sPeer &peer : m_peers) {
        if (!peer.connection) {
            if (unused == 0)
                unused = &peer;
        } else if (peer.address == from && peer.connection->GetNumber() == header.connection) {
            peer.connection->TakePacket(packet, size, now);
            return;
        }
    }
    if (m_state != NET_SESSION_HOSTING || (header.kind != NET_PACKET_DATA && header.kind != NET_PACKET_OPEN))
        return;
    if (!sameVersion) {
        Refuse(from, header.connection, NET_END_OTHER_VERSION);
        return;
    }
    for (const sEnded &ended : m_ended) {
        if (ended.address == from && ended.number == header.connection) {
            if (ended.refused != NET_END_NONE) {        // the packet that said so got lost
                Refuse(from, header.connection, ended.refused);
                return;
            }
            if (ended.hasEndPacket)
                m_user.SendPacket(from, ended.endPacket, sizeof(ended.endPacket));
            return;
        }
    }
    if (header.kind != NET_PACKET_OPEN)
        return;
    // The same program with a new connection has given up the old one. But anybody can write this address on a packet, so one who is in the game
    // stays until the new one has joined, see TakeJoin.
    int connections = 0;
    for (sPeer &peer : m_peers) {
        if (!peer.connection)
            continue;
        if (!(peer.address == from))
            connections++;
        else if (peer.number == 0)
            peer.connection->End();
    }
    if (m_isLocked || unused == 0 || connections + (m_isRoom ? 0 : 1) >= m_mostPlayers) {
        Refuse(from, header.connection, m_isLocked ? NET_END_LOCKED : NET_END_FULL);
        return;
    }
    OpenPeer(*unused, from, header.connection, m_secretKey, now);
    unused->connection->TakePacket(packet, size, now);
    if (!unused->connection->HasKeys())     // it means another host, or nothing at all
        unused->connection.reset();
}

void cNetSession::Update(unsigned int now)
{
    if (m_isSearching) {
        for (int i = 0; i < m_gameCount;) {
            if (now - m_games[i].seenAt <= GAME_FORGOTTEN) {
                i++;
                continue;
            }
            m_gameCount--;
            for (int j = i; j < m_gameCount; j++)
                m_games[j] = m_games[j + 1];
        }
        if (now - m_searchedAt >= SEARCH_AGAIN)
            SendSearch(now);
    }

    if (m_state == NET_SESSION_JOINING || m_state == NET_SESSION_JOINED) {
        cNetConnection &host = *m_peers[0].connection;
        host.Update(now);
        const eNetState state = host.GetState();
        if (state != NET_OPEN)
            EndSession(state == NET_ENDED_THERE ? NET_END_HOST_LEFT : state == NET_SILENT ? NET_END_LOST : NET_END_BROKEN);
        else if (m_state == NET_SESSION_JOINING && now - m_peers[0].since > JOIN_LIMIT)
            EndSession(NET_END_LOST);
        return;
    }
    if (m_state != NET_SESSION_HOSTING)
        return;
    for (sPeer &peer : m_peers) {
        if (!peer.connection)
            continue;
        if (peer.refused == NET_END_NONE) {
            SendWaiting(peer);
            peer.connection->Update(now);
        }
        if (peer.refused == NET_END_NONE && peer.connection->GetState() == NET_OPEN && (peer.number != 0 || now - peer.since <= JOIN_LIMIT))
            continue;
        DropPeer(peer);
    }
}
