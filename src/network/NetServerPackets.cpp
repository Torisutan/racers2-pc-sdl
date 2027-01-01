// NetServerPackets.cpp -- include/NetServerPackets.h. Port only.
#include "NetServerPackets.h"
#include <string.h>

void NetCode(unsigned char *code, const unsigned char *publicKey)
{
    unsigned char hash[NET_KEY_SIZE];
    static const unsigned char NAME[] = { 'L', 'R', '2', ' ', 'h', 'o', 's', 't' };
    NetKeyedHash(hash, NAME, sizeof(NAME), publicKey, NET_KEY_SIZE);
    memcpy(code, hash, (size_t)NET_CODE_SIZE);
}

void WriteNetAddress(unsigned char *to, const sPlatformAddress &address)
{
    for (int i = 0; i < 4; i++)
        WriteNet32(to + 4 * i, address.host[i]);
    WriteNet16(to + 16, address.port);
}

sPlatformAddress ReadNetAddress(const unsigned char *from)
{
    sPlatformAddress address = { { 0, 0, 0, 0 }, 0, 0 };
    for (int i = 0; i < 4; i++)
        address.host[i] = ReadNet32(from + 4 * i);
    address.port = ReadNet16(from + 16);
    return address;
}

// A house has one IPv4 address, or at least one IPv6 network of 64 bits, in which it can choose the rest.
bool IsSameNetPlace(const sPlatformAddress &a, const sPlatformAddress &b)
{
    if (IsNetIPv4(a) || IsNetIPv4(b))
        return IsNetIPv4(a) && IsNetIPv4(b) && a.host[3] == b.host[3];
    return a.host[0] == b.host[0] && a.host[1] == b.host[1];
}

void WriteNetListing(unsigned char *to, const sNetListing &game)
{
    WriteNet32(to, game.dataSum);
    to[4] = (unsigned char)game.players;
    to[5] = (unsigned char)game.mostPlayers;
    memcpy(to + 6, game.name, sizeof(game.name));
}

bool ReadNetListing(sNetListing &game, const unsigned char *from)
{
    game.dataSum = ReadNet32(from);
    game.players = from[4];
    game.mostPlayers = from[5];
    memcpy(game.name, from + 6, sizeof(game.name));
    game.name[NET_LISTED_NAME_SIZE - 1] = 0;
    return game.players >= 1 && game.players <= game.mostPlayers;
}

static const char LETTERS[] = "0123456789ABCDEFGHJKMNPQRSTVWXYZ";       // 5 bits each

void NetCodeToText(char *text, const unsigned char *code)
{
    unsigned int bits = 0;
    int count = 0, letters = 0;
    for (int i = 0; i < NET_CODE_SIZE; i++) {
        bits = (bits << 8 | code[i]) & 0xffff;
        for (count += 8; count >= 5; count -= 5) {
            if (letters > 0 && letters % 4 == 0)
                *text++ = '-';
            *text++ = LETTERS[bits >> (count - 5) & 31];
            letters++;
        }
    }
    *text = 0;
}

bool NetCodeFromText(unsigned char *code, const char *text)
{
    unsigned int bits = 0;
    int count = 0, size = 0;
    for (; *text != 0; text++) {
        char letter = *text;
        if (letter == '-' || letter == ' ')
            continue;
        if (letter >= 'a' && letter <= 'z')
            letter = (char)(letter - 'a' + 'A');
        if (letter == 'O')
            letter = '0';
        if (letter == 'I' || letter == 'L')
            letter = '1';
        const char *const found = strchr(LETTERS, letter);
        if (!found)
            return false;
        bits = (bits << 5 | (unsigned int)(found - LETTERS)) & 0xffff;
        count += 5;
        if (count >= 8) {
            if (size == NET_CODE_SIZE)
                return false;
            count -= 8;
            code[size++] = (unsigned char)(bits >> count & 0xff);
        }
    }
    return size == NET_CODE_SIZE && count == 0;
}
