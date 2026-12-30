// The server that introduces players over the internet to each other (include/NetServer.h, docs/INTERNET.md). It needs no files of the game.
//   racers2-server [port [relay]], racers2-server --version
// `relay`: kilobytes per second that it may pass on for players who cannot reach each other; 0 = none.
#include <chrono>
#include <memory>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "NetServer.h"
#include "PlatformNetwork.h"

static unsigned int Milliseconds()
{
    using namespace std::chrono;
    return (unsigned int)(duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count() & 0xffffffff);
}

struct cSender final : cNetServerUser {
    cPlatformSocket *const socket;

    explicit cSender(cPlatformSocket *socket_) : socket(socket_) {}
    void SendPacket(const sPlatformAddress &to, const unsigned char *packet, int size) override { PlatformSendPacket(socket, to, packet, size); }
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
    long port = NET_SERVER_PORT, relay = 1000;
    if (argc > 3 || (argc > 1 && !ReadNumber(argv[1], 1, 65535, port)) || (argc > 2 && !ReadNumber(argv[2], 0, 1000000, relay))) {
        fprintf(stderr, "racers2-server [port [relay]]\nport: %d if it is left out\nrelay: kilobytes per second passed on for players who cannot reach each other, 0 = none, 1000 if it is left out\n",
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
    const std::unique_ptr<cNetServer> server(new cNetServer(sender, secret, (unsigned int)relay, Milliseconds()));
    printf("Listening on port %ld\n", port);
    fflush(stdout);
    // It says how many games there are, but writes nobody's address down.
    for (int told = 0, toldPublic = 0, toldRelays = 0;;) {
        PlatformWaitForPacket(socket, 1000);
        sPlatformAddress from;
        unsigned char packet[PLATFORM_PACKET_SIZE];
        int size;
        for (int i = 0; i < 1000 && (size = PlatformReceivePacket(socket, from, packet, sizeof(packet))) >= 0; i++)
            server->TakePacket(from, packet, size, Milliseconds());
        server->Update(Milliseconds());
        const int count = server->GetHostCount(), publicGames = server->GetPublicCount(), relays = server->GetRelayCount();
        if (count != told || publicGames != toldPublic || relays != toldRelays) {
            printf("Hosts: %d, public games: %d, relayed guests: %d\n", count, publicGames, relays);
            fflush(stdout);
        }
        told = count;
        toldPublic = publicGames;
        toldRelays = relays;
    }
}
