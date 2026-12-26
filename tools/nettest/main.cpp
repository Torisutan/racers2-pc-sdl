// Tests include/NetConnection.h with a network that is only calculated: it loses, doubles and swaps packets, always the same ones.
// Its clock is calculated too, so nothing depends on the speed of the computer. Exit code 1: something failed.
#include <cstddef>
#include <stdio.h>
#include <string.h>
#include <vector>
#include "NetConnection.h"
#include "PlatformNetwork.h"

static int failed;
#define CHECK(x) do { if (!(x)) { printf("FAILED line %d: %s\n", __LINE__, #x); failed = 1; } } while (0)
static_assert(NET_PACKET_SIZE == PLATFORM_PACKET_SIZE, "the connection fills the packets of the platform layer");

typedef std::vector<unsigned char> Bytes;

struct cDice {      // xorshift32: the same numbers on every system
    unsigned int state;
    explicit cDice(unsigned int seed) : state(seed) {}
    unsigned int Next()
    {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        return state;
    }
    int Below(int limit) { return (int)(Next() % (unsigned int)limit); }
};

struct sNetworkQuality {
    int lost, doubled;              // percent
    int shortest, longest;          // milliseconds on the way
};

struct cSide : cNetConnectionUser {
    struct sFlying {
        unsigned int time;          // since the start of the test
        Bytes packet;
    };
    cDice &dice;
    sNetworkQuality quality;
    unsigned int time;
    std::vector<sFlying> flying;    // to the other side
    std::vector<Bytes> sure, lossy;
    int packets;
    Bytes answer;                   // sent when a message comes
    bool endsOnMessage;

    cSide(cDice &dice_, const sNetworkQuality &quality_) : dice(dice_), quality(quality_), time(0), packets(0), endsOnMessage(false) {}

    void SendPacket(cNetConnection &, const unsigned char *packet, int size) override
    {
        CHECK(size >= NET_PACKET_HEADER && size <= NET_PACKET_SIZE);
        packets++;
        if (dice.Below(100) < quality.lost)
            return;
        const int copies = dice.Below(100) < quality.doubled ? 2 : 1;
        for (int i = 0; i < copies; i++) {
            const int delay = quality.shortest + dice.Below(quality.longest - quality.shortest + 1);
            flying.push_back({ time + (unsigned int)delay, Bytes(packet, packet + size) });
        }
    }
    void TakeMessage(cNetConnection &connection, const unsigned char *message, int size, eNetDelivery delivery) override
    {
        (delivery == NET_SURELY ? sure : lossy).push_back(Bytes(message, message + size));
        if (!answer.empty())
            CHECK(connection.Send(answer.data(), (int)answer.size(), NET_SURELY));
        if (endsOnMessage)
            connection.End();
    }
};

struct cPair {
    cDice dice;
    cSide sideA, sideB;
    unsigned int start, time;
    cNetConnection a, b;

    cPair(unsigned int seed, const sNetworkQuality &quality, unsigned int clock = 0xfffffc00u)      // starts again at 0 after a second
        : dice(seed), sideA(dice, quality), sideB(dice, quality), start(clock), time(0), a(sideA, 0x12345678, 5000, clock),
          b(sideB, 0x12345678, 5000, clock) {}
    unsigned int Now() const { return start + time; }

    void Arrive(cSide &from, cNetConnection &to)
    {
        for (size_t i = 0; i < from.flying.size();) {
            if (from.flying[i].time > time) {
                i++;
                continue;
            }
            const Bytes packet = from.flying[i].packet;
            from.flying.erase(from.flying.begin() + (std::ptrdiff_t)i);
            to.TakePacket(packet.data(), (int)packet.size(), Now());
        }
    }
    void Step(unsigned int milliseconds = 10)
    {
        time += milliseconds;
        sideA.time = sideB.time = time;
        Arrive(sideA, b);
        Arrive(sideB, a);
        a.Update(Now());
        b.Update(Now());
    }
};

