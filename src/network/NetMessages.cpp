// NetMessages.cpp -- include/NetMessages.h. Port only.
#include "NetMessages.h"
#include <string.h>

struct sNumbers {
    int bytes, count;       // so many numbers of 1, 2 or 4 bytes
};
struct sForm {
    int           type;     // eNetMessage
    unsigned char sentType; // the first byte on the way
    int           size;     // of the structure
    sNumbers      numbers[3];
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
    { NET_MESSAGE_START_RACE, 8, sizeof(sPacket_RaceStarting), { { 4, 5 + 8 + 1 + 30 + 2 } } },
    { NET_MESSAGE_SYNC_PULSE, 9, 8, { { 4, 1 } } },
    { NET_MESSAGE_PLAYER_GONE, 10, 12, { { 4, 2 } } },
    { NET_MESSAGE_GAME_OVER, 11, 8, { { 4, 1 } } },
    { NET_MESSAGE_NEXT_RACE, 12, 8, { { 4, 1 } } },
    { NET_MESSAGE_SAME_RACE, 13, 8, { { 4, 1 } } },
    { NET_MESSAGE_SEND_AGAIN, 14, 8, { { 4, 1 } } },
    { NET_MESSAGE_GAME_ID, 128, 12, { { 4, 2 } } },
    { NET_MESSAGE_OWN_GAME_ID, 129, 12, { { 4, 2 } } },
    { NET_MESSAGE_CONTROLS, 130, sizeof(sNetworkControlMessage), { { 4, 1 }, { 1, 4 }, { 4, 1 } } },
    { NET_MESSAGE_REPEAT_CONTROLS, 131, 8, { { 4, 1 } } },
};

static_assert(sizeof(int) == 4 && sizeof(short) == 2, "the numbers on the way have these sizes");
static_assert(sizeof(sPacket_ChatMessage) == 4 + 2 * 0x18 && sizeof(sPacket_CarData) == 4 + 4 * 190
              && sizeof(sPacket_MinifigData) == 4 + 4 * 5 && sizeof(sPacket_NameData) == 4 + 2 * 10 + 4
              && sizeof(sPacket_RaceStarting) == 4 + 4 * 46 && sizeof(sNetworkControlMessage) == 4 + 4 + 4 + 4, "no gaps");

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
