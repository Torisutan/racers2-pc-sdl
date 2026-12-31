#ifndef LR2_NETSERVERPACKETS_H
#define LR2_NETSERVERPACKETS_H

// What the players (NetIntroduction.h) and the server that introduces them to each other (NetServer.h) have in common. The packets are described in
// docs/NETWORK.md. Port only.

#include "NetConnection.h"
#include "PlatformNetwork.h"

const unsigned short NET_SERVER_PORT = 2310;
const int NET_CODE_SIZE = 10;           // the code of a host is the beginning of a hash of its public key: nobody can find another key for it
const int NET_COOKIE_SIZE = 16;
const int NET_ADDRESS_SIZE = 18;        // 16 bytes as in IPv6, 2 bytes port

const int NET_SIGN_IN_SIZE = NET_PACKET_HEADER + NET_KEY_SIZE + 16;                         // 16 zeros, so that the answer is not larger
const int NET_CHECK_SIZE = NET_PACKET_HEADER + NET_HANDSHAKE_SIZE;
const int NET_PROOF_SIZE = NET_PACKET_HEADER + NET_KEY_SIZE + NET_HANDSHAKE_SIZE;
const int NET_SIGNED_IN_SIZE = NET_PACKET_HEADER + 1 + NET_ADDRESS_SIZE;
const int NET_ASK_SIZE = NET_PACKET_HEADER + NET_CODE_SIZE + NET_COOKIE_SIZE + 32;          // 32 zeros, for the same reason
const int NET_COOKIE_ANSWER_SIZE = NET_PACKET_HEADER + NET_COOKIE_SIZE;
const int NET_FOUND_SIZE = NET_PACKET_HEADER + 1 + NET_KEY_SIZE + NET_ADDRESS_SIZE;
const int NET_GUEST_SIZE = NET_PACKET_HEADER + NET_ADDRESS_SIZE;
const int NET_RELAY_SIZE = NET_PACKET_HEADER + 1 + 4;
const int NET_LISTED_NAME_SIZE = 32;    // of a public game, with the 0 at the end
const int NET_LISTING_SIZE = 4 + 1 + 1 + NET_LISTED_NAME_SIZE;
const int NET_GAME_SIZE = NET_PACKET_HEADER + NET_LISTING_SIZE;
const int NET_LISTED_SIZE = NET_CODE_SIZE + 1 + NET_LISTING_SIZE;
const int NET_MOST_LISTED = 16;         // in one answer
const int NET_GAMES_SIZE = NET_PACKET_HEADER + 1 + NET_MOST_LISTED * NET_LISTED_SIZE;       // of a full answer, and of the question
static_assert(NET_PACKET_HEADER + NET_PACKET_SIZE <= PLATFORM_PACKET_SIZE, "a relayed packet has another one in it");

enum eNetAnswer : unsigned char {
    NET_ANSWER_YES = 0,
    NET_ANSWER_UNKNOWN = 1,         // no host with this code is signed in
    NET_ANSWER_OTHER_NETWORK = 2,   // the host can only be reached over the other one of IPv4 and IPv6
    NET_ANSWER_SERVER_FULL = 3,
    NET_ANSWER_ROOM = 4             // a room on this server: instead of the address come 4 bytes, the number that the connection has to have (NetRooms.h)
};

// What a host tells everybody about its game.
struct sNetListing {
    unsigned int dataSum;               // as in NetSession.h
    int          players, mostPlayers;
    char         name[NET_LISTED_NAME_SIZE];
};
struct sNetListed {
    unsigned char code[NET_CODE_SIZE];  // of the host. Its address is only for who asks for this one game
    unsigned char protocol;
    sNetListing   game;
};
void WriteNetListing(unsigned char *to, const sNetListing &game);
bool ReadNetListing(sNetListing &game, const unsigned char *from);      // false: there can be no such game

void NetCode(unsigned char *code, const unsigned char *publicKey);
void WriteNetAddress(unsigned char *to, const sPlatformAddress &address);
sPlatformAddress ReadNetAddress(const unsigned char *from);
bool IsSameNetPlace(const sPlatformAddress &a, const sPlatformAddress &b);     // probably the same house
inline bool IsNetIPv4(const sPlatformAddress &address) { return address.host[0] == 0 && address.host[1] == 0 && address.host[2] == 0xffff; }

// The code as players write it: K7QM-2XPA-9RTD-4HWE. There is no I, L, O or U in it, but who reads I or L for 1 and O for 0 is understood, and so
// are small letters and other gaps.
const int NET_CODE_TEXT = 20;           // characters with the 0 at the end
void NetCodeToText(char *text, const unsigned char *code);
bool NetCodeFromText(unsigned char *code, const char *text);

#endif // LR2_NETSERVERPACKETS_H
