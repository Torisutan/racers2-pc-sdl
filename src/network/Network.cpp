// Network.cpp -- include/NetworkManager.h. The class, its functions and what they do for the game are those of retail; the connections are
// the port's.
#include "NetworkManager.h"
#include <deque>
#include <vector>
#include <stdio.h>
#include <string.h>
#include "ControlGeneric.h"
#include "ControlInterface.h"
#include "DebugHandling.h"
#include "NetInbox.h"
#include "NetIntroduction.h"
#include "NetMessages.h"
#include "NetSession.h"
#include "PS2Network.h"
#include "PlatformTime.h"

cNetworkManager  NetworkManager;
cNetworkManager *gpNetworkManager = &NetworkManager;

static const unsigned short FIRST_PORT = 2302;      // where a host can be found; the next one if another program has it
static const int            PORTS = 4;
static const int            MOST_NETWORKS = 16;
static const int            MOST_PLACES = 8;       // addresses of one name
static const int            MOST_PACKETS = 1000;    // in one Update, so that nobody can hold up the game with packets
static const unsigned int   ASK_AGAIN = 90;
static const unsigned int   JOIN_PUBLIC = 20000;    // milliseconds: until then a game from the list has to answer
static const unsigned int   SERVER_SILENT_AFTER = 6000;
static const unsigned int   NOT_LISTED = 3000;      // or the server has to know it
static const size_t         MOST_WAITING = 1000;    // messages without room

static_assert(NET_LISTED_NAME_SIZE == NET_NAME_SIZE, "a game has one name");
static_assert(NET_LONGEST_MESSAGE <= NET_LONGEST_DATA, "every message of the game fits into one of the session");

// The session with its socket. What happens in it waits here until the manager can take it, because the game answers with calls that the
// session does not allow at that moment.
struct cNetworkTransport final : private cNetSessionUser, private cNetIntroductionUser {
    enum eEvent { PLAYER_CAME, PLAYER_GONE, MESSAGE };
    struct sEvent {
        eEvent                     kind;
        int                        player;
        bool                       isHost, isLocal;     // PLAYER_CAME
        std::vector<unsigned char> message;
        unsigned int               cameAt = 0;      // MESSAGE: PlatformMilliseconds
    };

    cNetworkTransport(ePlatformReach reach, unsigned int (*findDataSum)()) : session(*this, 0), introduction(*this), m_findDataSum(findDataSum), m_reach(reach), m_socket(0) {}
    ~cNetworkTransport() { Close(); }
    cNetworkTransport(const cNetworkTransport &) = delete;
    cNetworkTransport &operator=(const cNetworkTransport &) = delete;

    bool Open(bool asHost)
    {
        if (m_socket != 0 && !asHost)
            return true;
        Close();
        if (m_findDataSum != nullptr)
            session.SetDataSum(m_findDataSum());
        m_findDataSum = nullptr;
        for (int i = 0; i < (asHost ? PORTS : 1) && m_socket == 0; i++)
            m_socket = PlatformOpenSocket((unsigned short)(asHost ? FIRST_PORT + i : 0), m_reach);
        m_inbox.Start(m_socket);
        return m_socket != 0;
    }

    // The socket stays: the routers on the way let in only what comes to the port that the search was sent from.
    void Leave()
    {
        session.Leave();
        session.StopSearch();
        introduction.Stop();
        m_isJoiningPublic = false;
        m_publicEnd = NET_END_NONE;
        m_told = NET_INTRODUCTION_NONE;
        ForgetSilence();
        events.clear();
        waiting.clear();
    }

    void Close()
    {
        Leave();
        m_inbox.Stop();
        PlatformCloseSocket(m_socket);
        m_socket = 0;
    }

    void SearchOnlyAt(const char *name)
    {
        session.StopSearch();
        snprintf(m_onlyAt, sizeof(m_onlyAt), "%s", name);
        m_placeCount = 0;
    }

    // The network may take seconds to find a name, so not each time that a search is sent.
    void FindPlaceToAsk()
    {
        if (m_onlyAt[0] == 0 || m_placeCount > 0)
            return;
        m_placeCount = PlatformFindAddresses(m_onlyAt, 0, m_places, MOST_PLACES);
        if (m_placeCount == 0)
            MyPrintf("Network: %.200s cannot be found\n", m_onlyAt);
    }

    // `code`: NET_CODE_SIZE bytes, or 0 for games without one.
    void SearchForCode(const unsigned char *code)
    {
        session.StopSearch();
        introduction.Stop();
        m_hasCode = code != nullptr;
        if (code != nullptr)
            memcpy(m_code, code, sizeof(m_code));
    }

    void SetServer(const char *name)
    {
        snprintf(m_server, sizeof(m_server), "%s", name);
        m_serverCount = 0;
    }

    bool FindServer()
    {
        if (m_server[0] == 0)
            return false;
        if (!m_isAsked)
            m_askedAt = PlatformMilliseconds();
        m_isAsked = true;
        if (m_serverCount == 0)
            m_serverCount = PlatformFindAddresses(m_server, NET_SERVER_PORT, m_servers, MOST_PLACES);
        if (m_serverCount == 0)
            MyPrintf("Network: the server %.200s cannot be found\n", m_server);
        return m_serverCount > 0;
    }

