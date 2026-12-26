// Network.cpp -- include/PlatformNetwork.h with the sockets of the system: Winsock, or those of POSIX.
#include "PlatformNetwork.h"
#include <SDL3/SDL_stdinc.h>
#include <string.h>
#include <random>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
typedef SOCKET    tSocket;
typedef int       tLength;
typedef WSAPOLLFD tPoll;
static const tSocket NO_SOCKET = INVALID_SOCKET;

static bool StartNetwork()
{
    WSADATA data;
    return WSAStartup(MAKEWORD(2, 2), &data) == 0;
}

static void EndNetwork() { WSACleanup(); }
static void Close(tSocket handle) { closesocket(handle); }
static int  Poll(tPoll *poll, int milliseconds) { return WSAPoll(poll, 1, milliseconds); }

static bool SetNoWaiting(tSocket handle)
{
    u_long on = 1;
    return ioctlsocket(handle, FIONBIO, &on) == 0;
}

// A packet that nobody took, or one that was too large, is reported by the next call that receives. It is no reason to stop.
static bool IsPacketLost()
{
    const int error = WSAGetLastError();
    return error == WSAECONNRESET || error == WSAENETRESET || error == WSAEMSGSIZE;
}
#else
#include <errno.h>
#include <fcntl.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <netdb.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>
typedef int       tSocket;
typedef socklen_t tLength;
typedef pollfd    tPoll;
static const tSocket NO_SOCKET = -1;

static bool StartNetwork() { return true; }
static void EndNetwork() {}
static void Close(tSocket handle) { close(handle); }
static int  Poll(tPoll *poll_, int milliseconds) { return poll(poll_, 1, milliseconds); }

static bool SetNoWaiting(tSocket handle)
{
    const int flags = fcntl(handle, F_GETFL, 0);
    return flags != -1 && fcntl(handle, F_SETFL, flags | O_NONBLOCK) != -1;
}

static bool IsPacketLost() { return errno == ECONNREFUSED || errno == EINTR; }
#endif

struct cPlatformSocket {
    tSocket        handle;
    unsigned short port;
};

static sockaddr_in ToSystem(const sPlatformAddress &address)
{
    sockaddr_in system;
    memset(&system, 0, sizeof(system));
    system.sin_family = AF_INET;
    system.sin_addr.s_addr = htonl(address.host);
    system.sin_port = htons(address.port);
    return system;
}

static sPlatformAddress FromSystem(const sockaddr_in &system)
{
    const sPlatformAddress address = { (unsigned int)ntohl(system.sin_addr.s_addr), (unsigned short)ntohs(system.sin_port) };
    return address;
}

cPlatformSocket *PlatformOpenSocket(unsigned short port, ePlatformReach reach)
{
    if (!StartNetwork())
        return 0;
    const tSocket handle = socket(AF_INET, SOCK_DGRAM, 0);
    if (handle != NO_SOCKET) {
        const sPlatformAddress wanted = { reach == REACH_THIS_COMPUTER ? INADDR_LOOPBACK : INADDR_ANY, port };
        sockaddr_in own = ToSystem(wanted);
        tLength length = sizeof(own);
        const int on = 1;
        if (bind(handle, (const sockaddr *)&own, length) == 0 && SetNoWaiting(handle)
            && setsockopt(handle, SOL_SOCKET, SO_BROADCAST, (const char *)&on, sizeof(on)) == 0
            && getsockname(handle, (sockaddr *)&own, &length) == 0) {
            cPlatformSocket *opened = (cPlatformSocket *)SDL_malloc(sizeof(cPlatformSocket));      // not the game's heap, see Thread.cpp
            if (opened != 0) {
                opened->handle = handle;
                opened->port = FromSystem(own).port;
                return opened;
            }
        }
        Close(handle);
    }
    EndNetwork();
    return 0;
}

void PlatformCloseSocket(cPlatformSocket *socket)
{
    if (socket == 0)
        return;
    Close(socket->handle);
    SDL_free(socket);
    EndNetwork();
}

unsigned short PlatformSocketPort(const cPlatformSocket *socket)
{
    return socket->port;
}

int PlatformSendPacket(cPlatformSocket *socket, const sPlatformAddress &to, const void *data, int size)
{
    if (size < 0 || size > PLATFORM_PACKET_SIZE)
        return 0;
    const sockaddr_in system = ToSystem(to);
#ifdef _WIN32
    return sendto(socket->handle, (const char *)data, size, 0, (const sockaddr *)&system, sizeof(system)) == size;
#else
    return sendto(socket->handle, data, (size_t)size, 0, (const sockaddr *)&system, sizeof(system)) == size;
#endif
}

