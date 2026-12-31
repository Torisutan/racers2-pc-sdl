#ifndef LR2_NETROOM_H
#define LR2_NETROOM_H

// Port only: a room on the server (docs/DEDICATED.md). The players meet in it as in a game that one of them hosts, but the connections end at the server,
// and the server closes the steps of the race. It knows neither sockets nor a clock, and nothing of the game: the player who chooses the race says who
// drives and when it begins. Large: not for the stack.

#include "NetStepRace.h"

const unsigned char NET_STEP_BEGIN = 134;       // first byte: 4 bytes race, 1 byte number of cars, for each 2 bytes player and 1 byte whether it is still there
const unsigned char NET_STEP_END = 135;         // 4 bytes race

struct cNetRoomUser {
    virtual void SendPacket(const sPlatformAddress &to, const unsigned char *packet, int size) = 0;
    virtual void GetRandomBytes(unsigned char *bytes, int size) = 0;        // that nobody can guess
protected:
    ~cNetRoomUser() = default;
};

// Both messages of the player who chooses the race. The size, at most NET_BEGIN_SIZE.
const int NET_BEGIN_SIZE = 1 + 4 + 1 + 3 * NET_MOST_PLAYERS;
int WriteNetStepBegin(unsigned char *message, unsigned int race, const int *ids, const bool *arePresent, int count);
int WriteNetStepEnd(unsigned char *message, unsigned int race);

class cNetRoom final : private cNetSessionUser, private cStepPacketUser {
public:
    explicit cNetRoom(cNetRoomUser &user) : m_user(user) {}
    void Open(const char *name, int mostPlayers) { m_session.HostRoom(name, mostPlayers); }
    void Close() { m_session.Leave(); }
    // Each round: TakePacket for every packet that has come, then Update.
    void TakePacket(const sPlatformAddress &from, const unsigned char *packet, int size, unsigned int now);
    void Update(unsigned int now);
    unsigned int GetWait(unsigned int now) const;       // milliseconds until there is something to do

    const cNetSession &GetSession() const { return m_session; }
    bool IsRacing() const { return m_isRacing; }
    unsigned int GetNextStep() const { return m_steps.GetNextStep(); }

private:
    void SendPacket(const sPlatformAddress &to, const unsigned char *packet, int size) override { m_user.SendPacket(to, packet, size); }
    void SendPacketToEveryone(const unsigned char *, int) override {}
    void GetRandomBytes(unsigned char *bytes, int size) override { m_user.GetRandomBytes(bytes, size); }
    void PlayerCame(int) override {}
    void PlayerGone(int player) override;
    void HostChanged(int) override {}
    void TakeMessage(int from, const unsigned char *message, int size) override;
    void SendStepPacket(int place, const unsigned char *packet, int size) override;
    void Begin(const unsigned char *message, int size);
    int  FindPlace(int player) const;

    cNetRoomUser &m_user;
    cNetSession   m_session{ *this, 0 };
    cStepServer   m_steps{ *this };
    bool          m_isRacing = false;
    unsigned int  m_race = 0, m_now = 0;
    int           m_ids[NET_MOST_PLAYERS] = {};         // by the place in the steps
    int           m_count = 0;
};

#endif // LR2_NETROOM_H
