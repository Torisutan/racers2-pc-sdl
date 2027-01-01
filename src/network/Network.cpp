// Network.cpp -- include/NetworkManager.h. The class, its functions and what they do for the game are those of retail; the connections are
// the port's.
#include "NetworkManager.h"
#include <algorithm>
#include <atomic>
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
#include "NetRoom.h"
#include "PS2Network.h"
#include "PlatformThread.h"
#include "PlatformTime.h"
#include "SystemVector.h"

cNetworkManager  NetworkManager;
cNetworkManager *gpNetworkManager = &NetworkManager;

static const unsigned short FIRST_PORT = 2302;      // where a host can be found; the next one if another program has it
static const int            PORTS = 4;
static const int            MOST_NETWORKS = 16;
static const int            MOST_PLACES = 8;       // addresses of one name
static const int            MOST_PACKETS = 1000;    // in one Update, so that nobody can hold up the game with packets
static const unsigned int   LONGEST_REST = 10;      // milliseconds: then the thread of a race looks again
static const unsigned int   JOIN_PUBLIC = 20000;    // milliseconds: until then a game from the list has to answer
static const unsigned int   SERVER_SILENT_AFTER = 6000;
static const unsigned int   NOT_LISTED = 3000;      // or the server has to know it
static const unsigned int ROOM_SILENT = 3000;       // milliseconds without an answer: no server, or an old one
static const size_t         MOST_WAITING = 1000;    // messages without room

static_assert(NET_LISTED_NAME_SIZE == NET_NAME_SIZE, "a game has one name");
static_assert(NET_LONGEST_MESSAGE <= NET_LONGEST_DATA, "every message of the game fits into one of the session");

// The session with its socket. What happens in it waits here until the manager can take it, because the game answers with calls that the
// session does not allow at that moment.
// In a race a thread of its own takes the packets, closes the steps and reads our inputs just before they go out, whatever the picture does. So all that
// can happen in a race is done with the lock, and what is kept has its memory from the system.
struct cNetworkTransport final : private cNetSessionUser, private cNetIntroductionUser {
    enum eEvent { PLAYER_CAME, PLAYER_GONE, HOST_CHANGED, MESSAGE };
    struct sEvent {
        eEvent                     kind;
        int                        player;
        bool                       isHost, isLocal;     // PLAYER_CAME
        cSystemVector<unsigned char> message;
    };
    typedef std::deque<sEvent, cSystemMemory<sEvent>> cEvents;

    cNetworkTransport(ePlatformReach reach, unsigned int (*findDataSum)()) : session(*this, 0), introduction(*this), m_findDataSum(findDataSum), m_reach(reach), m_socket(0) {}
    ~cNetworkTransport()
    {
        Close();
        PlatformDestroySignal(m_stepCame);
        PlatformDestroyLock(m_lock);
    }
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
        StopRace();
        session.Leave();
        session.StopSearch();
        introduction.Stop();
        m_isJoiningPublic = m_isOpeningRoom = false;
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

    // A public game: in a room of the server if it has one, else on this computer.
    void OpenPublic(const char *name)
    {
        static const unsigned char ANY[NET_CODE_SIZE] = {};
        snprintf(m_roomName, sizeof(m_roomName), "%s", name);
        if (!FindServer()) {
            HostHere();
            return;
        }
        m_isOpeningRoom = true;
        m_joiningSince = PlatformMilliseconds();
        introduction.StartAsking(m_servers, m_serverCount, ANY, m_joiningSince);
    }

    void HostHere()
    {
        Leave();
        session.Host(m_roomName, NET_MOST_PLAYERS);
        SignIn();
    }

    bool JoinRoom()
    {
        sNetGame game = {};
        if (!introduction.GetRoom(game.address, game.key, game.ticket))
            return false;
        const bool isOpening = m_isOpeningRoom;
        Leave();
        m_isOpeningRoom = isOpening;
        session.Join(game, PlatformMilliseconds());
        return true;
    }