int PlatformReceivePacket(cPlatformSocket *socket, sPlatformAddress &from, void *data, int size)
{
    char packet[PLATFORM_PACKET_SIZE + 1];      // one byte more shows that a packet is too large
    for (;;) {
        sockaddr_in system;
        tLength length = sizeof(system);
        memset(&system, 0, sizeof(system));
        const int received = (int)recvfrom(socket->handle, packet, sizeof(packet), 0, (sockaddr *)&system, &length);
        if (received < 0) {
            if (IsPacketLost())
                continue;
            return -1;
        }
        if (received > size || received > PLATFORM_PACKET_SIZE)
            continue;
        memcpy(data, packet, (size_t)received);
        from = FromSystem(system);
        return received;
    }
}

int PlatformWaitForPacket(cPlatformSocket *socket, unsigned int milliseconds)
{
    tPoll poll;
    memset(&poll, 0, sizeof(poll));
    poll.fd = socket->handle;
    poll.events = POLLIN;
    return Poll(&poll, milliseconds < 0x7fffffffu ? (int)milliseconds : 0x7fffffff) > 0;
}

int PlatformFindAddress(const char *name, unsigned short usualPort, sPlatformAddress &address)
{
    char host[256];
    unsigned long port = usualPort;
    const char *colon = strchr(name, ':');
    const size_t length = colon != 0 ? (size_t)(colon - name) : strlen(name);
    if (length == 0 || length >= sizeof(host))
        return 0;
    memcpy(host, name, length);
    host[length] = 0;
    if (colon != 0) {
        const char *digit = colon + 1;
        port = 0;
        for (; *digit >= '0' && *digit <= '9' && port <= 0xffff; digit++)
            port = port * 10 + (unsigned long)(*digit - '0');
        if (*digit != 0 || port == 0 || port > 0xffff)
            return 0;
    }
    if (!StartNetwork())
        return 0;
    addrinfo wanted, *found = 0;
    memset(&wanted, 0, sizeof(wanted));
    wanted.ai_family = AF_INET;
    wanted.ai_socktype = SOCK_DGRAM;
    int isFound = 0;
    if (getaddrinfo(host, 0, &wanted, &found) == 0) {
        if (found != 0 && found->ai_addrlen == sizeof(sockaddr_in)) {
            sockaddr_in system;
            memcpy(&system, found->ai_addr, sizeof(system));
            address = FromSystem(system);
            address.port = (unsigned short)port;
            isFound = 1;
        }
        freeaddrinfo(found);
    }
    EndNetwork();
    return isFound;
}

unsigned int PlatformRandomNumber()
{
    static std::random_device device;
    return device();
}

static int AddHost(unsigned int *hosts, int count, int size, unsigned int host)
{
    for (int i = 0; i < count; i++) {
        if (hosts[i] == host)
            return count;
    }
    if (count < size)
        hosts[count++] = host;
    return count;
}

#ifdef _WIN32
int PlatformBroadcastHosts(unsigned int *hosts, int size)
{
    int count = 0;
    if (!StartNetwork())
        return 0;
    const tSocket handle = socket(AF_INET, SOCK_DGRAM, 0);
    if (handle != NO_SOCKET) {
        INTERFACE_INFO list[32];
        DWORD bytes = 0;
        if (WSAIoctl(handle, SIO_GET_INTERFACE_LIST, 0, 0, list, sizeof(list), &bytes, 0, 0) == 0) {
            for (DWORD i = 0; i < bytes / sizeof(list[0]); i++) {
                const u_long flags = list[i].iiFlags;
                if ((flags & IFF_UP) == 0 || (flags & IFF_LOOPBACK) != 0 || (flags & IFF_BROADCAST) == 0)
                    continue;
                // What it says about the broadcast address is always 255.255.255.255, which reaches only one of the networks.
                const unsigned int host = FromSystem(list[i].iiAddress.AddressIn).host;
                const unsigned int mask = FromSystem(list[i].iiNetmask.AddressIn).host;
                count = AddHost(hosts, count, size, host | ~mask);
            }
        }
        Close(handle);
    }
    EndNetwork();
    return count;
}
#else
int PlatformBroadcastHosts(unsigned int *hosts, int size)
{
    int count = 0;
    ifaddrs *list = 0;
    if (getifaddrs(&list) != 0)
        return 0;
    for (const ifaddrs *i = list; i != 0; i = i->ifa_next) {
        if (i->ifa_addr == 0 || i->ifa_netmask == 0 || i->ifa_addr->sa_family != AF_INET)
            continue;
        if ((i->ifa_flags & IFF_UP) == 0 || (i->ifa_flags & IFF_LOOPBACK) != 0 || (i->ifa_flags & IFF_BROADCAST) == 0)
            continue;
        sockaddr_in host, mask;
        memcpy(&host, i->ifa_addr, sizeof(host));
        memcpy(&mask, i->ifa_netmask, sizeof(mask));
        count = AddHost(hosts, count, size, FromSystem(host).host | ~FromSystem(mask).host);
    }
    freeifaddrs(list);
    return count;
}
#endif