    void SignIn()
    {
        if (games != NET_GAMES_LOCAL && FindServer())
            introduction.StartHosting(m_servers, m_serverCount, session.GetSecretKey(), PlatformMilliseconds());
    }

    void AskForCode()
    {
        if (m_hasCode && !introduction.IsAsking() && FindServer())
            introduction.StartAsking(m_servers, m_serverCount, m_code, PlatformMilliseconds());
    }

    void ListPublic()
    {
        if (!introduction.IsListing() && !m_isJoiningPublic && FindServer())
            introduction.StartListing(m_servers, m_serverCount, session.GetDataSum(), PlatformMilliseconds());
    }

    // The server introduces us to the host. The local networks are asked as well: a router may not let two players behind it meet from outside.
    void JoinPublic(const sNetListed &game)
    {
        if (game.protocol != NET_PROTOCOL) {
            m_publicEnd = NET_END_OTHER_VERSION;
            return;
        }
        m_isJoiningPublic = true;
        m_joiningSince = PlatformMilliseconds();
        memcpy(m_joining, game.code, sizeof(m_joining));
        introduction.StartAsking(m_servers, m_serverCount, m_joining, m_joiningSince);
        session.StartSearch(m_joiningSince);
    }

    void UpdatePublic()
    {
        if (games == NET_GAMES_PUBLIC && session.GetState() == NET_SESSION_HOSTING) {
            sNetListing own = { session.GetDataSum(), session.GetPlayerCount(), session.GetMostPlayers(), {} };
            memcpy(own.name, session.GetName(), sizeof(own.name));
            introduction.Offer(session.IsLocked() ? nullptr : &own);
        }
        if (!m_isJoiningPublic)
            return;
        const unsigned int now = PlatformMilliseconds();
        for (int i = 0; i < session.GetGameCount(); i++) {
            unsigned char code[NET_CODE_SIZE];
            NetCode(code, session.GetGame(i).key);
            if (memcmp(code, m_joining, sizeof(code)) != 0)
                continue;
            const sNetGame game = session.GetGame(i);
            Leave();
            session.Join(game, now);
            return;
        }
        const unsigned int passed = now - m_joiningSince;
        if (passed >= JOIN_PUBLIC || (passed >= NOT_LISTED && introduction.GetState() == NET_INTRODUCTION_UNKNOWN)) {
            Leave();
            m_publicEnd = NET_END_LOST;
        }
    }

    bool    HasServer() const { return m_server[0] != 0; }

    void    ForgetSilence() { m_isAsked = m_saidSilent = false; }

    // Its name may be wrong as well.
    bool TellServerSilent()
    {
        const eNetIntroduction state = introduction.GetState();
        if (!m_isAsked || m_saidSilent || PlatformMilliseconds() - m_askedAt < SERVER_SILENT_AFTER ||
            !(state == NET_INTRODUCTION_WAITING || (state == NET_INTRODUCTION_NONE && m_serverCount == 0)))
            return false;
        m_saidSilent = true;
        return true;
    }

    bool    IsJoiningPublic() const { return m_isJoiningPublic; }
    eNetEnd GetEnd() const { return m_publicEnd != NET_END_NONE ? m_publicEnd : session.GetEnd(); }

    // With a code only the game of this host counts, in the local network too.
    bool IsWanted(const sNetGame &game) const
    {
        unsigned char code[NET_CODE_SIZE];
        NetCode(code, game.key);
        return !m_hasCode || memcmp(code, m_code, sizeof(code)) == 0;
    }

    void Receive()
    {
        unsigned char packet[PLATFORM_PACKET_SIZE];
        sPlatformAddress from;
        for (int i = 0; i < MOST_PACKETS && m_socket != 0; i++) {
            const int size = m_inbox.Take(from, packet, m_cameAt);
            if (size < 0)
                break;
            int innerSize = size;
            if (const unsigned char *const inner = introduction.TakeRelayed(from, packet, innerSize))
                session.TakePacket(from, inner, innerSize, PlatformMilliseconds());
            else if (!introduction.TakePacket(from, packet, size, PlatformMilliseconds()))
                session.TakePacket(from, packet, size, PlatformMilliseconds());
        }
    }

    // What has to arrive waits for room, in its order: the game sends each of these messages only once and does not look at the result.
    bool Send(int to, const unsigned char *message, int size, eNetDelivery delivery)
    {
        if (delivery != NET_SURELY || (waiting.empty() && !session.MustWait(size)))
            return session.Send(to, message, size, delivery) != 0;
        if (waiting.size() == MOST_WAITING)
            return false;
        waiting.push_back({ MESSAGE, to, false, false, std::vector<unsigned char>(message, message + size) });
        return true;
    }

    void Update()
    {
        while (!waiting.empty() && !session.MustWait((int)waiting.front().message.size())) {
            const sEvent next = std::move(waiting.front());
            waiting.pop_front();
            session.Send(next.player, next.message.data(), (int)next.message.size(), NET_SURELY);     // 0: that player has gone
        }
        session.Update(PlatformMilliseconds());
        for (int i = 0; i < session.GetGameCount(); i++) {
            if (m_hasCode && IsWanted(session.GetGame(i)))
                introduction.SetReached();
        }
        UpdatePublic();
        introduction.Update(PlatformMilliseconds());
        TellIntroduction();
    }