static Bytes MakeMessage(cDice &dice, unsigned int number, int longest)
{
    Bytes message((size_t)(4 + dice.Below(longest - 3)));
    for (size_t i = 0; i < message.size(); i++)
        message[i] = (unsigned char)dice.Next();
    for (int i = 0; i < 4; i++)
        message[(size_t)i] = (unsigned char)(number >> (8 * i));
    return message;
}

static unsigned int NumberOf(const Bytes &message)
{
    return message[0] | (unsigned int)message[1] << 8 | (unsigned int)message[2] << 16 | (unsigned int)message[3] << 24;
}

// Both sides send both kinds all the time.
static void TestTraffic(const char *name, const sNetworkQuality &quality, int count, int longest)
{
    cPair pair(4711, quality);
    cDice content(815);
    std::vector<Bytes> sureA, sureB, lossyA, lossyB;
    const unsigned int limit = (unsigned int)count * 400 + 60000;
    while (pair.time < limit && (pair.sideB.sure.size() < (size_t)count || pair.sideA.sure.size() < (size_t)count)) {
        for (int i = 0; i < 3; i++) {
            if (sureA.size() < (size_t)count) {
                const Bytes message = MakeMessage(content, (unsigned int)sureA.size(), longest);
                if (pair.a.Send(message.data(), (int)message.size(), NET_SURELY))
                    sureA.push_back(message);
            }
            if (sureB.size() < (size_t)count) {
                const Bytes message = MakeMessage(content, (unsigned int)sureB.size(), longest);
                if (pair.b.Send(message.data(), (int)message.size(), NET_SURELY))
                    sureB.push_back(message);
            }
        }
        const Bytes a = MakeMessage(content, (unsigned int)lossyA.size(), 40), b = MakeMessage(content, (unsigned int)lossyB.size(), 40);
        CHECK(pair.a.Send(a.data(), (int)a.size(), NET_ONCE_AT_MOST) && pair.b.Send(b.data(), (int)b.size(), NET_ONCE_AT_MOST));
        lossyA.push_back(a);
        lossyB.push_back(b);
        pair.Step();
    }
    CHECK(pair.a.GetState() == NET_OPEN && pair.b.GetState() == NET_OPEN);
    CHECK(pair.sideB.sure == sureA && pair.sideA.sure == sureB && sureA.size() == (size_t)count && sureB.size() == (size_t)count);

    const std::vector<Bytes> *sent[2] = { &lossyA, &lossyB }, *come[2] = { &pair.sideB.lossy, &pair.sideA.lossy };
    double arrived[2];
    for (int i = 0; i < 2; i++) {
        std::vector<char> seen(sent[i]->size());
        for (const Bytes &message : *come[i]) {
            const unsigned int number = message.size() >= 4 ? NumberOf(message) : 0xffffffffu;
            const bool known = number < seen.size() && !seen[number] && message == (*sent[i])[number];
            CHECK(known);
            if (known)
                seen[number] = 1;
        }
        arrived[i] = 100.0 * (double)come[i]->size() / (double)sent[i]->size();
        CHECK(arrived[i] > 97.0 - quality.lost);
    }
    // The confirmation of the last ones.
    for (int i = 0; i < 2000 && !(pair.a.IsAllConfirmed() && pair.b.IsAllConfirmed()); i++)
        pair.Step();
    CHECK(pair.a.IsAllConfirmed() && pair.b.IsAllConfirmed());
    const unsigned int least = 2 * (unsigned int)quality.shortest, most = 2 * (unsigned int)quality.longest + 40;
    CHECK(pair.a.GetRoundTrip() >= least && pair.a.GetRoundTrip() <= most);
    printf("%s: %d messages each way in %.1f s of its clock, %d packets, round trip %u ms, of the others %.1f and %.1f %% arrived\n", name,
           count, pair.time / 1000.0, pair.sideA.packets + pair.sideB.packets, pair.a.GetRoundTrip(), arrived[0], arrived[1]);
}