    void UpdateRoom()
    {
        if (!m_isOpeningRoom)
            return;
        if (session.GetState() == NET_SESSION_JOINED) {
            if (session.GetPlayerCount() == 0 || !session.IsRoom() || !IsOwnGame())
                return;                 // the server says next who chooses the race
            session.NameRoom(m_roomName, true);
            m_isOpeningRoom = false;
            MyPrintf("Network: the race runs on the server\n");
        } else if (session.GetState() == NET_SESSION_NONE) {
            const eNetIntroduction state = introduction.GetState();
            const bool hasAsked = introduction.IsAsking();
            if (hasAsked && JoinRoom())
                return;
            if (!hasAsked || state == NET_INTRODUCTION_UNKNOWN || PlatformMilliseconds() - m_joiningSince >= ROOM_SILENT) {
                MyPrintf("Network: the server has no room, so this computer is the host\n");
                HostHere();
            }
        }
    }

    bool IsOwnGame() const
    {
        for (int i = 0; i < session.GetPlayerCount(); i++) {
            if (session.GetPlayer(i).isHost && session.GetPlayer(i).number == session.GetOwnNumber())
                return true;
        }
        return false;
    }

    void UpdatePublic()
    {
        UpdateRoom();
        if (games == NET_GAMES_PUBLIC && session.GetState() == NET_SESSION_HOSTING) {
            sNetListing own = { session.GetDataSum(), session.GetPlayerCount(), session.GetMostPlayers(), {} };
            memcpy(own.name, session.GetName(), sizeof(own.name));
            introduction.Offer(session.IsLocked() ? nullptr : &own);
        }
        if (!m_isJoiningPublic)
            return;
        const unsigned int now = PlatformMilliseconds();
        if (JoinRoom())
            return;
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

    bool    IsJoiningPublic() const { return m_isJoiningPublic || m_isOpeningRoom; }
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
        waiting.push_back({ MESSAGE, to, false, false, cSystemVector<unsigned char>(message, message + size) });
        return true;
    }

    void Update()
    {
        while (!waiting.empty() && !session.MustWait((int)waiting.front().message.size())) {
            const sEvent next = std::move(waiting.front());
            waiting.pop_front();
            session.Send(next.player, next.message.data(), (int)next.message.size(), NET_SURELY);     // 0: that player has gone
        }
        if (m_isRacing && m_thread == 0)
            UpdateRace();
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
        if (size > 0 && (message[0] == NET_STEP_INPUTS || message[0] == NET_STEP_CLOSED)) {     // never one for the game
            if (m_isRacing && m_isClosing && message[0] == NET_STEP_INPUTS)
                m_stepServer.steps.Take(FindPlace(from), message, size, m_cameAt);
            else if (m_isRacing && !m_isHost && from == m_closerId)
                m_stepClient.steps.Take(message, size, m_cameAt);
            return;
        }
        events.push_back({ MESSAGE, from, false, false, cSystemVector<unsigned char>(message, message + size) });
    }

    // In a room the server closes the steps, else the host.
    void BeginRace(unsigned int race, const int *ids, int count, int ownId, int hostId)
    {
        StopRace();
        m_raceNumber = race;
        m_idCount = count;
        memcpy(m_ids, ids, (size_t)count * sizeof(ids[0]));
        m_closerId = session.IsRoom() ? NET_ROOM : hostId;
        m_isHost = ownId == m_closerId;
        m_isClosing = false;
        m_isDriving = false;
        m_stepClient.steps.Start(FindPlace(ownId), race, session.GetSlowestRoundTrip());
        session.SetPatient(true);
        m_isRacing = true;
        m_mustStop = false;
        m_thread = PlatformStartThread(Run, this, "network race", PRIORITY_HIGH);
        if (m_thread == 0)
            MyPrintf("Network: no thread for the race\n");      // Update does it with each picture then
    }