    void Wait(unsigned int milliseconds)
    {
        m_inbox.Wait(milliseconds);
    }

    void TakeMessage(int from, const unsigned char *message, int size) override
    {
        events.push_back({ MESSAGE, from, false, false, std::vector<unsigned char>(message, message + size), m_cameAt });
    }

    cNetSession        session;
    cNetIntroduction   introduction;
    std::deque<sEvent> events;
    std::deque<sEvent> waiting;
    sNetGame           listed[NET_MOST_GAMES] = {};     // the games that GetSessions gave out
    int                listedCount = 0;
    eNetGames          games = NET_GAMES_BY_CODE;
    sNetListed         listedPublic[NET_MOST_GAMES] = {};       // the same for public ones

private:
    void SendPacket(const sPlatformAddress &to, const unsigned char *packet, int size) override
    {
        if (cNetIntroduction::IsRelayed(to))
            introduction.SendRelayed(to, packet, size);
        else if (m_socket != 0)
            PlatformSendPacket(m_socket, to, packet, size);     // one that cannot be sent counts as lost
    }

    void SendPacketToEveryone(const unsigned char *packet, int size) override
    {
        sPlatformAddress networks[MOST_NETWORKS + 1];
        const sPlatformAddress *places = m_places;
        int count = m_placeCount;
        if (m_onlyAt[0] == 0) {
            places = networks;
            count = m_reach == REACH_NETWORK ? PlatformBroadcastAddresses(0, networks, MOST_NETWORKS) : 0;
            networks[count++] = PlatformThisComputer(0);    // another copy of the game, also without any network
        }
        sPlatformAddress introduced[cNetIntroduction::MOST_ADDRESSES];
        const int introducedCount = introduction.GetAddresses(introduced);
        for (int i = 0; i < introducedCount; i++)
            SendPacket(introduced[i], packet, size);
        for (int i = 0; i < count; i++) {
            sPlatformAddress place = places[i];
            if (place.port != 0) {
                SendPacket(place, packet, size);
                continue;
            }
            for (int j = 0; j < PORTS; j++) {
                place.port = (unsigned short)(FIRST_PORT + j);
                SendPacket(place, packet, size);
            }
        }
    }

    void GetRandomBytes(unsigned char *bytes, int size) override { PlatformRandomBytes(bytes, size); }

    void TellIntroduction()
    {
        const eNetIntroduction state = introduction.GetState();
        if (state == m_told)
            return;
        m_told = state;
        const char *const text = state == NET_INTRODUCTION_WAITING ? "no answer from the server"
                               : state == NET_INTRODUCTION_DONE ? (introduction.IsListing() ? "the server has sent its list" : introduction.IsAsking() ? "the server knows the game" : "signed in at the server")
                               : state == NET_INTRODUCTION_UNKNOWN ? "the server knows no game with this code"
                               : state == NET_INTRODUCTION_OTHER_NETWORK ? "one of the two has only IPv4 and the other one only IPv6, so it has to go through the server"
                               : state == NET_INTRODUCTION_FULL ? "the server takes no more games" : nullptr;
        if (text != nullptr)
            MyPrintf("Network: %s\n", text);
    }

    void PlayerCame(int player) override
    {
        bool isHost = false;
        for (int i = 0; i < session.GetPlayerCount(); i++) {
            if (session.GetPlayer(i).number == player)
                isHost = session.GetPlayer(i).isHost;
        }
        events.push_back({ PLAYER_CAME, player, isHost, player == session.GetOwnNumber(), {} });
    }

    void PlayerGone(int player) override { events.push_back({ PLAYER_GONE, player, false, false, {} }); }

    unsigned int   (*m_findDataSum)();      // until it has been called
    ePlatformReach   m_reach;
    cPlatformSocket *m_socket;
    cNetInbox        m_inbox;
    unsigned int     m_cameAt = 0;      // the packet that the session looks at
    char             m_onlyAt[256] = {};    // empty: everyone in the local networks
    sPlatformAddress m_places[MOST_PLACES] = {};    // of m_onlyAt, the first answer counts; port 0 = the usual ones
    int              m_placeCount = 0;
    char             m_server[256] = {};    // that introduces the players to each other; empty: none
    sPlatformAddress m_servers[MOST_PLACES] = {};
    int              m_serverCount = 0;
    bool             m_hasCode = false;
    unsigned char    m_code[NET_CODE_SIZE] = {};
    eNetIntroduction m_told = NET_INTRODUCTION_NONE;
    unsigned int     m_askedAt = 0;         // the server, for the first time
    bool             m_isAsked = false, m_saidSilent = false;
    bool             m_isJoiningPublic = false;
    unsigned int     m_joiningSince = 0;
    unsigned char    m_joining[NET_CODE_SIZE] = {};
    eNetEnd          m_publicEnd = NET_END_NONE;        // why a game from the list could not be joined
};

static const unsigned int NO_FRAME = 0xffffffffu;

void cNetFrames::Reset()
{
    for (unsigned int &frame : m_frames)
        frame = NO_FRAME;
    m_cursor = 0;
}

void cNetFrames::Add(unsigned int frame)
{
    m_frames[m_cursor] = frame;
    m_cursor = (m_cursor + 1) % 0x40;
}

bool cNetFrames::Has(unsigned int frame) const
{
    for (unsigned int known : m_frames) {
        if (known == frame)
            return true;
    }
    return false;
}

