#ifndef LR2_NETROOMS_H
#define LR2_NETROOMS_H

// Port only: all rooms of a server on its one port (docs/DEDICATED.md). Who wants to go into one asks the server for its code (NetServer.h), and code zero
// means any free one. The answer has the key of the room and a number, and only a connection with this number, from the same address, is let through to the
// room. So nobody can make the server calculate or remember anything with somebody else's address. It knows neither sockets nor a clock. Large.

#include <memory>
#include <vector>
#include "NetRoom.h"
#include "NetServerPackets.h"

class cNetRooms final : private cNetRoomUser {
public:
    static constexpr int          MOST_TICKETS = 512;
    static constexpr int          MOST_RESERVED_AT_ONE_PLACE = 4;       // free rooms, for those behind one address
    static constexpr unsigned int TICKET_VALID = 10000;                 // milliseconds

    cNetRooms(cNetRoomUser &user, int count);
    // For somebody who has shown that this is their address. `code`: NET_CODE_SIZE bytes. Who asks again gets the same. False: there is no such room, or no free one.
    bool GetTicket(const sPlatformAddress &from, const unsigned char *code, unsigned int now, unsigned char *key, unsigned int &number);
    // Each round: TakePacket for every packet that has come, then Update. True: it was for a room.
    bool TakePacket(const sPlatformAddress &from, const unsigned char *packet, int size, unsigned int now);
    void Update(unsigned int now);
    void Close();                                       // the server ends, and says so to all players
    unsigned int GetWait(unsigned int now) const;       // milliseconds until there is something to do

    int  GetCount() const { return (int)m_rooms.size(); }
    int  GetUsedCount() const;
    int  GetPlayerCount() const;
    // For the list of public games. False: the room is empty, locked or not for everybody.
    bool GetListing(int room, unsigned char *code, sNetListing &game) const;

private:
    struct sRoom {
        std::unique_ptr<cNetRoom> room;
        unsigned char             code[NET_CODE_SIZE];
        bool                      wasUsed;
    };
    struct sTicket {
        bool             isUsed;
        bool             isReserved;        // the whole room is for this one
        sPlatformAddress address;
        unsigned int     number, until;
        int              room;
    };
    void SendPacket(const sPlatformAddress &to, const unsigned char *packet, int size) override { m_user.SendPacket(to, packet, size); }
    void GetRandomBytes(unsigned char *bytes, int size) override { m_user.GetRandomBytes(bytes, size); }
    void Open(sRoom &room);
    bool IsReserved(int room) const;
    int  FindFree(const sPlatformAddress &from) const;

    cNetRoomUser        &m_user;
    std::vector<sRoom>   m_rooms;
    std::vector<sTicket> m_tickets;
};

#endif // LR2_NETROOMS_H
