#ifndef LR2_NETINBOX_H
#define LR2_NETINBOX_H
// Port only: takes the packets from the network as soon as they are there and notes when that was. The game looks for them only once for each picture,
// and that time must not count as time that the network needed: the input delay of a race would be longer than it has to be.
#include <atomic>
#include "PlatformNetwork.h"
#include "PlatformThread.h"
#include "SystemVector.h"

class cNetInbox {
public:
    cNetInbox();
    ~cNetInbox();
    cNetInbox(const cNetInbox &) = delete;
    cNetInbox &operator=(const cNetInbox &) = delete;
    void Start(cPlatformSocket *socket);
    void Stop();                                // before the socket is closed. What is still there is gone
    // Does not wait. The size of the oldest packet, or -1 if there is none. `cameAt`: PlatformMilliseconds.
    int  Take(sPlatformAddress &from, unsigned char (&packet)[PLATFORM_PACKET_SIZE], unsigned int &cameAt);
    void Wait(unsigned int milliseconds);       // until there is a packet, but not longer than that

private:
    static constexpr unsigned int PACKETS = 1024;       // the game does not look for them while it loads; what is more is lost, as in the system
    struct sPacket {
        sPlatformAddress from;
        unsigned int     cameAt;
        int              size;
        unsigned char    bytes[PLATFORM_PACKET_SIZE];
    };
    static void Run(void *inbox);

    cPlatformSocket       *m_socket;
    cPlatformThread       *m_thread;            // 0: could not be started, then the game takes them from the network itself
    cPlatformLock         *m_lock;              // for the next four
    cSystemVector<sPacket> m_packets;
    unsigned int           m_first, m_count;
    bool                   m_isWaitedFor;
    cPlatformSignal       *m_signal;
    std::atomic<bool>      m_mustStop;
};

#endif // LR2_NETINBOX_H
