// NetInbox.cpp -- include/NetInbox.h. Port only.
#include "NetInbox.h"
#include <string.h>
#include "PlatformTime.h"

static const unsigned int LOOK_AGAIN = 50;      // milliseconds, whether to stop

cNetInbox::cNetInbox()
    : m_socket(0), m_thread(0), m_lock(PlatformCreateLock()), m_first(0), m_count(0), m_isWaitedFor(false), m_signal(PlatformCreateSignal()), m_mustStop(false)
{
}

cNetInbox::~cNetInbox()
{
    Stop();
    PlatformDestroySignal(m_signal);
    PlatformDestroyLock(m_lock);
}

void cNetInbox::Start(cPlatformSocket *socket)
{
    Stop();
    m_socket = socket;
    if (socket == 0)
        return;
    m_packets.resize(PACKETS);
    m_mustStop = false;
    m_thread = PlatformStartThread(Run, this, "network", PRIORITY_HIGH);
}

void cNetInbox::Stop()
{
    m_mustStop = true;
    PlatformJoinThread(m_thread);
    m_thread = 0;
    m_socket = 0;
    m_first = m_count = 0;
}

void cNetInbox::Run(void *data)
{
    cNetInbox &inbox = *static_cast<cNetInbox *>(data);
    sPacket packet = {};
    while (!inbox.m_mustStop) {
        if (!PlatformWaitForPacket(inbox.m_socket, LOOK_AGAIN))
            continue;
        while (!inbox.m_mustStop && (packet.size = PlatformReceivePacket(inbox.m_socket, packet.from, packet.bytes, sizeof(packet.bytes))) >= 0) {
            packet.cameAt = PlatformMilliseconds();
            PlatformLock(inbox.m_lock);
            if (inbox.m_count < PACKETS)
                inbox.m_packets[(inbox.m_first + inbox.m_count++) % PACKETS] = packet;
            const bool isWaitedFor = inbox.m_isWaitedFor;
            inbox.m_isWaitedFor = false;
            PlatformUnlock(inbox.m_lock);
            if (isWaitedFor)
                PlatformSignal(inbox.m_signal);
        }
    }
}

int cNetInbox::Take(sPlatformAddress &from, unsigned char (&packet)[PLATFORM_PACKET_SIZE], unsigned int &cameAt)
{
    if (m_thread == 0) {
        cameAt = PlatformMilliseconds();
        return m_socket != 0 ? PlatformReceivePacket(m_socket, from, packet, sizeof(packet)) : -1;
    }
    int size = -1;
    PlatformLock(m_lock);
    if (m_count > 0) {
        const sPacket &oldest = m_packets[m_first];
        from = oldest.from;
        cameAt = oldest.cameAt;
        size = oldest.size;
        memcpy(packet, oldest.bytes, (size_t)size);
        m_first = (m_first + 1) % PACKETS;
        m_count--;
    }
    PlatformUnlock(m_lock);
    return size;
}

void cNetInbox::Wait(unsigned int milliseconds)
{
    if (m_thread == 0) {
        if (m_socket != 0)
            PlatformWaitForPacket(m_socket, milliseconds);
        return;
    }
    PlatformLock(m_lock);
    const bool isEmpty = m_count == 0;
    m_isWaitedFor = isEmpty;
    PlatformUnlock(m_lock);
    if (isEmpty)
        PlatformWaitFor(m_signal, milliseconds);
}