    // The host. Step 0 is closed now, in a room when the server hears of it.
    void CloseSteps(const int *present, int count)
    {
        const cHold hold(this);
        if (m_isRacing && m_closerId == NET_ROOM) {
            bool arePresent[NET_MOST_PLAYERS];
            for (int place = 0; place < m_idCount; place++)
                arePresent[place] = std::find(present, present + count, m_ids[place]) != present + count;
            unsigned char message[NET_BEGIN_SIZE];
            Send(NET_ROOM, message, WriteNetStepBegin(message, m_raceNumber, m_ids, arePresent, m_idCount), NET_SURELY);
            return;
        }
        if (!m_isRacing || !m_isHost || m_isClosing)
            return;
        m_stepServer.steps.Start(m_raceNumber, PlatformMilliseconds());
        for (int place = 0; place < m_idCount; place++) {
            m_stepServer.steps.Join(place);
            if (std::find(present, present + count, m_ids[place]) == present + count)       // has left while the level was loaded
                m_stepServer.steps.Leave(place);
        }
        m_isClosing = true;
        UpdateRace();
    }

    void StopRace()
    {
        m_mustStop = true;
        PlatformJoinThread(m_thread);
        m_thread = 0;
        m_isRacing = false;
        session.SetPatient(false);
    }

    void SetController(const cController *controller)
    {
        const cHold hold(this);
        m_controller = controller;
    }

    bool GetStep(unsigned int step, sClosedStep &inputs)
    {
        const cHold hold(this);
        if (!m_stepClient.steps.Has(step))
            return false;
        inputs = m_stepClient.steps.Get(step);
        return true;
    }

    // Returns how many steps have come that the game has not calculated yet.
    unsigned int Played(unsigned int before)
    {
        const cHold hold(this);
        m_stepClient.steps.Played(before);
        return m_stepClient.steps.GetWanted() - before;
    }

    void GoOnAlone(const cControlData &inputs)
    {
        const cHold hold(this);
        m_stepClient.steps.GoOnAlone(inputs);
    }

    bool GetClock(cStepClock &clock)
    {
        const cHold hold(this);
        clock = m_stepClient.steps.GetClock();
        return m_stepClient.steps.HasBegun();
    }

    void SetDriving(bool isDriving) { m_isDriving = isDriving; }

    void WaitForStep()
    {
        if (m_thread != 0)
            PlatformWaitFor(m_stepCame, 5);
        else
            Wait(5);
    }

    // As long as it lives nobody else changes anything here. Not to be held while the handlers of the game run or the thread is stopped.
    class cHold {
    public:
        explicit cHold(const cNetworkTransport *transport) : m_lock(transport != nullptr ? transport->m_lock : nullptr) { if (m_lock != nullptr) PlatformLock(m_lock); }
        ~cHold() { if (m_lock != nullptr) PlatformUnlock(m_lock); }
        cHold(const cHold &) = delete;
        cHold &operator=(const cHold &) = delete;

    private:
        cPlatformLock *m_lock;
    };

    cNetSession        session;
    cNetIntroduction   introduction;
    cEvents            events;
    cEvents            waiting;
    sNetGame           listed[NET_MOST_GAMES] = {};     // the games that GetSessions gave out
    int                listedCount = 0;
    eNetGames          games = NET_GAMES_BY_CODE;
    sNetListed         listedPublic[NET_MOST_GAMES] = {};       // the same for public ones

private:
    struct sServerSide final : cStepPacketUser {
        explicit sServerSide(cNetworkTransport &owner) : transport(owner), steps(*this) {}
        void SendStepPacket(int place, const unsigned char *packet, int size) override
        {
            if (transport.m_ids[place] == transport.m_closerId)
                transport.m_stepClient.steps.Take(packet, size, PlatformMilliseconds());
            else
                transport.session.Send(transport.m_ids[place], packet, size, NET_ONCE_AT_MOST);
        }
        cNetworkTransport &transport;
        cStepServer        steps;
    };
    struct sClientSide final : cStepPacketUser {
        explicit sClientSide(cNetworkTransport &owner) : transport(owner), steps(*this) {}
        void SendStepPacket(int place, const unsigned char *packet, int size) override
        {
            if (transport.m_isHost)
                transport.m_stepServer.steps.Take(place, packet, size, PlatformMilliseconds());
            else
                transport.session.Send(transport.m_closerId, packet, size, NET_ONCE_AT_MOST);
        }
        cNetworkTransport &transport;
        cStepClient        steps;
    };

