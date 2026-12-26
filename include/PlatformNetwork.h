#ifndef LR2_PLATFORMNETWORK_H
#define LR2_PLATFORMNETWORK_H

// Packets over the network (UDP over IPv4 and IPv6), for the network code. Port only; implemented in src/platform/sockets/Network.cpp. A packet can
// get lost, arrive twice or after a later one, but never in part.

// The code above the platform layer compares addresses and passes them on; apart from the port it does not look into them.
struct sPlatformAddress {
    unsigned int   host[4];     // IPv6, ::1 = { 0, 0, 0, 1 } on every system. IPv4 as in ::ffff:127.0.0.1 = { 0, 0, 0xffff, 0x7f000001 }
    unsigned int   network;     // which of the networks of this computer, for the IPv6 addresses fe80::, which are in each of them; otherwise 0
    unsigned short port;
    // The IPv6 address of this computer that the packet came to, as it can have several. What is sent to `host` leaves from it, because a firewall
    // there may let in only what comes from where it sent something to. All 0: the system chooses. It is no part of the comparison.
    unsigned int   own[4] = {};

    bool operator==(const sPlatformAddress &other) const
    {
        return host[0] == other.host[0] && host[1] == other.host[1] && host[2] == other.host[2] && host[3] == other.host[3]
            && network == other.network && port == other.port;
    }
};

const int PLATFORM_PACKET_SIZE = 1200;      // more may not pass through every network in one piece

struct cPlatformSocket;
enum ePlatformReach {
    REACH_THIS_COMPUTER,        // only programs on the same computer
    REACH_NETWORK
};
// Has the port for IPv4 and for IPv6; if the system has only one of them, for that. 0 if the port is taken or there is no network. Port 0: any
// that is free.
cPlatformSocket *PlatformOpenSocket(unsigned short port, ePlatformReach reach);
void             PlatformCloseSocket(cPlatformSocket *socket);       // 0 is allowed
unsigned short   PlatformSocketPort(const cPlatformSocket *socket);
// 1 = on its way, which does not mean that it arrives.
int  PlatformSendPacket(cPlatformSocket *socket, const sPlatformAddress &to, const void *data, int size);
// Does not wait. The size of the packet, or -1 if there is none. One that is larger than `size` is lost.
int  PlatformReceivePacket(cPlatformSocket *socket, sPlatformAddress &from, void *data, int size);
// Waits until there is a packet, but not longer than that. 1 = there is one.
int  PlatformWaitForPacket(cPlatformSocket *socket, unsigned int milliseconds);

// A name or an address, with or without ":port" behind it; an IPv6 address with a port stands in brackets, [::1]:2302. Asks the network for a
// name and can take seconds for that. A computer can have several addresses, and not all of them need to be reachable from here. Their number, at
// most `size`; 0 = not found.
int  PlatformFindAddresses(const char *name, unsigned short usualPort, sPlatformAddress *addresses, int size);
// The addresses that reach everyone in each local network this computer is in (IPv4). Their number, at most `size`.
int  PlatformBroadcastAddresses(unsigned short port, sPlatformAddress *addresses, int size);
sPlatformAddress PlatformThisComputer(unsigned short port);
// Bytes that nobody can guess, for keys and the numbers of connections. Not for the game, whose random numbers have to be the same everywhere.
// If the system has none, which none of ours does, the program ends: a key that can be guessed would be worse.
void         PlatformRandomBytes(void *bytes, int size);
unsigned int PlatformRandomNumber();

#endif // LR2_PLATFORMNETWORK_H