unsigned int cNetFrames::GetNewest() const
{
    unsigned int newest = 0;
    for (unsigned int frame : m_frames) {
        if (frame > newest && frame != NO_FRAME)
            newest = frame;
    }
    return newest;
}

void cNetworkManager::Initialise(void (*handler)(void *, int, int), ePlatformReach reach, unsigned int (*findDataSum)())
{
    Shutdown();
    m_messageHandler = handler;
    m_transport = new cNetworkTransport(reach, findDataSum);
}

void cNetworkManager::Shutdown()
{
    CloseSession();
    delete m_transport;
    m_transport = nullptr;
}

eNetEnd cNetworkManager::GetEnd() const { return m_transport != nullptr ? m_transport->GetEnd() : NET_END_NONE; }

void cNetworkManager::SearchOnlyAt(const char *name)
{
    if (m_transport != nullptr)
        m_transport->SearchOnlyAt(name);
}

void cNetworkManager::SetServer(const char *name)
{
    if (m_transport != nullptr)
        m_transport->SetServer(name);
}

bool cNetworkManager::HasServer() const { return m_transport != nullptr && m_transport->HasServer(); }
bool cNetworkManager::TellServerSilent() { return m_transport != nullptr && m_transport->TellServerSilent(); }

void cNetworkManager::SetGames(eNetGames games)
{
    CancelSessionEnumeration();
    if (m_transport == nullptr)
        return;
    m_transport->games = games;
    m_transport->listedCount = 0;
}

eNetGames cNetworkManager::GetGames() const { return m_transport != nullptr ? m_transport->games : NET_GAMES_BY_CODE; }

int cNetworkManager::SearchForCode(const char *text)
{
    unsigned char code[NET_CODE_SIZE];
    const bool isCode = NetCodeFromText(code, text);
    if (m_transport == nullptr || (!isCode && text[0] != 0))
        return 0;
    m_transport->SearchForCode(isCode ? code : nullptr);
    return 1;
}

int cNetworkManager::GetCode(char *text) const
{
    text[0] = 0;
    if (m_transport == nullptr || m_transport->session.GetState() != NET_SESSION_HOSTING)
        return 0;
    unsigned char key[NET_KEY_SIZE], code[NET_CODE_SIZE];
    NetPublicKey(key, m_transport->session.GetSecretKey());
    NetCode(code, key);
    NetCodeToText(text, code);
    return 1;
}

int cNetworkManager::EnumerateSessions()
{
    if (m_transport == nullptr || !m_transport->Open(false))
        return 0;
    if (m_transport->games == NET_GAMES_PUBLIC) {
        m_transport->ListPublic();
        return 1;
    }
    if (!m_transport->session.IsSearching()) {      // retail begins again every 5 seconds, with an empty list
        m_transport->FindPlaceToAsk();
        m_transport->AskForCode();
        m_transport->session.StartSearch(PlatformMilliseconds());
    }
    return 1;
}

void cNetworkManager::CancelSessionEnumeration()
{
    if (m_transport == nullptr)
        return;
    m_transport->session.StopSearch();
    if (m_transport->introduction.IsListing())
        m_transport->introduction.Stop();
    m_transport->ForgetSilence();
}

int cNetworkManager::GetSessions(cNetworkSessionDescription *out, int &count)
{
    const int room = count;
    count = 0;
    if (m_transport == nullptr)
        return 1;
    const cNetSession &session = m_transport->session;
    int wanted = 0;
    if (m_transport->games == NET_GAMES_PUBLIC) {
        wanted = m_transport->introduction.GetListedCount();
        for (; count < wanted && count < room && count < NET_MOST_GAMES; count++) {
            const sNetListed &listed = m_transport->introduction.GetListed(count);
            memset(&out[count], 0, sizeof(out[count]));
            static_assert(sizeof(listed.game.name) <= sizeof(out[count].name), "the name of a game with its 0 at the end");
            memcpy(out[count].name, listed.game.name, sizeof(listed.game.name));
            out[count].maxPlayers = listed.game.mostPlayers;
            out[count].currentPlayers = listed.game.players;
            m_transport->listedPublic[count] = listed;
        }
        m_transport->listedCount = count;
        return count >= wanted;
    }
    for (int i = 0; i < session.GetGameCount(); i++) {
        const sNetGame &game = session.GetGame(i);
        if (!m_transport->IsWanted(game))
            continue;
        wanted++;
        if (count == room)
            continue;
        cNetworkSessionDescription &description = out[count];
        memset(&description, 0, sizeof(description));
        static_assert(sizeof(game.name) <= sizeof(description.name), "the name of a game with its 0 at the end");
        memcpy(description.name, game.name, sizeof(game.name));
        description.maxPlayers = game.mostPlayers;
        description.currentPlayers = game.players;
        m_transport->listed[count++] = game;
    }
    m_transport->listedCount = count;
    return count >= wanted;
}

int cNetworkManager::CreateSession(const unsigned char *name)
{
    CloseSession();
    if (m_transport == nullptr || !m_transport->Open(true))
        return 0;
    char text[NET_NAME_SIZE] = {};
    for (int i = 0; i < NET_NAME_SIZE - 1 && name[i] != 0; i++)
        text[i] = (char)name[i];
    ServerIsReady(0);
    m_transport->session.Host(text, MOST_PLAYERS);
    m_transport->SignIn();
    char code[NET_CODE_TEXT];
    if (GetCode(code))
        MyPrintf("Network: the code of this game is %s\n", code);
    return 1;
}