    int FindPlace(int id) const
    {
        for (int i = 0; i < m_idCount; i++) {
            if (m_ids[i] == id)
                return i;
        }
        return -1;
    }

    // Returns the milliseconds until there is something to do.
    unsigned int UpdateRace()
    {
        const unsigned int now = PlatformMilliseconds(), had = m_stepClient.steps.GetWanted();
        if (m_isClosing && !m_stepClient.steps.IsFull())     // a host whose game is far too slow holds the race up, else it would never get its own steps
            m_stepServer.steps.Update(now);
        unsigned int step;
        while (m_stepClient.steps.MustSend(now, step))
            m_stepClient.steps.Send(m_isDriving ? g_controlInterface->ReadNow(m_controller) : cControlData(), now);
        m_stepClient.steps.Update(now);
        for (int i = 0; m_isClosing && i < m_idCount; i++) {
            if (m_stepServer.steps.IsLost(i))
                session.Dismiss(m_ids[i]);
        }
        if (m_stepClient.steps.GetWanted() != had || m_stepClient.steps.GetWanted() != m_toldStep)
            PlatformSignal(m_stepCame);
        m_toldStep = m_stepClient.steps.GetWanted();
        const unsigned int wait = m_stepClient.steps.GetWait(now);
        return m_isClosing ? std::min(wait, m_stepServer.steps.GetWait(now)) : wait;
    }

    static void Run(void *data)
    {
        cNetworkTransport &transport = *static_cast<cNetworkTransport *>(data);
        unsigned int wait = 0;
        while (!transport.m_mustStop) {
            transport.m_inbox.Wait(std::min(wait, LONGEST_REST));
            const cHold hold(&transport);
            transport.Receive();
            wait = transport.UpdateRace();
            transport.session.Update(PlatformMilliseconds());
        }
    }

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
        const char *const text = state == NET_INTRODUCTION_WAITING ? "waiting for the server to answer"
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

    void HostChanged(int player) override { events.push_back({ HOST_CHANGED, player, true, player == session.GetOwnNumber(), {} }); }

    void PlayerGone(int player) override
    {
        if (m_isClosing)
            m_stepServer.steps.Leave(FindPlace(player));
        events.push_back({ PLAYER_GONE, player, false, false, {} });
    }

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
    bool             m_isJoiningPublic = false, m_isOpeningRoom = false;
    char             m_roomName[NET_NAME_SIZE] = {};
    unsigned int     m_joiningSince = 0;
    unsigned char    m_joining[NET_CODE_SIZE] = {};
    eNetEnd          m_publicEnd = NET_END_NONE;        // why a game from the list could not be joined

    // The race. The thread is not there without one.
    cPlatformLock     *m_lock = PlatformCreateLock();
    cPlatformSignal   *m_stepCame = PlatformCreateSignal();
    cPlatformThread   *m_thread = nullptr;
    std::atomic<bool>  m_mustStop{ false };
    std::atomic<bool>  m_isDriving{ false };
    bool               m_isRacing = false, m_isHost = false, m_isClosing = false;
    unsigned int       m_raceNumber = 0, m_toldStep = 0;
    int                m_ids[NET_MOST_PLAYERS] = {};        // GameIDs, by the place in the steps
    int                m_idCount = 0, m_closerId = 0;       // who closes the steps
    const cController *m_controller = nullptr;              // our own
    sServerSide        m_stepServer{ *this };
    sClientSide        m_stepClient{ *this };
};