// Exactly these bytes, on every system: otherwise they could not play with each other.
static void TestFormat()
{
    cDice dice(1);
    const sNetworkQuality good = { 0, 0, 0, 0 };
    cSide side(dice, good), other(dice, good);
    cNetConnection connection(side, 0xa1b2c3d4, 5000, 0);
    CHECK(connection.Send("\x01\x02\x03", 3, NET_SURELY) && connection.Send("\xff", 1, NET_ONCE_AT_MOST));
    connection.Update(0);
    const Bytes expected = { 'L', 'R', 1, 0, 0xa1, 0xb2, 0xc3, 0xd4, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0xff, 7, 0, 0, 0, 3, 1, 2, 3 };
    CHECK(side.flying.size() == 1 && side.flying[0].packet == expected);

    // Part 0 is missing, 1 and 3 have come: the answer names 0 as expected and sets bits 0 and 2.
    const Bytes parts = { 'L', 'R', 1, 0, 0xa1, 0xb2, 0xc3, 0xd4, 0, 0, 0, 0, 0, 0, 7, 0, 1, 0, 0, 7, 0, 3, 0, 1, 9 };
    cNetConnection answering(other, 0xa1b2c3d4, 5000, 0);
    answering.TakePacket(parts.data(), (int)parts.size(), 0);
    answering.Update(0);
    const Bytes answer = { 'L', 'R', 1, 0, 0xa1, 0xb2, 0xc3, 0xd4, 0, 0, 0, 0, 0, 5 };
    CHECK(other.flying.size() == 1 && other.flying[0].packet == answer && other.sure.empty());

    answering.End();
    const Bytes end = { 'L', 'R', 1, 1, 0xa1, 0xb2, 0xc3, 0xd4 };
    CHECK(other.flying.size() == 4 && other.flying[1].packet == end);
}

static void TestLimits()
{
    const sNetworkQuality good = { 0, 0, 5, 5 };
    cPair pair(3, good);
    static unsigned char data[NET_MESSAGE_SIZE + 1];
    for (int i = 0; i < NET_MESSAGE_SIZE; i++)
        data[i] = (unsigned char)(i * 13);
    CHECK(!pair.a.Send(data, NET_MESSAGE_SIZE + 1, NET_SURELY) && !pair.a.Send(data, NET_PART_SIZE + 1, NET_ONCE_AT_MOST));
    CHECK(!pair.a.Send(data, -1, NET_SURELY));
    const int sizes[] = { 0, 1, NET_PART_SIZE - 1, NET_PART_SIZE, NET_PART_SIZE + 1, NET_PART_SIZE * 2, NET_MESSAGE_SIZE };
    for (int size : sizes)
        CHECK(pair.a.Send(data, size, NET_SURELY));
    CHECK(pair.a.Send(data, NET_PART_SIZE, NET_ONCE_AT_MOST) && pair.a.Send(0, 0, NET_ONCE_AT_MOST));
    for (int i = 0; i < 20; i++)
        pair.Step();
    CHECK(pair.sideB.sure.size() == 7 && pair.sideB.lossy.size() == 2);
    for (size_t i = 0; i < pair.sideB.sure.size() && i < 7; i++)
        CHECK(pair.sideB.sure[i] == Bytes(data, data + sizes[i]));

    // A full queue says so and loses nothing.
    int taken = 0;
    while (taken < 1000 && pair.a.Send(data, 10, NET_SURELY))
        taken++;
    CHECK(taken == NET_QUEUE);
    for (int i = 0; i < 100; i++)
        pair.Step();
    CHECK(pair.sideB.sure.size() == 7u + NET_QUEUE && pair.a.IsAllConfirmed() && pair.a.Send(data, 10, NET_SURELY));
}