int cNetworkManager::ConnectToSession(int index)
{
    CancelSessionEnumeration();
    if (m_transport == nullptr || index < 0 || index >= m_transport->listedCount)
        return 0;
    const sNetGame game = m_transport->listed[index];
    const sNetListed publicGame = m_transport->listedPublic[index];
    m_transport->Leave();
    ForgetSession();
    if (!m_transport->Open(false))
        return 0;
    if (m_transport->games == NET_GAMES_PUBLIC)
        m_transport->JoinPublic(publicGame);
    else
        m_transport->session.Join(game, PlatformMilliseconds());
    return 1;
}

// We leave by ourselves, so there is no call for the players who are gone with it.
void cNetworkManager::CloseSession()
{
    if (m_transport != nullptr)
        m_transport->Close();
    ForgetSession();
}

void cNetworkManager::ForgetSession()
{
    TellWaits();
    while (m_playerCount > 0)
        RemoveRecord(&m_players[m_playerCount - 1]);
    m_isInRace = false;
    m_race = 0;
    m_startDelay = 0;
    m_localGameId = 0;
    m_hostGameId = 0;
    m_stopGameId = 0;
    m_serverIsReady = 0;
}

void cNetworkManager::CloseClient() { CloseSession(); }
void cNetworkManager::CloseServer() { CloseSession(); }

void cNetworkManager::Dismiss(int gameId)
{
    if (m_transport != nullptr)
        m_transport->session.Dismiss(gameId);
}

void cNetworkManager::ServerIsReady(int ready)
{
    m_serverIsReady = ready;
    if (m_transport != nullptr)
        m_transport->session.SetLocked(ready == 0);
}

int cNetworkManager::GetConnectionStatus() const
{
    if (m_transport != nullptr && m_transport->IsJoiningPublic())
        return 1;
    if (m_transport == nullptr || m_transport->session.GetState() == NET_SESSION_NONE)
        return 0;
    return m_transport->session.GetState() == NET_SESSION_JOINING ? 1 : 2;
}

int cNetworkManager::TransmitMessage(const unsigned char *msg, int len, int type, int dest, unsigned int &tracker)
{
    unsigned char sent[NET_LONGEST_MESSAGE];
    tracker = ++m_lastTracker;
    if (GetConnectionStatus() != 2 || m_localGameId == 0)
        return TRANSMIT_FAILED;
    const int size = WriteNetMessage(msg, len, sent, sizeof(sent));
    if (size == 0)
        return TRANSMIT_FAILED;
    const bool toAll = (type & 8) != 0;
    if (!toAll && (type & 0x10) != 0)
        dest = m_hostGameId;
    const eNetDelivery delivery = (type & 1) != 0 ? NET_SURELY : NET_ONCE_AT_MOST;
    if (toAll ? (type & 0x40) == 0 : dest == m_localGameId)
        m_transport->TakeMessage(m_localGameId, sent, size);        // comes with the next Update like all others
    if (!toAll && dest == m_localGameId)
        return TRANSMIT_SENT;
    if (!toAll && dest == NET_EVERYONE)
        return TRANSMIT_FAILED;
    return m_transport->Send(toAll ? NET_EVERYONE : dest, sent, size, delivery) ? TRANSMIT_SENT : TRANSMIT_FAILED;
}

int cNetworkManager::Update()
{
    if (m_transport == nullptr)
        return 0;
    m_transport->Receive();
    HandleEvents();
    if (m_transport != nullptr)         // a handler may have ended it
        m_transport->Update();
    HandleEvents();
    return 1;
}

void cNetworkManager::KeepAlive()
{
    if (m_transport == nullptr)
        return;
    m_transport->Receive();
    m_transport->Update();
}

void cNetworkManager::HandleEvents()
{
    while (m_transport != nullptr && !m_transport->events.empty()) {
        const cNetworkTransport::sEvent event = std::move(m_transport->events.front());
        m_transport->events.pop_front();
        m_cameAt = event.cameAt;
        switch (event.kind) {
        case cNetworkTransport::PLAYER_CAME:
            AddPlayer(event.player, event.isHost, event.isLocal);
            break;
        case cNetworkTransport::PLAYER_GONE:
            RemovePlayer(event.player);
            break;
        case cNetworkTransport::MESSAGE:
            HandleMessage(event.player, event.message.data(), (int)event.message.size());
            break;
        }
    }
}

void cNetworkManager::HandleMessage(int sender, const unsigned char *sent, int size)
{
    int message[NET_LONGEST_MESSAGE / (int)sizeof(int)];
    const int length = ReadNetMessage(sent, size, message, sizeof(message));
    if (length == 0 || FindPlayer(sender) == nullptr)
        return;
    if (message[0] == NET_MESSAGE_CONTROLS) {
        sNetworkControlMessage controls;
        memcpy(&controls, message, sizeof(controls));
        ReceiveControlData(controls, sender);
    } else if (message[0] == NET_MESSAGE_REPEAT_CONTROLS) {
        SendRequestedControlData(message[2], (unsigned int)message[1], sender);
    } else if (m_messageHandler != nullptr) {
        m_messageHandler(message, length, sender);
    }
}