typedef cNetworkTransport::cHold cHold;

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

eNetEnd cNetworkManager::GetEnd() const
{
    const cHold hold(m_transport);
    return m_transport != nullptr ? m_transport->GetEnd() : NET_END_NONE;
}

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
    const cHold hold(m_transport);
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
    if (m_transport == nullptr)
        return 0;
    const bool isPublic = m_transport->games == NET_GAMES_PUBLIC && m_transport->HasServer();
    if (!m_transport->Open(true) && !(isPublic && m_transport->Open(false)))       // the others hear of a public game from the server, so it can have any port
        return 0;
    char text[NET_NAME_SIZE] = {};
    for (int i = 0; i < NET_NAME_SIZE - 1 && name[i] != 0; i++)
        text[i] = (char)name[i];
    ServerIsReady(0);
    if (isPublic) {
        m_transport->OpenPublic(text);
        return 1;
    }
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
    if (m_transport != nullptr)
        m_transport->StopRace();
    while (m_playerCount > 0)
        RemoveRecord(&m_players[m_playerCount - 1]);
    m_isInRace = false;
    m_localGameId = 0;
    m_hostGameId = 0;
    m_serverIsReady = 0;
}

bool cNetworkManager::IsRoom() const
{
    const cHold hold(m_transport);
    return m_transport != nullptr && m_transport->session.IsRoom();
}

void cNetworkManager::CloseClient() { CloseSession(); }
void cNetworkManager::CloseServer() { CloseSession(); }

void cNetworkManager::Dismiss(int gameId)
{
    const cHold hold(m_transport);
    if (m_transport != nullptr)
        m_transport->session.Dismiss(gameId);
}

void cNetworkManager::ServerIsReady(int ready)
{
    const cHold hold(m_transport);
    m_serverIsReady = ready;
    if (m_transport != nullptr)
        m_transport->session.SetLocked(ready == 0);
}

int cNetworkManager::GetConnectionStatus() const
{
    const cHold hold(m_transport);
    if (m_transport != nullptr && m_transport->IsJoiningPublic())
        return 1;
    if (m_transport == nullptr || m_transport->session.GetState() == NET_SESSION_NONE)
        return 0;
    return m_transport->session.GetState() == NET_SESSION_JOINING ? 1 : 2;
}

int cNetworkManager::TransmitMessage(const unsigned char *msg, int len, int type, int dest, unsigned int &tracker)
{
    const cHold hold(m_transport);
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
    KeepAlive();
    HandleEvents();
    if (m_transport != nullptr) {       // a handler may have ended it
        const cHold hold(m_transport);
        m_transport->Update();
    }
    HandleEvents();
    return 1;
}

void cNetworkManager::KeepAlive()
{
    if (m_transport == nullptr)
        return;
    const cHold hold(m_transport);
    m_transport->Receive();
    m_transport->Update();
}

