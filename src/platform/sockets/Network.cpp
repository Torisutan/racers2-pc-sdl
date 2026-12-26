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
static int  Poll(tPoll *polls, int count, int milliseconds) { return WSAPoll(polls, (ULONG)count, milliseconds); }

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

static bool IsAddressMissing()
{
    const int error = WSAGetLastError();
    return error == WSAEADDRNOTAVAIL || error == WSAEAFNOSUPPORT;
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
static int  Poll(tPoll *polls, int count, int milliseconds) { return poll(polls, (nfds_t)count, milliseconds); }

static bool SetNoWaiting(tSocket handle)
{
    const int flags = fcntl(handle, F_GETFL, 0);
    return flags != -1 && fcntl(handle, F_SETFL, flags | O_NONBLOCK) != -1;
}

static bool IsPacketLost() { return errno == ECONNREFUSED || errno == EINTR; }
static bool IsAddressMissing() { return errno == EADDRNOTAVAIL || errno == EAFNOSUPPORT; }
#endif

static const int IPV4 = 0, IPV6 = 1, FAMILIES = 2;
static const int TRIES = 20;        // for a port that is free in both

struct cPlatformSocket {
    tSocket        handles[FAMILIES];       // two, as not every system lets one do both. NO_SOCKET: the system does not have this one
    int            next;                    // looked at first by the next PlatformReceivePacket
    unsigned short port;
};

static sPlatformAddress FromIPv4(unsigned int host, unsigned short port) { return { { 0, 0, 0xffff, host }, 0, port }; }
static bool IsIPv4(const sPlatformAddress &address) { return address.host[0] == 0 && address.host[1] == 0 && address.host[2] == 0xffff; }

// The address as the system wants it. Its length.
static tLength ToSystem(const sPlatformAddress &address, sockaddr_storage &storage)
{
    memset(&storage, 0, sizeof(storage));
    if (IsIPv4(address)) {
        sockaddr_in system;
        memset(&system, 0, sizeof(system));
        system.sin_family = AF_INET;
        system.sin_addr.s_addr = htonl(address.host[3]);
        system.sin_port = htons(address.port);
        memcpy(&storage, &system, sizeof(system));
        return sizeof(system);
    }
    sockaddr_in6 system;
    memset(&system, 0, sizeof(system));
    system.sin6_family = AF_INET6;
    for (int i = 0; i < 16; i++)
        system.sin6_addr.s6_addr[i] = (unsigned char)(address.host[i / 4] >> (24 - i % 4 * 8));
    system.sin6_scope_id = address.network;
    system.sin6_port = htons(address.port);
    memcpy(&storage, &system, sizeof(system));
    return sizeof(system);
}

// `storage` begins with an address of the system, for IPv4 or IPv6.
static sPlatformAddress FromSystem(const void *storage, int family)
{
    if (family == AF_INET) {
        sockaddr_in system;
        memcpy(&system, storage, sizeof(system));
        return FromIPv4((unsigned int)ntohl(system.sin_addr.s_addr), (unsigned short)ntohs(system.sin_port));
    }
    sockaddr_in6 system;
    memcpy(&system, storage, sizeof(system));
    sPlatformAddress address = {};
    for (int i = 0; i < 16; i++)
        address.host[i / 4] = address.host[i / 4] << 8 | system.sin6_addr.s6_addr[i];
    if (address.host[0] >> 22 == 0xfe80u >> 6)
        address.network = (unsigned int)system.sin6_scope_id;
    address.port = (unsigned short)ntohs(system.sin6_port);
    return address;
}

enum eOpened { OPENED, NOT_THERE, TAKEN };

// Port 0 becomes the one that was free.
static eOpened Open(int family, unsigned short &port, ePlatformReach reach, tSocket &opened)
{
    const tSocket handle = socket(family == IPV4 ? AF_INET : AF_INET6, SOCK_DGRAM, 0);
    if (handle == NO_SOCKET)
        return NOT_THERE;
    sPlatformAddress wanted = {};
    if (family == IPV4)
        wanted = FromIPv4(reach == REACH_THIS_COMPUTER ? INADDR_LOOPBACK : INADDR_ANY, port);
    else if (reach == REACH_THIS_COMPUTER)
        wanted.host[3] = 1;
    wanted.port = port;
    sockaddr_storage own;
    tLength length = ToSystem(wanted, own);
    const int on = 1;
    const bool isReady = SetNoWaiting(handle)
        && (family == IPV4 ? setsockopt(handle, SOL_SOCKET, SO_BROADCAST, (const char *)&on, sizeof(on))
                           : setsockopt(handle, IPPROTO_IPV6, IPV6_V6ONLY, (const char *)&on, sizeof(on))) == 0;
    if (isReady && bind(handle, (const sockaddr *)&own, length) != 0) {
        const eOpened result = IsAddressMissing() ? NOT_THERE : TAKEN;
        Close(handle);
        return result;
    }
    if (!isReady || getsockname(handle, (sockaddr *)&own, &length) != 0) {
        Close(handle);
        return NOT_THERE;
    }
    port = FromSystem(&own, family == IPV4 ? AF_INET : AF_INET6).port;
    opened = handle;
    return OPENED;
}

static void Close(const tSocket (&handles)[FAMILIES])
{
    for (const tSocket handle : handles) {
        if (handle != NO_SOCKET)
            Close(handle);
    }
}

cPlatformSocket *PlatformOpenSocket(unsigned short port, ePlatformReach reach)
{
    if (!StartNetwork())
        return 0;
    for (int i = 0; i < (port == 0 ? TRIES : 1); i++) {
        tSocket handles[FAMILIES] = { NO_SOCKET, NO_SOCKET };
        unsigned short found = port;
        bool isTaken = false;
        for (int family = 0; family < FAMILIES && !isTaken; family++)
            isTaken = Open(family, found, reach, handles[family]) == TAKEN;
        if (!isTaken && (handles[IPV4] != NO_SOCKET || handles[IPV6] != NO_SOCKET)) {
            cPlatformSocket *opened = (cPlatformSocket *)SDL_malloc(sizeof(cPlatformSocket));      // not the game's heap, see Thread.cpp
            if (opened != 0) {
                *opened = { { handles[IPV4], handles[IPV6] }, IPV4, found };
                return opened;
            }
        }
        Close(handles);
    }
    EndNetwork();
    return 0;
}

void PlatformCloseSocket(cPlatformSocket *socket)
{
    if (socket == 0)
        return;
    Close(socket->handles);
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
    const tSocket handle = socket->handles[IsIPv4(to) ? IPV4 : IPV6];
    if (handle == NO_SOCKET)
        return 0;
    sockaddr_storage system;
    const tLength length = ToSystem(to, system);
#ifdef _WIN32
    return sendto(handle, (const char *)data, size, 0, (const sockaddr *)&system, length) == size;
#else
    return sendto(handle, data, (size_t)size, 0, (const sockaddr *)&system, length) == size;
#endif
}

static int Receive(tSocket handle, sPlatformAddress &from, void *data, int size)
{
    char packet[PLATFORM_PACKET_SIZE + 1];      // one byte more shows that a packet is too large
    for (;;) {
        sockaddr_storage system;
        tLength length = sizeof(system);
        memset(&system, 0, sizeof(system));
        const int received = (int)recvfrom(handle, packet, sizeof(packet), 0, (sockaddr *)&system, &length);
        if (received < 0) {
            if (IsPacketLost())
                continue;
            return -1;
        }
        if (received > size || received > PLATFORM_PACKET_SIZE)
            continue;
        memcpy(data, packet, (size_t)received);
        from = FromSystem(&system, system.ss_family);
        return received;
    }
}

int PlatformReceivePacket(cPlatformSocket *socket, sPlatformAddress &from, void *data, int size)
{
    for (int i = 0; i < FAMILIES; i++) {
        const int family = socket->next;
        socket->next = (family + 1) % FAMILIES;     // in turns, so that many packets of one do not hold up the other
        if (socket->handles[family] == NO_SOCKET)
            continue;
        const int received = Receive(socket->handles[family], from, data, size);
        if (received >= 0)
            return received;
    }
    return -1;
}

int PlatformWaitForPacket(cPlatformSocket *socket, unsigned int milliseconds)
{
    tPoll polls[FAMILIES];
    int count = 0;
    memset(polls, 0, sizeof(polls));
    for (const tSocket handle : socket->handles) {
        if (handle == NO_SOCKET)
            continue;
        polls[count].fd = handle;
        polls[count++].events = POLLIN;
    }
    return Poll(polls, count, milliseconds < 0x7fffffffu ? (int)milliseconds : 0x7fffffff) > 0;
}

int PlatformFindAddresses(const char *name, unsigned short usualPort, sPlatformAddress *addresses, int size)
{
    char host[256];
    unsigned long port = usualPort;
    const char *end = name + strlen(name), *colon = strchr(name, ':');
    if (*name == '[') {
        end = strchr(++name, ']');
        if (end == 0 || (end[1] != 0 && end[1] != ':'))
            return 0;
        colon = end[1] != 0 ? end + 1 : 0;
    } else if (colon != 0 && strchr(colon + 1, ':') != 0) {
        colon = 0;      // an IPv6 address without a port
    } else if (colon != 0) {
        end = colon;
    }
    const size_t length = (size_t)(end - name);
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
    wanted.ai_family = AF_UNSPEC;
    wanted.ai_socktype = SOCK_DGRAM;
    int count = 0;
    if (getaddrinfo(host, 0, &wanted, &found) == 0) {
        for (const addrinfo *i = found; i != 0 && count < size; i = i->ai_next) {
            if (i->ai_family != AF_INET && i->ai_family != AF_INET6)
                continue;
            addresses[count] = FromSystem(i->ai_addr, i->ai_family);
            addresses[count++].port = (unsigned short)port;
        }
        freeaddrinfo(found);
    }
    EndNetwork();
    return count;
}

sPlatformAddress PlatformThisComputer(unsigned short port)
{
    return FromIPv4(INADDR_LOOPBACK, port);
}

unsigned int PlatformRandomNumber()
{
    static std::random_device device;
    return device();
}

static int AddAddress(sPlatformAddress *addresses, int count, int size, const sPlatformAddress &address)
{
    for (int i = 0; i < count; i++) {
        if (addresses[i] == address)
            return count;
    }
    if (count < size)
        addresses[count++] = address;
    return count;
}

#ifdef _WIN32
int PlatformBroadcastAddresses(unsigned short port, sPlatformAddress *addresses, int size)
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
                const unsigned int host = FromSystem(&list[i].iiAddress.AddressIn, AF_INET).host[3];
                const unsigned int mask = FromSystem(&list[i].iiNetmask.AddressIn, AF_INET).host[3];
                count = AddAddress(addresses, count, size, FromIPv4(host | ~mask, port));
            }
        }
        Close(handle);
    }
    EndNetwork();
    return count;
}
#else
int PlatformBroadcastAddresses(unsigned short port, sPlatformAddress *addresses, int size)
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
        const unsigned int host = FromSystem(i->ifa_addr, AF_INET).host[3];
        const unsigned int mask = FromSystem(i->ifa_netmask, AF_INET).host[3];
        count = AddAddress(addresses, count, size, FromIPv4(host | ~mask, port));
    }
    freeifaddrs(list);
    return count;
}
#endif