void cNetworkManager::GetActiveGameIDs(int *ids, int &outCount) const
{
    outCount = 0;
    for (int i = 0; i < m_playerCount; i++) {
        if (!m_players[i].hasGone)
            ids[outCount++] = m_players[i].gameId;
    }
}

cNetPlayerRecord *cNetworkManager::FindPlayer(int gameId)
{
    for (int i = 0; i < m_playerCount; i++) {
        if (m_players[i].gameId == gameId)
            return &m_players[i];
    }
    return nullptr;
}

const cNetPlayerRecord *cNetworkManager::FindPlayer(int gameId) const
{
    for (int i = 0; i < m_playerCount; i++) {
        if (m_players[i].gameId == gameId)
            return &m_players[i];
    }
    return nullptr;
}

const cNetPlayerRecord *cNetworkManager::FindPlayer(const cController *controller) const
{
    for (int i = 0; i < m_playerCount; i++) {
        if (controller != nullptr && m_players[i].controller == controller)
            return &m_players[i];
    }
    return nullptr;
}

void cNetworkManager::AddPlayer(int gameId, bool isHost, bool isLocal)
{
    if (m_playerCount == MOST_PLAYERS)
        return;
    cNetPlayerRecord &player = m_players[m_playerCount++];
    player.gameId = gameId;
    player.controller = nullptr;
    player.received.Reset();
    player.sent.Reset();
    player.hasGone = false;
    player.emptyFrom = NO_FRAME;
    if (isHost)
        m_hostGameId = gameId;
    if (isLocal)
        m_localGameId = gameId;
}

void cNetworkManager::RemovePlayer(int gameId)
{
    cNetPlayerRecord *player = FindPlayer(gameId);
    if (player == nullptr)
        return;
    unsigned int lastFrame = player->received.GetNewest();
    if (m_isInRace) {
        if (gameId == m_localGameId)        // the game is over, but not the race
            return;
        lastFrame = FindFirstMissing(*player);
        player->hasGone = true;
        m_meter.Gone((int)(player - m_players));
        if (m_localGameId == m_hostGameId)
            player->emptyFrom = lastFrame;
        else if (gameId == m_hostGameId)
            LoseHost();
    } else {
        RemoveRecord(player);
    }
    if (m_localGameId == gameId)
        m_localGameId = 0;
    else if (m_deadPlayerCallback != nullptr)
        m_deadPlayerCallback(gameId, lastFrame);
}

void cNetworkManager::RemoveRecord(cNetPlayerRecord *player)
{
    if (player->controller != nullptr) {        // it is for the player at this computer again
        const cControlLock lock(g_controlInterface);
        player->controller->f178 = 0;
    }
    m_playerCount--;
    for (; player < &m_players[m_playerCount]; player++)
        player[0] = player[1];
}

// Whoever uses a step has all inputs before it, and all of them come from the host. So there are none missing before the first one that the host
// does not have, counted from the one that it uses now.
unsigned int cNetworkManager::FindFirstMissing(const cNetPlayerRecord &player) const
{
    const cNetPlayerRecord *own = FindPlayer(m_localGameId);
    const unsigned int newest = own != nullptr ? own->sent.GetNewest() : 0;
    const unsigned int delay = (unsigned int)g_controlInterface->GetInputDelay();
    unsigned int frame = newest > delay ? newest - delay : 0;
    while (player.received.Has(frame))
        frame++;
    return frame;
}

// Without the host nobody hears of the others any more. The race goes on here alone.
void cNetworkManager::LoseHost()
{
    for (int i = 0; i < m_playerCount; i++) {
        cNetPlayerRecord &player = m_players[i];
        if (player.gameId == m_localGameId)
            continue;
        player.hasGone = true;
        if (player.emptyFrom == NO_FRAME)
            player.emptyFrom = FindFirstMissing(player);
    }
}

int cNetworkManager::FindStartDelay() const
{
    if (m_transport == nullptr)
        return 1;
    const unsigned int slowest = m_transport->session.GetSlowestRoundTrip();
    return cNetDelayMeter::For(slowest, m_playerCount > 2 ? slowest : 0);
}

void cNetworkManager::SetStartDelay(int delay)
{
    m_startDelay = delay;
    g_controlInterface->SetInputDelay(delay);
}

// The first one again: at the end of the last race not everybody has used the same inputs.
void cNetworkManager::BeginControlData(unsigned int race)
{
    TellWaits();
    m_isInRace = true;
    m_race = race;
    if (m_startDelay != 0)
        g_controlInterface->SetInputDelay(m_startDelay);
    m_meter.Reset(g_controlInterface->GetInputDelay());
    memset(m_delays, 0, sizeof(m_delays));
    m_nextDelay = 0;
    m_nextDelayAfter = 0;
    m_waitsToldAt = 0;
    m_heardStep = 0;
    MyPrintf("Network: the inputs count %d steps later\n", g_controlInterface->GetInputDelay());
    for (int i = 0; i < m_playerCount; i++) {
        m_players[i].received.Reset();
        m_players[i].sent.Reset();
    }
}

void cNetworkManager::EndControlData(int gameId, unsigned int frame)
{
    cNetPlayerRecord *player = FindPlayer(gameId);
    if (m_isInRace && player != nullptr && gameId != m_localGameId)
        player->emptyFrom = frame;
}