void cNetworkManager::HandleEvents()
{
    while (m_transport != nullptr) {
        cNetworkTransport::sEvent event;
        {
            const cHold hold(m_transport);
            if (m_transport->events.empty())
                return;
            event = std::move(m_transport->events.front());
            m_transport->events.pop_front();
        }
        switch (event.kind) {
        case cNetworkTransport::PLAYER_CAME:
            AddPlayer(event.player, event.isHost, event.isLocal);
            break;
        case cNetworkTransport::PLAYER_GONE:
            RemovePlayer(event.player);
            break;
        case cNetworkTransport::HOST_CHANGED:
            m_hostGameId = event.player;
            if (m_hostCallback != nullptr)
                m_hostCallback();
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
    if (length != 0 && FindPlayer(sender) != nullptr && m_messageHandler != nullptr)
        m_messageHandler(message, length, sender);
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
    player.hasGone = false;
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
    if (m_isInRace) {
        // The game may be over, but not the race. In a room it goes on without the host, but not without the server.
        if (gameId != m_localGameId)
            player->hasGone = true;
        if (gameId == (m_isInRoom ? m_localGameId : m_hostGameId))
            LoseHost();
    } else {
        RemoveRecord(player);
    }
}

void cNetworkManager::RemoveRecord(cNetPlayerRecord *player)
{
    if (player->controller != nullptr) {        // it is for the player at this computer again
        const cControlLock lock(g_controlInterface);
        player->controller->f178 = 0;
    }
    if (player->gameId == m_localGameId)
        m_localGameId = 0;
    m_playerCount--;
    for (; player < &m_players[m_playerCount]; player++)
        player[0] = player[1];
}

// Without the host nobody hears of the others any more. The race goes on here alone, after the last step that has come.
void cNetworkManager::LoseHost()
{
    for (int i = 0; i < m_playerCount; i++)
        m_players[i].hasGone = m_players[i].gameId != m_localGameId;
    m_transport->StopRace();
    m_isAlone = true;
}

void cNetworkManager::BeginControlData(unsigned int race, const int *ids, int count)
{
    TellWaits();
    m_isInRace = true;
    m_isAlone = false;
    m_isInRoom = IsRoom();
    m_placeCount = std::min(count, MOST_PLAYERS);
    std::copy(ids, ids + m_placeCount, m_places);
    m_begunStep = m_step = 0;
    if (m_transport != nullptr)
        m_transport->BeginRace(race, m_places, m_placeCount, m_localGameId, m_hostGameId);
}

// For the log: with it one can tell a slow network from a slow computer.
void cNetworkManager::TellWaits()
{
    if (m_waits != 0)
        MyPrintf("Network: waited %u times for our own connection, %u milliseconds in all, %u at most\n", m_waits, m_waited, m_longestWait);
    m_waits = m_waited = m_longestWait = 0;
}

void cNetworkManager::BeginStep(unsigned int step)
{
    const unsigned int OFTEN = 900, MUCH = 30;      // steps: half a minute, a second
    cStepClock clock;
    if (m_begunStep == step + 1 || m_transport == nullptr || !m_transport->GetClock(clock))
        return;
    m_begunStep = step + 1;
    g_controlInterface->FollowTime(step, clock.PlayAt(step));
    if (step % OFTEN != 90)             // not at once: the first steps say little
        return;
    TellWaits();
    if (!m_isAlone)
        MyPrintf("Network: step %u, the inputs count %d milliseconds later\n", step, clock.GetDelay());
    if (!m_isAlone && m_behind >= MUCH)
        MyPrintf("Network: this computer is %u steps behind the race\n", m_behind);
}

void cNetworkManager::CountWait(unsigned int waited)
{
    if (waited == 0)
        return;
    m_waits++;
    m_waited += waited;
    m_longestWait = std::max(m_longestWait, waited);
}

// Short waits end as soon as the packet is there. In a long one the pictures go on, so it comes back here with each.
unsigned int cNetworkManager::WaitForNextStep()
{
    const unsigned int AT_ONCE = 100, EACH_PICTURE = 5;     // milliseconds
    const unsigned int since = PlatformMilliseconds();
    sClosedStep inputs;
    bool isMissing;
    while ((isMissing = m_isBroadcasting && m_isInRace && !m_isAlone && m_step != 0 && m_transport != nullptr && !m_transport->GetStep(m_step, inputs))) {
        if (!m_isHeld) {
            m_isHeld = true;
            m_heldSince = since;
        }
        const unsigned int now = PlatformMilliseconds();
        if (now - m_heldSince >= AT_ONCE && now - since >= EACH_PICTURE)
            return now - m_heldSince;
        m_transport->WaitForStep();
        Update();
    }
    if (m_isHeld)
        CountWait(PlatformMilliseconds() - m_heldSince);
    m_isHeld = false;
    return 0;
}

bool cNetworkManager::WaitForStep(unsigned int step)
{
    if (m_step == step + 1)
        return true;
    const unsigned int since = PlatformMilliseconds();
    bool hasWaited = false;
    while (m_isInRace && m_transport != nullptr && !m_transport->GetStep(step, m_inputs)) {
        if (m_isLeaving)
            return false;
        if (m_isAlone) {
            m_transport->GoOnAlone(g_controlInterface->ReadNow(m_ownController));
            continue;
        }
        if (hasWaited)
            m_transport->WaitForStep();
        hasWaited = true;
        // It ends at the latest when the session takes the host as lost.
        if (m_heldCallback != nullptr && m_heldCallback() == 0)
            m_isLeaving = true;
        else
            Update();
    }
    if (!m_isInRace || m_transport == nullptr)
        return false;
    m_step = step + 1;
    m_behind = m_transport->Played(m_step);
    const unsigned int waited = PlatformMilliseconds() - since;
    if (hasWaited)
        CountWait(waited);
    return true;
}

bool cNetworkManager::IsRacing(const cController *controller) const
{
    return m_isBroadcasting && m_isInRace && FindPlayer(controller) != nullptr;
}

const cControlData &cNetworkManager::ReadStep(const cController *controller, unsigned int step)
{
    static const cControlData none;
    const cNetPlayerRecord *player = FindPlayer(controller);
    const int gameId = player != nullptr ? player->gameId : 0;
    KeepInStep(step);
    if (m_step != step + 1)
        return none;
    for (int i = 0; i < m_placeCount; i++) {
        if (m_places[i] == gameId)
            return m_inputs.inputs[i];
    }
    return none;
}

void cNetworkManager::KeepInStep(unsigned int step)
{
    if (m_isBroadcasting && WaitForStep(step))
        BeginStep(step);
}

void cNetworkManager::SetDriving(bool isDriving) const
{
    if (m_transport != nullptr)
        m_transport->SetDriving(isDriving);
}

bool cNetworkManager::HasLeft(int gameId, unsigned int step) { return IsFrom(STEP_GONE, gameId, step); }
bool cNetworkManager::IsAbsent(int gameId, unsigned int step) { return m_isBroadcasting && IsFrom(STEP_ABSENT, gameId, step); }

bool cNetworkManager::IsFrom(eStepSource source, int gameId, unsigned int step)
{
    sClosedStep inputs;
    if (!m_isInRace || m_transport == nullptr || !m_transport->GetStep(step, inputs))
        return false;
    for (int i = 0; i < m_placeCount; i++) {
        if (m_places[i] == gameId)
            return inputs.sources[i] == source;
    }
    return false;
}

void cNetworkManager::RegisterController(int gameId, cController *controller)
{
    cNetPlayerRecord *player = FindPlayer(gameId);
    if (player == nullptr || controller == nullptr)
        return;
    player->controller = controller;
    if (gameId == m_localGameId) {
        m_ownController = controller;
        if (m_transport != nullptr)
            m_transport->SetController(controller);
    }
    const cControlLock lock(g_controlInterface);
    controller->f178 = gameId != m_localGameId;
}

void cNetworkManager::SetBroadcastingControlData(int isBroadcasting)
{
    m_isBroadcasting = isBroadcasting;
    if (isBroadcasting) {
        int ids[MOST_PLAYERS], count;
        GetActiveGameIDs(ids, count);
        if (m_isInRace && m_transport != nullptr && m_localGameId == m_hostGameId)
            m_transport->CloseSteps(ids, count);
        return;
    }
    if (m_transport != nullptr)
        m_transport->StopRace();
    m_isInRace = false;
    for (int i = m_playerCount - 1; i >= 0; i--) {
        if (m_players[i].hasGone)
            RemoveRecord(&m_players[i]);
    }
}
