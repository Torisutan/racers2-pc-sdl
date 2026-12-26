#ifndef LR2_PLATFORMNETWORK_H
#define LR2_PLATFORMNETWORK_H

// Packets over the network (UDP, IPv4), for the network code. Port only; implemented in src/platform/sockets/Network.cpp. A packet can
// get lost, arrive twice or after a later one, but never in part.

struct sPlatformAddress {
    unsigned int   host;        // 127.0.0.1 = 0x7f000001 on every system
    unsigned short port;

    bool operator==(const sPlatformAddress &other) const { return host == other.host && port == other.port; }
};

const int PLATFORM_PACKET_SIZE = 1200;      // more may not pass through every network in one piece

struct cPlatformSocket;
enum ePlatformReach {
    REACH_THIS_COMPUTER,        // only programs on the same computer
    REACH_NETWORK
};
// 0 if the port is taken or there is no network. Port 0: any that is free.
cPlatformSocket *PlatformOpenSocket(unsigned short port, ePlatformReach reach);
void             PlatformCloseSocket(cPlatformSocket *socket);       // 0 is allowed
unsigned short   PlatformSocketPort(const cPlatformSocket *socket);
// 1 = on its way, which does not mean that it arrives.
int  PlatformSendPacket(cPlatformSocket *socket, const sPlatformAddress &to, const void *data, int size);
// Does not wait. The size of the packet, or -1 if there is none. One that is larger than `size` is lost.
int  PlatformReceivePacket(cPlatformSocket *socket, sPlatformAddress &from, void *data, int size);
// Waits until there is a packet, but not longer than that. 1 = there is one.
int  PlatformWaitForPacket(cPlatformSocket *socket, unsigned int milliseconds);

// A name or an address with dots, with or without ":port" behind it. Asks the network for a name and can take seconds for that. 0 = not
// found.
int  PlatformFindAddress(const char *name, unsigned short usualPort, sPlatformAddress &address);
// The hosts that reach everyone in each local network this computer is in. Their number, at most `size`.
int  PlatformBroadcastHosts(unsigned int *hosts, int size);
// One that nobody can guess, for the numbers of connections. Not for the game, whose random numbers have to be the same everywhere.
unsigned int PlatformRandomNumber();

#endif // LR2_PLATFORMNETWORK_H