// For the log: with it one can tell a slow network from a slow computer.
void cNetworkManager::TellWaits()
{
    if (m_waits != 0)
        MyPrintf("Network: waited %u times for the inputs of the others, %u milliseconds in all, %u at most\n", m_waits, m_waited, m_longestWait);
    m_waits = m_waited = m_longestWait = 0;
}

unsigned char cNetworkManager::GetWantedDelay(unsigned int frame) const
{
    return m_delaySteps[frame % DELAYS] == frame ? m_delays[frame % DELAYS] : (unsigned char)0;
}

// If the delay gets shorter, one step of the inputs is left out, and if it gets longer, one is used twice: by everybody the same ones.
void cNetworkManager::BeginStep(unsigned int step)
{
    const unsigned int OFTEN = 900;     // steps, half a minute
    if (m_isInRace && step >= m_waitsToldAt + OFTEN) {
        m_waitsToldAt = step;
        TellWaits();
    }
    if (!m_isInRace || m_nextDelay == 0 || step <= m_nextDelayAfter)
        return;
    if (m_nextDelay != g_controlInterface->GetInputDelay()) {
        MyPrintf("Network: from step %u on the inputs count %d steps later\n", step, m_nextDelay);
        g_controlInterface->SetInputDelay(m_nextDelay);
    }
    m_nextDelay = 0;
}

bool cNetworkManager::HasSentInputs(unsigned int step) const
{
    const cNetPlayerRecord *own = FindPlayer(m_localGameId);
    return own != nullptr && own->sent.Has(step);
}

void cNetworkManager::UsedInputs(const cController *controller, unsigned int step, unsigned int frame)
{
    const cNetPlayerRecord *player = FindPlayer(controller);
    if (!m_isInRace || player == nullptr || player->gameId != m_hostGameId || frame >= player->emptyFrom || GetWantedDelay(frame) == 0)
        return;
    m_nextDelay = GetWantedDelay(frame);
    m_nextDelayAfter = step;
}

bool cNetworkManager::IsFrameEmpty(const cController *controller, unsigned int frame) const
{
    const cNetPlayerRecord *player = FindPlayer(controller);
    return player == nullptr || frame >= player->emptyFrom;
}

void cNetworkManager::RegisterController(int gameId, cController *controller)
{
    cNetPlayerRecord *player = FindPlayer(gameId);
    if (player == nullptr || controller == nullptr)
        return;
    player->controller = controller;
    const cControlLock lock(g_controlInterface);
    controller->f178 = gameId != m_localGameId;
}

void cNetworkManager::SetBroadcastingControlData(int isBroadcasting)
{
    m_stopGameId = 0;
    m_isBroadcasting = isBroadcasting;
    if (isBroadcasting)
        return;
    m_isInRace = false;
    for (int i = m_playerCount - 1; i >= 0; i--) {
        if (m_players[i].hasGone)
            RemoveRecord(&m_players[i]);
    }
}

void cNetworkManager::SendControlData(int gameId, const cControlData &data, unsigned int frame, int type, int dest)
{
    sNetworkControlMessage message;
    unsigned char bytes[sizeof(message)];
    unsigned int tracker;
    const cNetPlayerRecord *player = FindPlayer(gameId);
    const bool isHost = gameId == m_hostGameId;
    message.gameId = gameId;
    message.data = data;
    message.frame = frame;
    message.race = m_race;
    message.delays[0] = isHost ? GetWantedDelay(frame) : (unsigned char)1;
    for (unsigned int i = 1; i <= (unsigned int)NET_INPUTS_AGAIN && i <= frame && player != nullptr && player->controller != nullptr; i++) {
        const cNetFrames &known = gameId == m_localGameId ? player->sent : player->received;
        if (!known.Has(frame - i))
            continue;
        message.before[i - 1] = player->controller->dataBuffer[(frame - i) & 0x3fff];
        message.delays[i] = isHost ? GetWantedDelay(frame - i) : (unsigned char)1;
    }
    if (gameId == m_localGameId && m_heardStep != 0) {
        const unsigned int held = PlatformMilliseconds() - m_heardAt;
        message.heard = m_heardStep;
        message.held = (unsigned char)(held < NET_NOT_HELD ? held : NET_NOT_HELD);
    }
    memcpy(bytes, &message, sizeof(message));
    TransmitMessage(bytes, sizeof(bytes), type, dest, tracker);
}

// Sends our inputs of a step, once. The host also stops for a player who is further behind than the input delay.
void cNetworkManager::BroadcastControlData(cController * /*controller*/, cControlData &data, unsigned int frame)
{
    cNetPlayerRecord *own = FindPlayer(m_localGameId);
    if (own == nullptr || GetConnectionStatus() != 2)
        return;
    const bool isHost = m_localGameId == m_hostGameId;
    if (!own->sent.Has(frame)) {
        if (isHost) {
            m_delaySteps[frame % DELAYS] = frame;
            m_delays[frame % DELAYS] = (unsigned char)m_meter.Update();
            m_meter.Sent(frame, PlatformMilliseconds());
        }
        SendControlData(m_localGameId, data, frame, isHost ? 0x4a : 0x12, 0);
        own->sent.Add(frame);
        m_transport->Update();        // on their way now, not with the next step
    }
    if (!isHost)
        return;
    const unsigned int newest = own->sent.GetNewest();
    const unsigned int delay = (unsigned int)g_controlInterface->GetInputDelay();
    for (int i = 0; i < m_playerCount; i++) {
        const int gameId = m_players[i].gameId;
        const unsigned int received = m_players[i].received.GetNewest();
        if (gameId == m_hostGameId || m_players[i].hasGone || newest <= delay || received >= newest - delay)
            continue;
        StopForData(m_players[i].controller, received + 1);
        if (i >= m_playerCount || m_players[i].gameId != gameId)
            break;      // somebody has gone meanwhile; the next step looks after the others
    }
}