static void TestEnd()
{
    const sNetworkQuality good = { 0, 0, 5, 5 };
    {
        cPair pair(5, good);        // nothing to say: both stay, for longer than the limit
        CHECK(!pair.a.HasAnswered());
        for (int i = 0; i < 2000; i++)
            pair.Step();
        CHECK(pair.a.GetState() == NET_OPEN && pair.b.GetState() == NET_OPEN && pair.a.HasAnswered());
        CHECK(pair.sideA.packets >= 30 && pair.sideA.packets <= 45);
        pair.a.End();
        CHECK(pair.a.GetState() == NET_ENDED_HERE && !pair.a.Send("x", 1, NET_SURELY));
        pair.Step();
        CHECK(pair.b.GetState() == NET_ENDED_THERE);
    }
    {
        cPair pair(6, good);        // one side disappears without a word
        pair.Step(1000);
        pair.Step();
        pair.Step();
        pair.sideA.quality.lost = 100;
        unsigned int silent = 0;
        while (silent < 10000 && pair.b.GetState() == NET_OPEN) {
            pair.Step();
            silent += 10;
        }
        CHECK(pair.b.GetState() == NET_SILENT && silent >= 5000 && silent <= 5100);
    }
    {
        cPair pair(7, good);        // answering and ending while a message is being delivered
        pair.sideB.answer = Bytes(700, 9);
        CHECK(pair.a.Send("x", 1, NET_SURELY));
        for (int i = 0; i < 10; i++)
            pair.Step();
        CHECK(pair.sideA.sure.size() == 1 && pair.sideA.sure[0] == pair.sideB.answer);
        pair.sideB.answer.clear();
        pair.sideB.endsOnMessage = true;
        CHECK(pair.a.Send("y", 1, NET_SURELY) && pair.a.Send("z", 1, NET_SURELY));
        for (int i = 0; i < 10; i++)
            pair.Step();
        CHECK(pair.sideB.sure.size() == 2 && pair.a.GetState() == NET_ENDED_THERE);
    }
}

// Packets of others, damaged ones and nonsense must neither crash nor pass as messages of this connection.
static void TestNonsense()
{
    const sNetworkQuality good = { 0, 0, 0, 0 };
    cPair pair(8, good);
    CHECK(pair.a.Send("hello", 5, NET_SURELY));
    pair.a.Update(pair.Now());
    const Bytes packet = pair.sideA.flying[0].packet;
    for (size_t size = 0; size < packet.size(); size++)
        pair.b.TakePacket(packet.data(), (int)size, pair.Now());
    Bytes other = packet;
    other[7] ^= 1;      // another connection
    pair.b.TakePacket(other.data(), (int)other.size(), pair.Now());
    other = packet;
    other[2]++;         // another protocol
    pair.b.TakePacket(other.data(), (int)other.size(), pair.Now());
    CHECK(pair.sideB.sure.empty() && pair.b.GetState() == NET_OPEN);
    pair.b.TakePacket(packet.data(), (int)packet.size(), pair.Now());
    CHECK(pair.sideB.sure.size() == 1);

    // A piece from the middle of a message that has never begun.
    Bytes middle = packet;
    middle[16] = 1;
    middle[14] = 1;
    pair.b.TakePacket(middle.data(), (int)middle.size(), pair.Now());
    CHECK(pair.b.GetState() == NET_BROKEN);

    cDice dice(99);
    for (int round = 0; round < 300; round++) {
        cPair target((unsigned int)round + 1, good);
        for (int i = 0; i < 200; i++) {
            Bytes nonsense(packet);
            nonsense.resize((size_t)(8 + dice.Below(NET_PACKET_SIZE + 60)));
            const int changes = dice.Below(40);
            for (int j = 0; j < changes; j++)
                nonsense[(size_t)dice.Below((int)nonsense.size())] = (unsigned char)dice.Next();
            target.b.TakePacket(nonsense.data(), (int)nonsense.size(), target.Now());
            target.b.Update(target.Now());
            target.sideB.flying.clear();
        }
        for (const Bytes &message : target.sideB.sure)
            CHECK(message.size() <= (size_t)NET_MESSAGE_SIZE);
    }
}

int main()
{
    TestFormat();
    TestLimits();
    TestEnd();
    TestNonsense();
    TestTraffic("cable", { 0, 0, 1, 2 }, 5000, 800);
    TestTraffic("internet", { 2, 1, 20, 60 }, 5000, 800);
    TestTraffic("bad", { 30, 20, 10, 300 }, 3000, NET_MESSAGE_SIZE);
    TestTraffic("many", { 5, 5, 5, 30 }, 70000, 40);     // the 16 bits of the numbers start again
    printf(failed ? "network: FAILED\n" : "network: ok\n");
    return failed;
}
