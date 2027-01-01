// The server that introduces players over the internet to each other (include/NetServer.h, docs/INTERNET.md). It needs no files of the game.
//   racers2-server [port [relay [rooms]]], racers2-server --version
// `relay`: kilobytes per second that it may pass on for players who cannot reach each other; 0 = none.
// `rooms`: so many races at once can run on the server itself (include/NetRooms.h); 0 = none.
#include <chrono>
#include <csignal>
#include <memory>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "NetServer.h"
#include "PlatformNetwork.h"

static volatile std::sig_atomic_t mustEnd = 0;
extern "C" {
static void End(int) { mustEnd = 1; }
}

static unsigned int Milliseconds()
{
    using namespace std::chrono;
    return (unsigned int)(duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count() & 0xffffffff);
}

struct cSender final : cNetServerUser, cNetRoomUser {
    cPlatformSocket *const socket;

    explicit cSender(cPlatformSocket *socket_) : socket(socket_) {}
    void SendPacket(const sPlatformAddress &to, const unsigned char *packet, int size) override { PlatformSendPacket(socket, to, packet, size); }
    void GetRandomBytes(unsigned char *bytes, int size) override { PlatformRandomBytes(bytes, size); }
};

static bool ReadNumber(const char *text, long least, long most, long &number)
{
    char *end = 0;
    number = strtol(text, &end, 10);
    return end != text && *end == 0 && number >= least && number <= most;
}

int main(int argc, char **argv)
{
    printf("racers2-server %s, for games with network version %d\n", LR2_SERVER_VERSION, NET_PROTOCOL);
    if (argc == 2 && strcmp(argv[1], "--version") == 0)
        return 0;
    long port = NET_SERVER_PORT, relay = 1000, rooms = 16;
    if (argc > 4 || (argc > 1 && !ReadNumber(argv[1], 1, 65535, port)) || (argc > 2 && !ReadNumber(argv[2], 0, 1000000, relay)) || (argc > 3 && !ReadNumber(argv[3], 0, 256, rooms))) {
        fprintf(stderr, "racers2-server [port [relay [rooms]]]\nport: %d if it is left out\nrelay: kilobytes per second passed on for players who cannot reach each other, 0 = none, 1000 if it is left out\n"
                        "rooms: races that can run on this server at once, 0 = none, 16 if it is left out\n",
                NET_SERVER_PORT);
        return 2;
    }
    cPlatformSocket *socket = PlatformOpenSocket((unsigned short)port, REACH_NETWORK);
    if (!socket) {
        fprintf(stderr, "Port %ld is taken, or there is no network\n", port);
        return 1;
    }
    unsigned char secret[NET_KEY_SIZE];
    PlatformRandomBytes(secret, sizeof(secret));
    cSender sender(socket);
    cNetRooms races(sender, (int)rooms);
    const std::unique_ptr<cNetServer> server(new cNetServer(sender, secret, (unsigned int)relay, Milliseconds(), &races));
    printf("Listening on port %ld, %ld rooms\n", port, rooms);
    fflush(stdout);
    // It says how many games there are, but writes nobody's address down.
    std::signal(SIGINT, End);
    std::signal(SIGTERM, End);
    const unsigned int LOOK_AGAIN = 100;        // milliseconds
    unsigned int lookedAt = Milliseconds();
    for (int told = 0, toldPublic = 0, toldRelays = 0, toldPlayers = 0; mustEnd == 0;) {
        PlatformWaitForPacket(socket, races.GetWait(Milliseconds()));
        sPlatformAddress from;
        unsigned char packet[PLATFORM_PACKET_SIZE];
        int size;
        for (int i = 0; i < 1000 && (size = PlatformReceivePacket(socket, from, packet, sizeof(packet))) >= 0; i++)
            if (!races.TakePacket(from, packet, size, Milliseconds()))
                server->TakePacket(from, packet, size, Milliseconds());
        races.Update(Milliseconds());
        // The long tables only now and then: with many races a packet comes every millisecond.
        if (Milliseconds() - lookedAt < LOOK_AGAIN)
            continue;
        lookedAt = Milliseconds();
        server->Update(lookedAt);
        const int count = server->GetHostCount(), publicGames = server->GetPublicCount(), relays = server->GetRelayCount(), players = races.GetPlayerCount();
        if (count != told || publicGames != toldPublic || relays != toldRelays || players != toldPlayers) {
            printf("Hosts: %d, public games: %d, relayed guests: %d, rooms: %d with %d players\n", count, publicGames, relays, races.GetUsedCount(), players);
            fflush(stdout);
        }
        told = count;
        toldPublic = publicGames;
        toldRelays = relays;
        toldPlayers = players;
    }
    races.Close();          // the players hear of it at once, and go on alone
    puts("The server ends");
    PlatformCloseSocket(socket);
    return 0;
}
