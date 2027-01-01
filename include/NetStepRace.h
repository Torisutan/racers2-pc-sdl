#ifndef LR2_NETSTEPRACE_H
#define LR2_NETSTEPRACE_H
// Port only: a network race in steps that one side closes (NetSteps.h, docs/DEDICATED.md). cStepServer is that side, in the server or in the host's game;
// cStepClient is each player, the host too. They only make and read packets, which may get lost, come twice or in another order. No sockets, no clock,
// no memory of their own to ask for: they run in the thread that takes the packets. The packets are in docs/NETWORK.md.
#include "NetSteps.h"

const int NET_STEP_PACKET_SIZE = 480;           // at most, room for the header of a message is left in a part of NetConnection.h
const unsigned char NET_STEP_INPUTS = 132;      // first byte: from a player
const unsigned char NET_STEP_CLOSED = 133;      // to a player

class cStepPacketUser {
public:
    virtual void SendStepPacket(int place, const unsigned char *packet, int size) = 0;      // to this player, from a cStepClient to the server
protected:
    ~cStepPacketUser() = default;
};

// Goes out once more a little later.
struct sStepCopy {
    unsigned char packet[NET_STEP_PACKET_SIZE];
    int           size;             // 0 = none
    unsigned int  at;
};

class cStepServer {
public:
    explicit cStepServer(cStepPacketUser &user) : m_user(user) {}
    void Start(unsigned int race, unsigned int now);        // step 0 is closed at this time
    void Join(int place);
    void Leave(int place);                                  // from the next step on the computer drives the car, on all computers
    bool Take(int place, const unsigned char *packet, int size, unsigned int cameAt);       // false: not a packet of this race
    void Update(unsigned int now);
    unsigned int GetWait(unsigned int now) const;           // milliseconds until there is something to do
    unsigned int GetNextStep() const { return m_closer.GetNextStep(); }
    bool IsLost(int place) const;                           // so far behind that what it needs is not here any more

    static constexpr unsigned int KEPT = 1024;              // steps

private:
    struct sPlayer {
        bool         isHere;
        unsigned int wanted;                                // it has all steps before this one
        sStepCopy    copy;
    };
    void SendSteps(int place, unsigned int now);

    cStepPacketUser &m_user;
    cStepCloser      m_closer;
    sPlayer          m_players[NET_MOST_PLAYERS] = {};
    sClosedStep      m_steps[KEPT];
    unsigned int     m_race = 0;
};

class cStepClient {
public:
    explicit cStepClient(cStepPacketUser &user) : m_user(user) {}
    void Start(int place, unsigned int race, unsigned int roundTrip);       // milliseconds, as far as known. The race begins with the first packet
    bool Take(const unsigned char *packet, int size, unsigned int cameAt);  // false: not a packet of this race
    // True if the inputs for this step have to go out now. Then read them and call Send. Again until it says no.
    bool MustSend(unsigned int now, unsigned int &step);
    void Send(const cControlData &inputs, unsigned int now);
    void Update(unsigned int now);
    unsigned int GetWait(unsigned int now) const;
    // The game is done with all steps before this one. What it still needs is not overwritten: if it is as far behind as the steps are kept, no more are
    // taken, and the one who closes them notices that as if nothing had come.
    void Played(unsigned int before) { m_played = before; }
    bool IsFull() const { return m_wanted >= m_played + KEPT; }
    void GoOnAlone(const cControlData &inputs);             // nobody closes steps any more: the next one that is missing has only these, all others are gone

    bool HasBegun() const { return m_hasBegun; }
    bool Has(unsigned int step) const { return step < m_wanted && step + KEPT >= m_wanted; }
    const sClosedStep &Get(unsigned int step) const { return m_steps[step % KEPT]; }        // only if Has
    unsigned int GetWanted() const { return m_wanted; }                     // the first step that has not come
    const cStepClock &GetClock() const { return m_clock; }

private:
    static constexpr unsigned int KEPT = cStepServer::KEPT;
    static constexpr unsigned int BEFORE = 3;           // steps that each packet has once more
    static constexpr unsigned int MOST_LATE = 8;        // steps: inputs for older ones are not sent any more after a pause of this computer

    cStepPacketUser &m_user;
    cStepClock       m_clock;
    int              m_place = 0;
    unsigned int     m_race = 0, m_roundTrip = 0;
    bool             m_hasBegun = false;
    unsigned int     m_wanted = 0, m_played = 0, m_nextSend = 0, m_firstSent = 0;
    unsigned int     m_known[KEPT] = {};                // the step + 1
    sClosedStep      m_steps[KEPT];
    cControlData     m_sent[BEFORE + 1];                // by step
    sStepCopy        m_copy = {};
};

#endif // LR2_NETSTEPRACE_H
