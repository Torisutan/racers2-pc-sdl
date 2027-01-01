// NetRooms.cpp -- include/NetRooms.h. Port only.
#include "NetRooms.h"
#include <algorithm>
#include <string.h>

static const unsigned int LONGEST_REST = 1000;

cNetRooms::cNetRooms(cNetRoomUser &user, int count) : m_user(user), m_rooms((size_t)count), m_tickets((size_t)MOST_TICKETS)
{
    for (sRoom &room : m_rooms) {
        room.room = std::make_unique<cNetRoom>(static_cast<cNetRoomUser &>(*this));
        Open(room);
    }
}

// With a new key, so that a code from before does not lead to others.
void cNetRooms::Open(sRoom &room)
{
    room.room->Open("", NET_MOST_PLAYERS);
    room.wasUsed = false;
    NetCode(room.code, room.room->GetSession().GetPublicKey());
}

bool cNetRooms::IsReserved(int room) const
{
    return std::any_of(m_tickets.begin(), m_tickets.end(), [room](const sTicket &ticket) { return ticket.isUsed && ticket.isReserved && ticket.room == room; });
}

int cNetRooms::FindFree(const sPlatformAddress &from) const
{
    int neighbours = 0;
    for (const sTicket &ticket : m_tickets)
        neighbours += ticket.isUsed && ticket.isReserved && IsSameNetPlace(ticket.address, from);
    for (int i = 0; neighbours < MOST_RESERVED_AT_ONE_PLACE && i < GetCount(); i++) {
        if (m_rooms[(size_t)i].room->GetSession().GetPlayerCount() == 0 && !IsReserved(i))
            return i;
    }
    return -1;
}

bool cNetRooms::GetTicket(const sPlatformAddress &from, const unsigned char *code, unsigned int now, unsigned char *key, unsigned int &number)
{
    static const unsigned char ANY[NET_CODE_SIZE] = {};
    const bool isAny = memcmp(code, ANY, sizeof(ANY)) == 0;
    int room = -1;
    for (int i = 0; !isAny && i < GetCount(); i++) {
        if (memcmp(m_rooms[(size_t)i].code, code, sizeof(ANY)) == 0 && m_rooms[(size_t)i].room->GetSession().GetPlayerCount() > 0)
            room = i;
    }
    if (!isAny && room == -1)
        return false;
    sTicket *found = nullptr, *unused = nullptr;
    for (sTicket &ticket : m_tickets) {
        if (!ticket.isUsed)
            unused = &ticket;
        else if (ticket.address == from && ticket.isReserved == isAny && (isAny || ticket.room == room))
            found = &ticket;
    }
    if (found == nullptr) {
        if (isAny)
            room = FindFree(from);
        if (room == -1 || unused == nullptr)
            return false;
        found = unused;
        unsigned char bytes[4];
        m_user.GetRandomBytes(bytes, sizeof(bytes));
        *found = { true, isAny, from, ReadNet32(bytes) | 1, now + TICKET_VALID, room };        // never 0
    }
    number = found->number;
    memcpy(key, m_rooms[(size_t)found->room].room->GetSession().GetPublicKey(), (size_t)NET_KEY_SIZE);
    return true;
}

bool cNetRooms::TakePacket(const sPlatformAddress &from, const unsigned char *packet, int size, unsigned int now)
{
    sNetHeader header;
    if (!ReadNetHeader(packet, size, header) || (header.kind != NET_PACKET_DATA && header.kind != NET_PACKET_END && header.kind != NET_PACKET_OPEN))
        return false;
    for (const sRoom &room : m_rooms) {
        if (room.room->GetSession().Knows(from, header.connection)) {
            room.room->TakePacket(from, packet, size, now);
            return true;
        }
    }
    for (const sTicket &ticket : m_tickets) {
        if (header.kind == NET_PACKET_OPEN && ticket.isUsed && ticket.number == header.connection && ticket.address == from)
            m_rooms[(size_t)ticket.room].room->TakePacket(from, packet, size, now);
    }
    return true;
}

void cNetRooms::Update(unsigned int now)
{
    for (sTicket &ticket : m_tickets) {
        if (ticket.isUsed && (int)(now - ticket.until) >= 0)
            ticket.isUsed = false;
    }
    for (int i = 0; i < GetCount(); i++) {
        sRoom &room = m_rooms[(size_t)i];
        room.room->Update(now);
        if (room.room->GetSession().GetPlayerCount() > 0)
            room.wasUsed = true;
        else if (room.wasUsed && !IsReserved(i))
            Open(room);
    }
}

void cNetRooms::Close()
{
    for (sRoom &room : m_rooms)
        room.room->Close();
}

unsigned int cNetRooms::GetWait(unsigned int now) const
{
    unsigned int wait = LONGEST_REST;
    for (const sRoom &room : m_rooms) {
        if (room.room->GetSession().GetPlayerCount() > 0)
            wait = std::min(wait, room.room->GetWait(now));
    }
    for (const sTicket &ticket : m_tickets) {
        if (ticket.isUsed)                  // somebody may be on the way in
            wait = std::min(wait, 10u);
    }
    return wait;
}

int cNetRooms::GetUsedCount() const
{
    return (int)std::count_if(m_rooms.begin(), m_rooms.end(), [](const sRoom &room) { return room.room->GetSession().GetPlayerCount() > 0; });
}

int cNetRooms::GetPlayerCount() const
{
    int count = 0;
    for (const sRoom &room : m_rooms)
        count += room.room->GetSession().GetPlayerCount();
    return count;
}

bool cNetRooms::GetListing(int room, unsigned char *code, sNetListing &game) const
{
    const cNetSession &session = m_rooms[(size_t)room].room->GetSession();
    if (session.GetPlayerCount() == 0 || session.IsLocked() || !session.IsPublic())
        return false;
    memcpy(code, m_rooms[(size_t)room].code, (size_t)NET_CODE_SIZE);
    game = { session.GetDataSum(), session.GetPlayerCount(), session.GetMostPlayers(), {} };
    static_assert(sizeof(game.name) == NET_NAME_SIZE, "the name of a game");
    memcpy(game.name, session.GetName(), sizeof(game.name));
    return true;
}
