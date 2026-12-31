// NetMessages.cpp -- include/NetMessages.h. Port only.
#include "NetMessages.h"
#include "UniqueBlocks.h"
#include "WheelData.h"
#include <iterator>
#include <string.h>

struct sNumbers {
    int bytes, count;       // so many numbers of 1, 2 or 4 bytes
};
struct sForm {
    int           type;     // eNetMessage
    unsigned char sentType; // the first byte on the way
    int           size;     // of the structure
    sNumbers      numbers[5];
};

// What follows the type, in the order of the structure. None of the structures has gaps, and a float has the bits of an int.
static const sForm Forms[] = {
    { NET_MESSAGE_CHAT, 1, sizeof(sPacket_ChatMessage), { { 2, 0x18 } } },
    { NET_MESSAGE_CAR, 2, sizeof(sPacket_CarData), { { 4, 3 + 6 + 36 * 5 }, { 4, 1 } } },
    { NET_MESSAGE_MINIFIG, 3, sizeof(sPacket_MinifigData), { { 4, 4 }, { 4, 1 } } },
    { NET_MESSAGE_NAME, 4, sizeof(sPacket_NameData), { { 2, 10 }, { 4, 1 } } },
    { NET_MESSAGE_LOADED, 5, 8, { { 4, 1 } } },
    { NET_MESSAGE_ALL_FINISHED, 6, 8, { { 4, 1 } } },
    { NET_MESSAGE_PREPARE_RACE, 7, 8, { { 4, 1 } } },
    { NET_MESSAGE_START_RACE, 8, sizeof(sPacket_RaceStarting), { { 4, 5 + NET_MOST_PLAYERS + 1 + 30 + 5 } } },
    { NET_MESSAGE_SYNC_PULSE, 9, 8, { { 4, 1 } } },
    { NET_MESSAGE_PLAYER_GONE, 10, 12, { { 4, 2 } } },
    { NET_MESSAGE_GAME_OVER, 11, 8, { { 4, 1 } } },
    { NET_MESSAGE_NEXT_RACE, 12, 8, { { 4, 1 } } },
    { NET_MESSAGE_SAME_RACE, 13, 8, { { 4, 1 } } },
    { NET_MESSAGE_SEND_AGAIN, 14, 8, { { 4, 1 } } },
    { NET_MESSAGE_RACE_INFO, 15, sizeof(sPacket_RaceStarting), { { 4, 5 + NET_MOST_PLAYERS + 1 + 30 + 5 } } },
    { NET_MESSAGE_PING_RESPONSE, 16, 8, { { 4, 1 } } },
    { NET_MESSAGE_CONTROLS, 130, sizeof(sNetworkControlMessage), { { 4, 1 }, { 1, 4 }, { 4, 2 }, { 1, 12 }, { 4, 1 } } },
    { NET_MESSAGE_REPEAT_CONTROLS, 131, 12, { { 4, 2 } } },
};

static_assert(sizeof(int) == 4 && sizeof(short) == 2, "the numbers on the way have these sizes");
static_assert(sizeof(sPacket_ChatMessage) == 4 + 2 * 0x18 && sizeof(sPacket_CarData) == 4 + 4 * 190
              && sizeof(sPacket_MinifigData) == 4 + 4 * 5 && sizeof(sPacket_NameData) == 4 + 2 * 10 + 4
              && sizeof(sPacket_RaceStarting) == 4 + 4 * (41 + NET_MOST_PLAYERS) && sizeof(sNetworkControlMessage) == 4 + 4 + 4 + 4 + 4 + 12 + 4, "no gaps");

int WriteNetMessage(const void *message, int size, unsigned char *to, int room)
{
    const unsigned char *from = (const unsigned char *)message;
    int type;
    if (size < (int)sizeof(type))
        return 0;
    memcpy(&type, from, sizeof(type));
    for (const sForm &form : Forms) {
        if (form.type != type)
            continue;
        const int length = 1 + form.size - (int)sizeof(type);
        if (size != form.size || room < length)
            return 0;
        from += sizeof(type);
        *to++ = form.sentType;
        for (const sNumbers &numbers : form.numbers) {
            for (int i = 0; i < numbers.count; i++) {
                unsigned int value = 0;
                if (numbers.bytes == 4) {
                    memcpy(&value, from, 4);
                } else if (numbers.bytes == 2) {
                    unsigned short half;
                    memcpy(&half, from, 2);
                    value = half;
                } else {
                    value = *from;
                }
                from += numbers.bytes;
                for (int shift = 8 * (numbers.bytes - 1); shift >= 0; shift -= 8)      // the highest byte first
                    *to++ = (unsigned char)(value >> shift & 0xff);
            }
        }
        return length;
    }
    return 0;
}

