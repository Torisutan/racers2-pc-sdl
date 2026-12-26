// The server that introduces players over the internet to each other (include/NetServer.h, docs/INTERNET.md). It needs no files of the game.
//   racers2-server [port]
#include <chrono>
#include <memory>
#include <stdio.h>
#include <stdlib.h>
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

int main(int argc, char **argv)
{
    char *end = 0;
    const long port = argc > 1 ? strtol(argv[1], &end, 10) : NET_SERVER_PORT;
    if (argc > 2 || port < 1 || port > 65535 || (end && *end != 0)) {
        fprintf(stderr, "racers2-server [port], without it %d\n", NET_SERVER_PORT);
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
    const std::unique_ptr<cNetServer> server(new cNetServer(sender, secret, Milliseconds()));
    printf("Listening on port %ld\n", port);
    fflush(stdout);
    // It says how many games there are, but writes nobody's address down.
    for (int told = 0;;) {
        PlatformWaitForPacket(socket, 1000);
        sPlatformAddress from;
        unsigned char packet[PLATFORM_PACKET_SIZE];
        int size;
        for (int i = 0; i < 1000 && (size = PlatformReceivePacket(socket, from, packet, sizeof(packet))) >= 0; i++)
            server->TakePacket(from, packet, size, Milliseconds());
        server->Update(Milliseconds());
        const int count = server->GetHostCount();
        if (count != told) {
            printf("Hosts: %d\n", count);
            fflush(stdout);
        }
        told = count;
    }
}
