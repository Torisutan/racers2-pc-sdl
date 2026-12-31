#ifndef LR2_NETMESSAGES_H
#define LR2_NETMESSAGES_H

// The messages of the network game: their structures as the game uses them, and their form on the way, which is the same on every
// system (docs/NETWORK.md). Port only; retail sent the structures as they are in memory. The names of the packets are from LR2.MAP,
// their members and the names of the numbers are [inferred].

#include "CharacterInfo.h"
#include "NetworkManager.h"     // sNetworkControlMessage
#include "PlayerName.h"
#include "RaceData.h"

// The first member of each message. Messages below 0 are for cNetworkManager, the others for the game.
enum eNetMessage {
    NET_MESSAGE_CHAT = 1,
    NET_MESSAGE_CAR = 2,
    NET_MESSAGE_MINIFIG = 3,
    NET_MESSAGE_NAME = 4,
    NET_MESSAGE_LOADED = 0x0c,              // to the host
    NET_MESSAGE_ALL_FINISHED = 0x0e,        // to the host
    NET_MESSAGE_PREPARE_RACE = 0x15,
    NET_MESSAGE_START_RACE = 0x16,
    NET_MESSAGE_SYNC_PULSE = 0x17,
    NET_MESSAGE_PLAYER_GONE = 0x19,         // player, first step without inputs
    NET_MESSAGE_GAME_OVER = 0x1b,
    NET_MESSAGE_NEXT_RACE = 0x1c,
    NET_MESSAGE_SAME_RACE = 0x1e,
    NET_MESSAGE_SEND_AGAIN = 0x29,          // eNetPlayerPart
    NET_MESSAGE_RACE_INFO = 0x100,          // port: what the host has chosen, for the lobby; sPacket_RaceStarting
    NET_MESSAGE_PING_RESPONSE = 0x101,      // port: to the host, the answer to PREPARE_RACE

    NET_MESSAGE_CONTROLS = -100,
    NET_MESSAGE_REPEAT_CONTROLS = -1000     // step, player
};
enum eNetPlayerPart { NET_PART_NAME = 1, NET_PART_CAR = 2, NET_PART_MINIFIG = 4 };

enum eNetStrength { NET_STRENGTH_EASY, NET_STRENGTH_MEDIUM, NET_STRENGTH_HARD, NET_STRENGTHS };    // medium is that of a race without a network

struct sPacket_ChatMessage {
    int            type;
    unsigned short text[0x18];
};
struct sPacket_NameData {
    int         type;
    sPlayerName name;
    int         direct;         // 1 = only to the one who gets it, not to everyone
};
struct sPacket_CarData {
    int                   type;
    sBrickCreationWrapper car;
    int                   direct;
};
struct sPacket_MinifigData {
    int            type;
    sCharacterInfo minifig;
    int            direct;
};
// The settings, the grid order, the league tables, the first delay of the inputs in steps, the server's time and whether those behind drive faster.
struct sPacket_RaceStarting {
    int          m_type;            // +0x00
    int          m_gameMode;        // +0x04
    int          m_raceSetting27f4; // +0x08
    int          m_raceSetting27f8; // +0x0c
    int          m_laps;            // +0x10
    int          m_numPlayers;      // +0x14
    int          m_ids[NET_MOST_PLAYERS]; // +0x18
    int          m_numEntries;      // +0x38
    int          m_entryA[10];      // +0x3c
    int          m_entryB[10];      // +0x64
    int          m_entryC[10];      // +0x8c
    int          m_inputDelay;      // +0xb4
    unsigned int m_time;            // +0xb8
    int          m_catchUp;         // port: an option of the host, which changes the race
    int          m_numComputers;    // port: cars after those of the players which the computer drives; in RACE_INFO those the host would like
    int          m_strength;        // port: of the computer drivers, eNetStrength
};

const int NET_LONGEST_MESSAGE = (int)sizeof(sPacket_CarData);

// Both return the number of bytes written, or 0 if there is no such message, its size is wrong or `room` is too small. ReadNetMessage
// checks the form only: what the numbers say is for the receiver to check, because they come from outside.
int WriteNetMessage(const void *message, int size, unsigned char *to, int room);
int ReadNetMessage(const unsigned char *from, int size, void *message, int room);

// What the numbers of others say, before they are used: most are places in tables. The car's blocks are only compared with the size of
// their table, because the list of blocks is loaded with the race.
bool IsNetCarUsable(const sBrickCreationWrapper &car);
bool IsNetMinifigUsable(const sCharacterInfo &minifig, int heads, int faces, int torsos, int legs);
bool IsNetRaceUsable(const sPacket_RaceStarting &race);     // the settings, not the players
bool IsNetStartUsable(const sPacket_RaceStarting &race);    // everything; whether the players are in the game is not known here
// Once the list of blocks is there: all are on it, and the last one, and only that, is a chassis.
bool HasNetCarKnownBlocks(const sBrickCreationWrapper &car, const struct sUniqueBlockData *blocks, int count);

// Letters the fonts have. They know 256, and "~~" begins the code of a picture, of which a text can only have 8.
unsigned short CleanNetLetter(unsigned short letter);
void CleanNetName(const char *name, unsigned short *out, int size);     // of a game, for the list; `size` counts the 0 at the end
void CleanNetText(unsigned short *text, int size);          // all behind its end becomes 0

#endif // LR2_NETMESSAGES_H