int ReadNetMessage(const unsigned char *from, int size, void *message, int room)
{
    unsigned char *to = (unsigned char *)message;
    if (size < 1)
        return 0;
    for (const sForm &form : Forms) {
        if (form.sentType != *from)
            continue;
        if (size != 1 + form.size - (int)sizeof(form.type) || room < form.size)
            return 0;
        from++;
        memcpy(to, &form.type, sizeof(form.type));
        to += sizeof(form.type);
        for (const sNumbers &numbers : form.numbers) {
            for (int i = 0; i < numbers.count; i++) {
                unsigned int value = 0;
                for (int j = 0; j < numbers.bytes; j++)
                    value = value << 8 | *from++;
                if (numbers.bytes == 4) {
                    memcpy(to, &value, 4);
                } else if (numbers.bytes == 2) {
                    const unsigned short half = (unsigned short)value;
                    memcpy(to, &half, 2);
                } else {
                    *to = (unsigned char)value;
                }
                to += numbers.bytes;
            }
        }
        return form.size;
    }
    return 0;
}

static bool IsWithin(int value, int from, int to) { return value >= from && value <= to; }

// Also false for what is not a number.
static bool IsPlace(const Vector &place)
{
    const float FARTHEST = 1000.0f;     // cars are a few units long
    for (float value : { place.x, place.y, place.z }) {
        if (!(value >= -FARTHEST && value <= FARTHEST))
            return false;
    }
    return true;
}

bool IsNetCarUsable(const sBrickCreationWrapper &car)
{
    const int blocks = (int)(sizeof(cLegoUniqueBlocks::m_blocks) / sizeof(sUniqueBlockData));
    if (!IsWithin(car.m_lead, 1, (int)std::size(car.m_bricks)) || !IsPlace(car.m_boundsMin) || !IsPlace(car.m_boundsMax))
        return false;
    if (car.m_f04 >= 3 && !IsWithin(car.m_f08, 0, (int)std::size(WheelData) - 1))      // older ones have the first wheels
        return false;
    for (int i = 0; i < car.m_lead; i++) {
        const sBrickCreationBrick &brick = car.m_bricks[i];
        if (!IsPlace(brick.pos) || !IsWithin(brick.uniqueId, 0, blocks - 1) || !IsWithin(brick.rotation, 0, 3))
            return false;
    }
    return true;
}

bool IsNetMinifigUsable(const sCharacterInfo &minifig, int heads, int faces, int torsos, int legs)
{
    return IsWithin(minifig.head, 0, heads - 1) && IsWithin(minifig.face, 0, faces - 1) && IsWithin(minifig.torso, 0, torsos - 1)
        && IsWithin(minifig.legs, 0, legs - 1);
}

bool IsNetRaceUsable(const sPacket_RaceStarting &race)
{
    const int MOST_LAPS = 99;
    const auto IsTrack = [](int world, int track, int laps) { return IsWithin(world, 0, 4) && IsWithin(track, 1, 5) && IsWithin(laps, 1, MOST_LAPS); };
    if (race.m_gameMode != 0 && race.m_gameMode != 2 && race.m_gameMode != 3)       // a race, a league, a battle
        return false;
    if (!IsTrack(race.m_raceSetting27f4, race.m_raceSetting27f8, race.m_laps))
        return false;
    if (!IsWithin(race.m_catchUp, 0, 1) || !IsWithin(race.m_numComputers, 0, MOST_RACERS - 1) || !IsWithin(race.m_strength, 0, NET_STRENGTHS - 1))
        return false;
    if (race.m_gameMode != 2)
        return true;
    if (!IsWithin(race.m_numEntries, 1, (int)std::size(race.m_entryA)))
        return false;
    for (int i = 0; i < race.m_numEntries; i++) {
        if (!IsTrack(race.m_entryA[i], race.m_entryB[i], race.m_entryC[i]))
            return false;
    }
    return true;
}

bool IsNetStartUsable(const sPacket_RaceStarting &race)
{
    if (!IsNetRaceUsable(race) || !IsWithin(race.m_numPlayers, 1, (int)std::size(race.m_ids)) || !IsWithin(race.m_inputDelay, 1, NET_LONGEST_INPUT_DELAY))
        return false;
    const int room = race.m_gameMode == 3 ? 0 : MOST_RACERS - race.m_numPlayers;     // the computer cannot fight a battle
    if (!IsWithin(race.m_numComputers, 0, room))
        return false;
    for (int i = 0; i < race.m_numPlayers; i++) {
        for (int j = 0; j < i; j++) {
            if (race.m_ids[i] == race.m_ids[j])
                return false;
        }
    }
    return true;
}

bool HasNetCarKnownBlocks(const sBrickCreationWrapper &car, const sUniqueBlockData *blocks, int count)
{
    for (int i = 0; i < car.m_lead; i++) {
        const int block = car.m_bricks[i].uniqueId;
        if (!IsWithin(block, 0, count - 1) || (blocks[block].type == 0) != (i == car.m_lead - 1))
            return false;
    }
    return true;
}

unsigned short CleanNetLetter(unsigned short letter)
{
    return letter >= ' ' && letter < 0x100 && letter != '~' ? letter : (unsigned short)'?';
}

void CleanNetText(unsigned short *text, int size)
{
    bool isEnd = false;
    for (int i = 0; i < size; i++) {
        isEnd = isEnd || i == size - 1 || text[i] == 0;
        text[i] = isEnd ? (unsigned short)0 : CleanNetLetter(text[i]);
    }
}

void CleanNetName(const char *name, unsigned short *out, int size)
{
    int i = 0;
    for (; i + 1 < size && name[i] != 0; i++)
        out[i] = CleanNetLetter((unsigned char)name[i]);
    out[i] = 0;
}