void cNetworkManager::RequestControlData(cController *controller, unsigned int frame)
{
    const cNetPlayerRecord *player = FindPlayer(controller);
    if (player == nullptr)
        return;
    // Retail asks the player, who may have gone. The host needs the step too, and has it at last when it goes on.
    const int message[3] = { NET_MESSAGE_REPEAT_CONTROLS, (int)frame, player->gameId };
    unsigned int tracker;
    TransmitMessage((const unsigned char *)message, sizeof(message), 2, m_localGameId == m_hostGameId ? player->gameId : m_hostGameId, tracker);
}

// Takes the inputs of a player. The host passes them on to everyone else.
void cNetworkManager::ReceiveControlData(const sNetworkControlMessage &message, int sender)
{
    cNetPlayerRecord *player = FindPlayer(message.gameId);
    if (player == nullptr || player->controller == nullptr || message.gameId == m_localGameId || message.race != m_race || message.frame >= player->emptyFrom
        || (sender != message.gameId && sender != m_hostGameId))        // nobody else speaks for a player
        return;
    if (message.gameId == m_hostGameId && message.frame > m_heardStep) {
        m_heardStep = message.frame;
        m_heardAt = m_cameAt;
    }
    if (m_localGameId == m_hostGameId)
        m_meter.Answered((int)(player - m_players), message.heard, message.held, m_cameAt);
    for (unsigned int i = NET_INPUTS_AGAIN; i > 0; i--) {
        if (i <= message.frame && message.delays[i] != 0 && !player->received.Has(message.frame - i))
            TakeControlData(*player, message.before[i - 1], message.frame - i, message.delays[i]);
    }
    TakeControlData(*player, message.data, message.frame, message.delays[0]);
}

void cNetworkManager::TakeControlData(cNetPlayerRecord &player, const cControlData &inputs, unsigned int frame, unsigned char delay)
{
    if (player.gameId == m_hostGameId) {
        if (delay == 0 || delay > NET_LONGEST_INPUT_DELAY)
            return;
        m_delaySteps[frame % DELAYS] = frame;
        m_delays[frame % DELAYS] = delay;
    }
    cControlData data = inputs;
    player.controller->AddNewData(data, frame, frame);
    if (!player.received.Has(frame))
        player.received.Add(frame);
    if (m_localGameId != m_hostGameId || player.sent.Has(frame))
        return;
    SendControlData(player.gameId, data, frame, 0x4a, 0);
    player.sent.Add(frame);
}

void cNetworkManager::SendRequestedControlData(int gameId, unsigned int frame, int sender)
{
    const cNetPlayerRecord *player = FindPlayer(gameId);
    if (player == nullptr || player->controller == nullptr)
        return;
    if (gameId == m_localGameId ? player->sent.GetNewest() < frame : m_localGameId != m_hostGameId || !player->received.Has(frame))
        return;
    // Not with GetData: it gives empty inputs for a step that this computer has not got to yet.
    SendControlData(gameId, player->controller->dataBuffer[frame & 0x3fff], frame, 2, sender);
}

int cNetworkManager::IsFrameAvailable(cController *controller, unsigned int frame) const
{
    const cNetPlayerRecord *player = FindPlayer(controller);
    return player == nullptr || frame >= player->emptyFrom || player->received.Has(frame);
}

void cNetworkManager::StopForData(cController *controller, unsigned int frame)
{
    const cNetPlayerRecord *player = FindPlayer(controller);
    if (player == nullptr || m_isLeaving)
        return;
    m_stopGameId = player->gameId;
    g_controlInterface->SetPaused(1);
    const unsigned int since = PlatformMilliseconds();
    unsigned int askedAt = since - ASK_AGAIN;
    // It ends at the latest when the session takes this player as lost, and the host has said from which step on nothing comes any more.
    while (m_stopGameId != 0 && !IsFrameAvailable(controller, frame)) {
        if (PlatformMilliseconds() - askedAt >= ASK_AGAIN) {
            RequestControlData(controller, frame);
            askedAt = PlatformMilliseconds();
        }
        if (m_heldCallback != nullptr && m_heldCallback() == 0) {
            m_isLeaving = true;
            break;
        }
        Update();
        if (m_transport != nullptr && m_stopGameId != 0 && !IsFrameAvailable(controller, frame))
            m_transport->Wait(5);
    }
    m_stopGameId = 0;
    g_controlInterface->SetPaused(0);
    g_controlInterface->AlignInputFrames();
    const unsigned int waited = PlatformMilliseconds() - since;
    m_waits++;
    m_waited += waited;
    if (waited > m_longestWait)
        m_longestWait = waited;
}
