// Tests include/NetConnection.h and NetSession.h with a network that is only calculated: it loses, doubles and swaps packets, always the same ones.
// Its clock is calculated too, so nothing depends on the speed of the computer. Exit code 1: something failed.
#include <algorithm>
#include <cstddef>
#include <deque>
#include <memory>
#include <optional>
#include <stdio.h>
#include <string.h>
#include <vector>
#include "NetCipher.h"
#include "NetConnection.h"
#include "NetIntroduction.h"
#include "NetServer.h"
#include "NetSession.h"
#include "NetRoom.h"
#include "NetStepRace.h"
#include "NetSteps.h"
#include "PlatformNetwork.h"

static int failed;
#define CHECK(x) do { if (!(x)) { printf("FAILED line %d: %s\n", __LINE__, #x); failed = 1; } } while (0)
static_assert(NET_PACKET_SIZE + NET_PACKET_HEADER == PLATFORM_PACKET_SIZE, "a relayed packet of the connection fills one of the platform layer");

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
    void Fill(unsigned char *bytes, int size)
    {
        for (int i = 0; i < size; i++)
            bytes[i] = (unsigned char)Next();
    }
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

// The other side of a connection, made by hand from the description in docs/NETWORK.md, to look into packets and to make some that the game would not.
struct cHand {
    cNetHandshake  handshake;
    const bool     isGuest;
    const Bytes    number;
    cNetCipher     sending, receiving;
    uint64_t       counter;

    static Bytes Header(int kind, const Bytes &number)
    {
        Bytes header = { 'L', 'R', NET_PROTOCOL, (unsigned char)kind };
        header.insert(header.end(), number.begin(), number.end());
        return header;
    }
    cHand(bool isGuest_, const Bytes &number_, const unsigned char *hostKey, const unsigned char *freshKey)
        : handshake(isGuest_, Header(5, number_).data(), 8, hostKey, freshKey), isGuest(isGuest_), number(number_), counter(0) {}
    Bytes Greet()               // the open or the answer packet
    {
        Bytes packet = Header(isGuest ? 5 : 6, number);
        packet.resize(56);
        CHECK(handshake.Write(packet.data() + 8, 0, 0));
        if (handshake.IsDone())
            handshake.GetCiphers(sending, receiving);
        return packet;
    }
    bool Take(const Bytes &packet)
    {
        unsigned char nothing[1];
        const bool isGood = packet.size() == 56 && Bytes(packet.begin(), packet.begin() + 8) == Header(isGuest ? 6 : 5, number) && handshake.Read(nothing, packet.data() + 8, 48);
        if (handshake.IsDone())
            handshake.GetCiphers(sending, receiving);
        return isGood;
    }
    Bytes Seal(const Bytes &content, int kind = 0)
    {
        Bytes packet = Header(kind, number);
        for (int i = 56; i >= 0; i -= 8)
            packet.push_back((unsigned char)(counter >> i & 0xff));
        packet.resize(16 + content.size() + 16);
        sending.Seal(packet.data() + 16, content.data(), (int)content.size(), packet.data(), 16, counter++);
        return packet;
    }
    // What is inside, with the kind before it. Empty: not sealed by the other side.
    Bytes Open(const Bytes &packet) const
    {
        if (packet.size() < 32 || Bytes(packet.begin(), packet.begin() + 8) != Header(packet[3], number))
            return {};
        uint64_t count = 0;
        for (size_t i = 8; i < 16; i++)
            count = count << 8 | packet[i];
        Bytes content(packet.size() - 31, packet[3]);
        content.resize(packet.size() - 31 + 1);
        if (!receiving.Open(content.data() + 1, packet.data() + 16, (int)packet.size() - 16, packet.data(), 16, count))
            return {};
        content.pop_back();
        return content;
    }
};

struct cPairKeys {
    sNetKeys guest, host;
    explicit cPairKeys(cDice dice)
    {
        dice.Fill(host.host, NET_KEY_SIZE);
        dice.Fill(host.fresh, NET_KEY_SIZE);
        dice.Fill(guest.fresh, NET_KEY_SIZE);
        NetPublicKey(guest.host, host.host);
    }
};

struct cPair {
    cDice dice;
    cSide sideA, sideB;
    unsigned int start, time;
    const cPairKeys keys;
    cNetConnection a, b;            // the guest and the host

    cPair(unsigned int seed, const sNetworkQuality &quality, unsigned int clock = 0xfffffc00u)      // starts again at 0 after a second
        : dice(seed), sideA(dice, quality), sideB(dice, quality), start(clock), time(0), keys(dice),
          a(sideA, 0x12345678, true, keys.guest, 5000, clock), b(sideB, 0x12345678, false, keys.host, 5000, clock) {}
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
    void Greet()                    // until both know that the other one is there
    {
        for (int i = 0; i < 3000 && !(a.HasAnswered() && b.HasAnswered()); i++)
            Step();
        CHECK(a.HasAnswered() && b.HasAnswered());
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
    pair.Greet();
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
    const cPairKeys keys(cDice(17));
    const Bytes number = { 0xa1, 0xb2, 0xc3, 0xd4 };
    cNetConnection connection(side, 0xa1b2c3d4, true, keys.guest, 5000, 0);
    CHECK(connection.Send("\x01\x02\x03", 3, NET_SURELY) && connection.Send("\xff", 1, NET_ONCE_AT_MOST));
    connection.Update(0);
    cHand host(false, number, keys.host.host, keys.host.fresh);
    CHECK(side.flying.size() == 1 && host.Take(side.flying[0].packet) && !connection.HasKeys());
    connection.Update(249);
    CHECK(side.flying.size() == 1);
    connection.Update(250);
    CHECK(side.flying.size() == 2 && side.flying[1].packet == side.flying[0].packet);
    const Bytes answered = host.Greet();
    Bytes forged = answered;
    forged[20] ^= 1;
    connection.TakePacket(forged.data(), (int)forged.size(), 250);      // of somebody who has not got the key; the right one still counts
    CHECK(!connection.HasKeys());
    connection.TakePacket(answered.data(), (int)answered.size(), 250);
    CHECK(connection.HasKeys() && !connection.HasAnswered());
    connection.Update(250);
    const Bytes expected = { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0xff, 7, 0, 0, 0, 3, 1, 2, 3 };
    CHECK(side.flying.size() == 3 && host.Open(side.flying[2].packet) == expected);
    CHECK(Bytes(side.flying[2].packet.begin() + 8, side.flying[2].packet.begin() + 16) == Bytes(8, 0));
    // All bytes of it, for the comparison of the systems.
    for (unsigned char byte : side.flying[2].packet)
        printf("%02x", byte);
    printf("\n");

    // Part 0 is missing, 1 and 3 have come: the answer names 0 as expected and sets bits 0 and 2.
    cNetConnection answering(other, 0xa1b2c3d4, false, keys.host, 5000, 0);
    cHand guest(true, number, keys.guest.host, keys.guest.fresh);
    const Bytes greeting = guest.Greet();
    CHECK(greeting == side.flying[0].packet);
    for (int i = 0; i < 2; i++)
        answering.TakePacket(greeting.data(), (int)greeting.size(), 0);
    CHECK(other.flying.size() == 2 && other.flying[0].packet == answered && other.flying[1].packet == answered);
    answering.Update(1000);
    CHECK(other.flying.size() == 2 && guest.Take(answered));            // says nothing more before the guest has shown that it has the keys
    const Bytes parts = guest.Seal({ 0, 0, 0, 0, 0, 0, 7, 0, 1, 0, 0, 7, 0, 3, 0, 1, 9 });
    answering.TakePacket(parts.data(), (int)parts.size(), 0);
    answering.Update(1000);
    CHECK(other.flying.size() == 3 && guest.Open(other.flying[2].packet) == Bytes({ 0, 0, 0, 0, 0, 0, 5 }) && other.sure.empty());

    answering.End();
    CHECK(other.flying.size() == 6 && guest.Open(other.flying[3].packet) == Bytes({ 1 }));
    CHECK(other.flying[4].packet == other.flying[3].packet && other.flying[5].packet == other.flying[3].packet);
}

// Packets that were recorded and come again, in any order, and those of somebody without the keys.
static void TestSealing()
{
    cDice dice(1);
    cSide side(dice, { 0, 0, 0, 0 });
    const cPairKeys keys(cDice(18));
    const Bytes number = { 0, 0, 0, 5 };
    cNetConnection connection(side, 5, false, keys.host, 5000, 0);
    cHand guest(true, number, keys.guest.host, keys.guest.fresh);
    const auto Give = [&](const Bytes &packet, unsigned int now) { connection.TakePacket(packet.data(), (int)packet.size(), now); };
    Give(guest.Greet(), 0);
    CHECK(side.flying.size() == 1 && guest.Take(side.flying[0].packet));

    const auto Lossy = [](int i) { return Bytes({ 0, 0, 0, 0, 0, 0, 0, 0, (unsigned char)i, 0, 1, (unsigned char)i }); };
    std::vector<Bytes> packets;
    for (int i = 0; i < 60; i++)
        packets.push_back(guest.Seal(Lossy(i)));
    for (int i = 0; i < 60; i++)
        Give(packets[(size_t)(i * 7 % 60)], 0);         // each once, in another order
    CHECK(side.lossy.size() == 60);
    for (const Bytes &packet : packets)
        Give(packet, 4000);                             // again: no sign of life either
    CHECK(side.lossy.size() == 60);
    connection.Update(5000);
    CHECK(connection.GetState() == NET_OPEN);

    guest.counter += 1000;                              // many got lost
    const Bytes late = guest.Seal(Lossy(60));
    guest.counter += 255;
    Give(guest.Seal(Lossy(61)), 100);
    CHECK(side.lossy.size() == 61);
    Give(late, 100);                                    // 256 before the newest: too old to say whether it has come
    CHECK(side.lossy.size() == 61);
    guest.counter = 0xfffffffffull;
    Give(guest.Seal(Lossy(62)), 200);
    CHECK(side.lossy.size() == 62);

    // Changed at any place, in the open or in the sealed part; not sealed at all; sealed for the other direction.
    const Bytes good = guest.Seal(Lossy(63)), end = guest.Seal({}, 1);
    for (size_t i = 0; i < good.size(); i++) {
        Bytes changed = good;
        changed[i] ^= 4;
        Give(changed, 4900);
        changed = end;
        if (i < changed.size()) {
            changed[i] ^= 4;
            Give(changed, 4900);
        }
    }
    Give(cHand::Header(1, number), 4900);
    connection.Update(300);
    for (const cSide::sFlying &flying : side.flying)
        Give(flying.packet, 4900);
    CHECK(side.lossy.size() == 62 && connection.GetState() == NET_OPEN);
    Give(good, 300);
    CHECK(side.lossy.size() == 63);
    Give(good, 4900);                                   // once more
    connection.Update(5301);                            // none of the others counted as a sign of life
    CHECK(connection.GetState() == NET_SILENT);

    // A guest with the key of another host, and one with a key that no host can have.
    const cPairKeys others(cDice(19));
    cNetConnection right(side, 5, false, keys.host, 5000, 0);
    cHand wrong(true, number, others.guest.host, others.guest.fresh);
    side.flying.clear();
    const Bytes greeting = wrong.Greet();
    right.TakePacket(greeting.data(), (int)greeting.size(), 0);
    CHECK(side.flying.empty() && !right.HasKeys());
    sNetKeys zeros = keys.guest;
    memset(zeros.host, 0, sizeof(zeros.host));
    cNetConnection impossible(side, 5, true, zeros, 5000, 0);
    impossible.Update(0);
    CHECK(impossible.GetState() == NET_BROKEN && side.flying.empty());
}

static void TestLimits()
{
    const sNetworkQuality good = { 0, 0, 5, 5 };
    cPair pair(3, good);
    pair.Greet();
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
        pair.Greet();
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
        pair.Greet();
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

// Packets of others, damaged ones and nonsense must neither crash nor pass as messages of this connection. Most of it is sealed, or it would not even be read.
static void TestNonsense()
{
    const sNetworkQuality good = { 0, 0, 0, 0 };
    cPair pair(8, good);
    pair.Greet();
    pair.sideA.flying.clear();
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

    const Bytes number = { 0, 0, 0, 9 };
    const Bytes content = { 0, 0, 0, 0, 0, 0, 7, 0, 0, 0, 5, 'h', 'e', 'l', 'l', 'o' };
    const auto Greet = [&](cNetConnection &host, cSide &side, cHand &guest) {
        const Bytes greeting = guest.Greet();
        host.TakePacket(greeting.data(), (int)greeting.size(), 0);
        CHECK(!side.flying.empty() && guest.Take(side.flying[0].packet));
        side.flying.clear();
    };
    cDice dice(99);
    {
        // A piece from the middle of a message that has never begun.
        const cPairKeys keys(dice);
        cSide side(dice, good);
        cNetConnection target(side, 9, false, keys.host, 5000, 0);
        cHand guest(true, number, keys.guest.host, keys.guest.fresh);
        Greet(target, side, guest);
        Bytes middle = content;
        middle[6] = 1;
        const Bytes sealed = guest.Seal(middle);
        target.TakePacket(sealed.data(), (int)sealed.size(), 0);
        CHECK(target.GetState() == NET_BROKEN && side.sure.empty());
    }
    for (int round = 0; round < 300; round++) {
        dice.Next();
        const cPairKeys keys(dice);
        cSide side(dice, good);
        cNetConnection target(side, 9, false, keys.host, 5000, 0);
        cHand guest(true, number, keys.guest.host, keys.guest.fresh);
        Greet(target, side, guest);
        for (int i = 0; i < 200; i++) {
            Bytes nonsense(content);
            nonsense.resize((size_t)dice.Below(NET_PACKET_SIZE + 60));
            for (int changes = dice.Below(40); changes > 0 && !nonsense.empty(); changes--)
                nonsense[(size_t)dice.Below((int)nonsense.size())] = (unsigned char)dice.Next();
            Bytes sealed = guest.Seal(nonsense);
            if (dice.Below(4) == 0)
                sealed[(size_t)dice.Below((int)sealed.size())] = (unsigned char)dice.Next();
            target.TakePacket(sealed.data(), (int)sealed.size(), 0);
            target.Update(0);
            side.flying.clear();
        }
        for (const Bytes &message : side.sure)
            CHECK(message.size() <= (size_t)NET_MESSAGE_SIZE);
    }
}

// Computers in one local network, each with a session.
struct cComputer;
struct cNetwork {
    struct sFlying {
        unsigned int time;
        sPlatformAddress from, to;
        Bytes packet;
    };
    cDice dice;
    sNetworkQuality quality;
    unsigned int time;
    std::vector<sFlying> flying;
    std::vector<cComputer *> computers;
    cNetRoom *room = nullptr;           // on a server
    const sPlatformAddress roomAddress = { { 0, 0, 0xffff, 0x0a0000ffu }, 0, 2310 };

    cNetwork(unsigned int seed, const sNetworkQuality &quality_) : dice(seed), quality(quality_), time(0) {}
    unsigned int Now() const { return 0xffffff00u + time; }
    void Step(int count = 1);
    void Send(const sPlatformAddress &from, const sPlatformAddress &to, const unsigned char *packet, int size)
    {
        CHECK(size >= NET_PACKET_HEADER && size <= NET_PACKET_SIZE);
        if (dice.Below(100) < quality.lost)
            return;
        const int copies = dice.Below(100) < quality.doubled ? 2 : 1;
        for (int i = 0; i < copies; i++) {
            const int delay = quality.shortest + dice.Below(quality.longest - quality.shortest + 1);
            flying.push_back({ time + (unsigned int)delay, from, to, Bytes(packet, packet + size) });
        }
    }
};
struct cComputer final : cNetSessionUser {
    struct sMessage {
        int from;
        Bytes message;
    };
    cNetwork &network;
    sPlatformAddress address;
    bool isDead;                    // sends and takes nothing any more
    bool isLocked;
    int  hostNow = 0;               // as told by HostChanged
    int  callsHeard = -1;           // so many packets to everyone still arrive, -1 = all
    std::vector<int> players;       // as told by PlayerCame and PlayerGone
    std::vector<sMessage> messages;
    const std::unique_ptr<cNetSession> memory;      // too large for the stack
    cNetSession &session;

    cComputer(cNetwork &network_, unsigned int dataSum = 77)
        : network(network_), address{ { 0, 0, 0xffff, 0x0a000001u + (unsigned int)network_.computers.size() }, 0, 2300 }, isDead(false),
          isLocked(false), memory(new cNetSession(*this, dataSum)), session(*memory)
    {
        network.computers.push_back(this);
    }
    cComputer(const cComputer &) = delete;
    cComputer &operator=(const cComputer &) = delete;

    void SendPacket(const sPlatformAddress &to, const unsigned char *packet, int size) override
    {
        if (!isDead)
            network.Send(address, to, packet, size);
    }
    void SendPacketToEveryone(const unsigned char *packet, int size) override
    {
        if (callsHeard == 0)
            return;
        callsHeard -= callsHeard > 0;
        for (const cComputer *computer : network.computers) {
            if (computer != this)
                SendPacket(computer->address, packet, size);
        }
        if (network.room != nullptr)
            SendPacket(network.roomAddress, packet, size);
    }
    void HostChanged(int player) override { hostNow = player; }
    void GetRandomBytes(unsigned char *bytes, int size) override { network.dice.Fill(bytes, size); }
    void PlayerCame(int player) override { players.push_back(player); }
    void PlayerGone(int player) override
    {
        size_t i = 0;
        while (i < players.size() && players[i] != player)
            i++;
        CHECK(i < players.size());
        if (i < players.size())
            players.erase(players.begin() + (std::ptrdiff_t)i);
    }
    void TakeMessage(int from, const unsigned char *message, int size) override { messages.push_back({ from, Bytes(message, message + size) }); }

    std::vector<int> List() const       // sorted; the same as the calls have said
    {
        std::vector<int> list, called = players;
        for (int i = 0; i < session.GetPlayerCount(); i++)
            list.push_back(session.GetPlayer(i).number);
        std::sort(list.begin(), list.end());
        std::sort(called.begin(), called.end());
        CHECK(list == called);
        return list;
    }
    // Asks only this host, which may be locked at the moment, and takes what it offered last.
    void Join(cComputer &host) { session.Join(host.Offer(), network.Now()); }
    sNetGame Offer()
    {
        sNetGame game = {};
        game.address = address;
        const std::vector<cNetwork::sFlying> flying = network.flying;
        const sNetworkQuality quality = network.quality;
        network.flying.clear();
        network.quality = { 0, 0, 0, 0 };
        const Bytes search = { 'L', 'R', NET_PROTOCOL, 2, 0, 0, 0, 0 };
        session.SetLocked(false);
        const bool wasDead = isDead;
        isDead = false;
        session.TakePacket(address, search.data(), (int)search.size(), network.Now());
        isDead = wasDead;
        session.SetLocked(isLocked);
        if (!network.flying.empty() && network.flying[0].packet.size() == 82)
            memcpy(game.key, network.flying[0].packet.data() + 50, NET_KEY_SIZE);
        network.flying = flying;
        network.quality = quality;
        return game;
    }
    bool IsOver(eNetEnd why) const { return session.GetState() == NET_SESSION_NONE && session.GetEnd() == why && List().empty() && session.GetOwnNumber() == 0; }
};

void cNetwork::Step(int count)
{
    while (count-- > 0) {
        time += 10;
        for (size_t i = 0; i < flying.size();) {
            if (flying[i].time > time) {
                i++;
                continue;
            }
            const sFlying packet = flying[i];
            flying.erase(flying.begin() + (std::ptrdiff_t)i);
            for (cComputer *computer : computers) {
                if (computer->address == packet.to && !computer->isDead)
                    computer->session.TakePacket(packet.from, packet.packet.data(), (int)packet.packet.size(), Now());
            }
            if (room != nullptr && packet.to == roomAddress)
                room->TakePacket(packet.from, packet.packet.data(), (int)packet.packet.size(), Now());
        }
        if (room != nullptr)
            room->Update(Now());
        for (cComputer *computer : computers)
            computer->session.Update(Now());
    }
}

static const sNetworkQuality GoodNetwork = { 0, 0, 1, 5 };

// As in a wireless network: of the packets to everyone only the first one arrives. The game stays in the list as long as it is there.
static void TestLostCalls()
{
    cNetwork network(22, GoodNetwork);
    cComputer host(network), guest(network);
    host.session.Host("game", 4);
    guest.callsHeard = 1;
    guest.session.StartSearch(network.Now());
    for (int second = 0; second < 60; second++) {
        network.Step(100);
        CHECK(guest.session.GetGameCount() == 1);
    }
    host.session.Leave();
    network.Step(1000);
    CHECK(guest.session.GetGameCount() == 0);
}

// A race in which a server closes the steps (include/NetSteps.h), with a calculated network and clock. Each player has a connection of its own.
struct sLine {
    int          shortest, longest;     // milliseconds one way
    int          lost;                  // of 1000 packets
    unsigned int stillEvery, stillFor;  // milliseconds: nothing gets through, then all of it at once
};

struct cStepRace {
    static constexpr unsigned int TAP_EVERY = 41, TAP = 3;      // steps: a button is pressed for a moment
    static constexpr unsigned int BEGINNING = 90;               // steps that do not count for the numbers
    struct sFlying {
        unsigned int arrives;
        Bytes        packet;
    };
    struct sPlayer final : cStepPacketUser {
        sPlayer(cStepRace &owner, const sLine &quality) : race(owner), line(quality), client(*this) {}
        void SendStepPacket(int, const unsigned char *packet, int size) override { race.Travel(toServer, line, packet, size); }
        cStepRace           &race;
        sLine                line;
        cStepClient          client;
        std::vector<sFlying> toServer, toPlayer;
        unsigned int         nextPlay = 0, waited = 0, longestWait = 0, wait = 0, taps = 0, repeated = 0, absent = 0;
        unsigned long long   delays = 0;
        bool                 wasDown = false, isOff = false, isStill = false;
    };
    struct sServer final : cStepPacketUser {
        explicit sServer(cStepRace &owner) : race(owner), steps(*this) {}
        void SendStepPacket(int place, const unsigned char *packet, int size) override
        {
            sPlayer &player = *race.players[(size_t)place];
            race.Travel(player.toPlayer, player.line, packet, size);
        }
        cStepRace  &race;
        cStepServer steps;
    };
    cDice                                 dice;
    std::unique_ptr<sServer>              server = std::make_unique<sServer>(*this);
    std::vector<std::unique_ptr<sPlayer>> players;
    std::vector<sClosedStep>              closed;       // as the first player has it, who has the best line
    unsigned int                          now = 0xffff0000u;    // it wraps around in the race
    unsigned int                          begin = now;
    size_t                                bytes = 0, longest = 0;

    cStepRace(unsigned int seed, const std::vector<sLine> &lines) : dice(seed)
    {
        server->steps.Start(seed, now);
        for (const sLine &line : lines) {
            server->steps.Join((int)players.size());
            players.push_back(std::make_unique<sPlayer>(*this, line));
            players.back()->client.Start((int)players.size() - 1, seed, (unsigned int)line.longest * 2);
        }
    }
    static cControlData Input(size_t player, unsigned int step)
    {
        cControlData inputs;
        inputs.m_buttons[0] = step % TAP_EVERY < TAP ? 1 : 0;
        inputs.m_axis[0] = (signed char)(step % 100);
        inputs.m_axis[1] = (signed char)-(int)player;
        return inputs;
    }
    void Travel(std::vector<sFlying> &way, const sLine &line, const unsigned char *packet, int size)
    {
        bytes += (size_t)size;
        longest = std::max(longest, (size_t)size);
        unsigned int arrives = now + (unsigned int)(line.shortest + dice.Below(line.longest - line.shortest + 1));
        const unsigned int phase = line.stillEvery != 0 ? (arrives - begin) % line.stillEvery : line.stillFor;
        if (phase < line.stillFor)
            arrives += line.stillFor - phase;
        if (dice.Below(1000) >= line.lost)
            way.push_back({ arrives, Bytes(packet, packet + size) });
    }
    template <typename F> void Arrive(std::vector<sFlying> &way, F take)
    {
        for (size_t i = 0; i < way.size();) {
            if ((int)(now - way[i].arrives) < 0) {
                i++;
                continue;
            }
            const Bytes packet = way[i].packet;
            way.erase(way.begin() + (std::ptrdiff_t)i);
            take(packet);
        }
    }
    void PlayerTick(size_t place, sPlayer &player)
    {
        Arrive(player.toPlayer, [&](const Bytes &packet) { CHECK(player.client.Take(packet.data(), (int)packet.size(), now)); });
        unsigned int step;
        while (player.client.MustSend(now, step))
            player.client.Send(Input(place, step), now);
        player.client.Update(now);
        CHECK(!player.client.HasBegun() || player.client.GetWait(now) > 0);
        while (!player.isStill && player.client.HasBegun() && (int)(now - player.client.GetClock().PlayAt(player.nextPlay)) >= 0) {
            if (!player.client.Has(player.nextPlay)) {
                if (player.nextPlay >= BEGINNING) {
                    player.waited++;
                    player.longestWait = std::max(player.longestWait, ++player.wait);
                }
                break;
            }
            Play(place, player, player.client.Get(player.nextPlay));
            player.wait = 0;
            player.client.Played(++player.nextPlay);
            player.delays += (unsigned int)std::max(player.client.GetClock().GetDelay(), 0);
        }
    }
    void Play(size_t place, sPlayer &player, const sClosedStep &step)
    {
        if (player.nextPlay == closed.size())
            closed.push_back(step);
        const sClosedStep &first = closed[player.nextPlay];     // whoever has a step has the same one
        CHECK(memcmp(first.inputs, step.inputs, sizeof(step.inputs)) == 0 && memcmp(first.sources, step.sources, sizeof(step.sources)) == 0);
        const cControlData &own = step.inputs[place];
        CHECK(step.sources[place] != STEP_CAME || own.m_axis[0] == Input(place, player.nextPlay).m_axis[0]);
        if (player.nextPlay < BEGINNING)
            return;
        player.repeated += step.sources[place] == STEP_REPEATED;
        player.absent += step.sources[place] == STEP_ABSENT;
        const bool isDown = own.m_buttons[0] != 0;
        player.taps += isDown && !player.wasDown;
        player.wasDown = isDown;
    }
    void Run(unsigned int milliseconds)
    {
        for (const unsigned int end = now + milliseconds; now != end; now++) {
            for (size_t i = 0; i < players.size(); i++)
                Arrive(players[i]->toServer, [&](const Bytes &packet) { CHECK(server->steps.Take((int)i, packet.data(), (int)packet.size(), now) || players[i]->isOff); });
            server->steps.Update(now);
            CHECK(server->steps.GetWait(now) > 0);
            for (size_t i = 0; i < players.size(); i++) {
                if (!players[i]->isOff)
                    PlayerTick(i, *players[i]);
            }
        }
    }
    // Of 10000 steps after the beginning.
    unsigned int OfAll(unsigned int count) const { return count * 10000 / (unsigned int)(closed.size() - BEGINNING); }
    unsigned int GetDelay(size_t place) const { return (unsigned int)(players[place]->delays / std::max(players[place]->nextPlay, 1u)); }
    void Tell(const char *name) const
    {
        for (size_t i = 0; i < players.size(); i++) {
            const sPlayer &player = *players[i];
            printf("steps closed, %s, player %d: %u ms delay, of 10000 inputs %u replaced and %u absent, waited %u ms, %u at most\n", name, (int)i, GetDelay(i),
                OfAll(player.repeated), OfAll(player.absent), player.waited, player.longestWait);
        }
        printf("steps closed, %s: %u bytes a second for each player, packets of at most %u\n", name,
            (unsigned int)(bytes * 1000 / (now - begin) / players.size()), (unsigned int)longest);
    }
    unsigned int CountTaps(unsigned int end) const
    {
        unsigned int count = 0;
        for (unsigned int step = BEGINNING; step < end; step++)
            count += step % TAP_EVERY == 0;
        return count;
    }
};

// The rules of the one who closes the steps, one by one.
static void TestStepCloser()
{
    cStepCloser closer;
    sClosedStep closed;
    sStepMargin margin;
    cControlData inputs;
    CHECK(NetStepTime(0) == 0 && NetStepTime(1) == 33 && NetStepTime(3) == 100 && NetStepTime(3000000) == 100000000);
    unsigned int now = 0xffffffc0u;
    closer.Start(now);
    closer.Join(2);
    closer.Join(-1);
    closer.Join(NET_MOST_PLAYERS);
    CHECK(!closer.Close(now - 1, closed) && closer.GetWait(now - 1) == 1);
    CHECK(closer.Close(now, closed) && closer.GetNextStep() == 1 && closer.GetWait(now) == 33 && !closer.Close(now, closed));
    CHECK(closed.sources[2] == STEP_ABSENT && closed.sources[0] == STEP_ABSENT && !closer.TakeMargin(2, margin));
    inputs.m_axis[1] = -50;
    inputs.m_buttons[1] = 1;
    closer.Take(2, 1, inputs, now + 13);
    closer.Take(0, 1, inputs, now + 13);            // nobody is there
    closer.Take(-1, 1, inputs, now + 13);
    closer.Take(NET_MOST_PLAYERS, 1, inputs, now + 13);
    CHECK(closer.TakeMargin(2, margin) && margin.step == 1 && margin.milliseconds == 20 && !closer.TakeMargin(2, margin));
    CHECK(!closer.TakeMargin(0, margin) && !closer.TakeMargin(-1, margin) && !closer.TakeMargin(NET_MOST_PLAYERS, margin));
    CHECK(closer.Close(now + 33, closed) && closed.sources[2] == STEP_CAME && closed.inputs[2].m_axis[1] == -50 && closed.inputs[2].m_buttons[1] == 1);
    CHECK(closed.sources[0] == STEP_ABSENT && closed.inputs[0].m_buttons[1] == 0);
    CHECK(closer.Close(now + 66, closed) && closed.sources[2] == STEP_REPEATED && closed.inputs[2].m_axis[1] == -50 && closed.inputs[2].m_buttons[1] == 1);
    inputs.m_buttons[1] = 4;                        // step 2, too late: what is pressed in it counts once, in step 3
    closer.Take(2, 2, inputs, now + 70);
    closer.Take(2, 2, inputs, now + 71);
    CHECK(closer.TakeMargin(2, margin) && margin.step == 2 && margin.milliseconds == -4);
    CHECK(closer.Close(now + 100, closed) && closed.sources[2] == STEP_REPEATED && closed.inputs[2].m_buttons[1] == 5);
    CHECK(closer.Close(now + 133, closed) && closed.inputs[2].m_buttons[1] == 1);
    closer.Take(2, 5 + cStepCloser::MOST_AHEAD, inputs, now + 134);             // too far ahead
    CHECK(!closer.TakeMargin(2, margin));
    unsigned int step = 5;
    for (; closer.Close(now + NetStepTime(step), closed) && closed.sources[2] == STEP_REPEATED; step++)
        CHECK(closed.inputs[2].m_axis[1] == -50);
    CHECK(step == 2 + cStepCloser::LONGEST_REPEAT && closed.sources[2] == STEP_ABSENT && closed.inputs[2].m_axis[1] == 0);
    closer.Take(2, step - 1, inputs, now + NetStepTime(step));                  // too late does not bring it back
    CHECK(closer.Close(now + NetStepTime(step + 1), closed) && closed.sources[2] == STEP_ABSENT && closed.inputs[2].m_buttons[1] == 0);
    closer.Take(2, step + 2, inputs, now + NetStepTime(step + 1));
    CHECK(closer.Close(now + NetStepTime(step + 2), closed) && closed.sources[2] == STEP_CAME && closed.inputs[2].m_buttons[1] == 4);
    now += NetStepTime(step + 3) + 5000;            // the computer that closes them stood still: one step, not 150
    CHECK(closer.Close(now, closed) && !closer.Close(now + 32, closed) && closer.Close(now + 34, closed));
    closer.Leave(2);
    CHECK(closer.Close(now + 67, closed) && closed.sources[2] == STEP_GONE && closed.sources[1] == STEP_ABSENT);
    closer.Join(2);
    CHECK(closer.Close(now + 100, closed) && closed.sources[2] == STEP_ABSENT);
}

static void TestSteps()
{
    // For each player: the longest delay in milliseconds, of 10000 inputs the most that are replaced, and the longest time that it waits altogether in three minutes.
    struct sLimit {
        unsigned int delay, replaced, waited;
    };
    const struct {
        const char         *name;
        std::vector<sLine>  lines;
        std::vector<sLimit> limits;
    } races[] = {
        { "cable", { { 1, 1, 0, 0, 0 }, { 1, 3, 0, 0, 0 } }, { { 12, 0, 0 }, { 16, 0, 0 } } },
        { "internet", { { 10, 14, 0, 0, 0 }, { 20, 26, 5, 0, 0 }, { 40, 60, 10, 0, 0 } }, { { 38, 0, 0 }, { 62, 2, 150 }, { 130, 20, 300 } } },
        { "one is far", { { 5, 6, 0, 0, 0 }, { 5, 6, 0, 0, 0 }, { 75, 80, 0, 0, 0 } }, { { 22, 0, 0 }, { 22, 0, 0 }, { 170, 0, 0 } } },
        { "one stands still", { { 2, 5, 0, 0, 0 }, { 2, 5, 0, 0, 0 }, { 2, 5, 0, 7000, 220 } }, { { 20, 0, 0 }, { 20, 0, 0 }, { 45, 300, 5720 } } },       // 26 times 220 ms: not longer than nothing gets through
        { "one for 2 seconds", { { 2, 5, 0, 0, 0 }, { 2, 5, 0, 20000, 2000 } }, { { 20, 0, 0 }, { 150, 600, 18000 } } },
        { "2 % lost", { { 20, 24, 20, 0, 0 }, { 20, 24, 0, 0, 0 } }, { { 62, 10, 800 }, { 58, 0, 0 } } },       // 108 packets come 6 ms later, a few a step later
        { "10 % lost", { { 20, 40, 100, 0, 0 }, { 20, 24, 0, 0, 0 } }, { { 110, 120, 1500 }, { 58, 0, 0 } } },
    };
    TestStepCloser();
    for (const auto &race : races) {
        cStepRace steps(77, race.lines);
        steps.Run(180000);
        steps.Tell(race.name);
        for (size_t i = 0; i < race.limits.size(); i++) {
            const cStepRace::sPlayer &player = *steps.players[i];
            CHECK(steps.GetDelay(i) <= race.limits[i].delay);
            CHECK(steps.OfAll(player.repeated) <= race.limits[i].replaced);
            CHECK(player.waited <= race.limits[i].waited);
            CHECK(player.taps == steps.CountTaps(player.nextPlay) || player.absent != 0);      // no press gets lost
            CHECK(steps.closed.size() - player.nextPlay < 80);                  // nobody falls behind
        }
    }

    // Eight players. One vanishes, one leaves, and the others go on without a pause.
    cStepRace full(78, std::vector<sLine>(8, sLine{ 10, 20, 10, 0, 0 }));
    full.Run(10000);
    full.players[7]->isOff = true;
    full.Run(3000);
    CHECK(full.closed.back().sources[7] == STEP_ABSENT && full.closed.back().sources[6] == STEP_CAME);
    full.server->steps.Leave(7);
    full.players[6]->isOff = true;
    full.server->steps.Leave(6);
    full.Run(10000);
    CHECK(full.closed.back().sources[7] == STEP_GONE && full.closed.back().sources[6] == STEP_GONE && full.closed.back().sources[5] == STEP_CAME);
    full.Tell("eight");
    for (size_t i = 0; i < 6; i++)
        CHECK(full.players[i]->longestWait < 50 && full.players[i]->nextPlay + 5 > full.closed.size());
    full.players[5]->isOff = true;                      // nothing heard for longer than the steps are kept
    full.Run(NetStepTime(cStepServer::KEPT - 40));
    CHECK(!full.server->steps.IsLost(5));
    full.Run(NetStepTime(80));
    CHECK(full.server->steps.IsLost(5) && !full.server->steps.IsLost(4) && !full.server->steps.IsLost(-1) && !full.server->steps.IsLost(NET_MOST_PLAYERS));

    // The game of one computer stands still while its packets go on: its steps stay, until it is taken as lost. The others do not notice.
    cStepRace slow(80, std::vector<sLine>(2, sLine{ 5, 10, 0, 0, 0 }));
    slow.Run(3000);
    cStepRace::sPlayer &behind = *slow.players[1];
    const unsigned int stoodAt = behind.nextPlay;
    behind.isStill = true;
    slow.Run(NetStepTime(cStepServer::KEPT + 200));
    CHECK(behind.client.IsFull() && behind.client.Has(stoodAt) && behind.client.Has(stoodAt + cStepServer::KEPT - 1) && !behind.client.Has(stoodAt + cStepServer::KEPT));
    CHECK(!slow.server->steps.IsLost(1) && slow.players[0]->longestWait < 50 && slow.players[0]->nextPlay + 5 > slow.closed.size());
    behind.isStill = false;                             // it catches up
    slow.Run(10000);
    CHECK(!behind.client.IsFull() && behind.nextPlay + 5 > slow.closed.size());
    behind.isStill = true;
    slow.Run(NetStepTime(2 * cStepServer::KEPT + 50));
    CHECK(slow.server->steps.IsLost(1) && !slow.server->steps.IsLost(0) && behind.client.Has(behind.nextPlay));

    // Changed packets: nothing breaks, and one with a wrong length or of another race is not taken.
    cStepRace broken(79, { { 1, 5, 0, 0, 0 }, { 1, 5, 0, 0, 0 } });
    for (int round = 0; round < 3000; round++) {
        broken.Run(20);
        cStepRace::sPlayer &player = *broken.players[0];
        cStepServer &server = broken.server->steps;
        for (const bool isToServer : { true, false }) {
            const std::vector<cStepRace::sFlying> &way = isToServer ? player.toServer : player.toPlayer;
            if (way.empty())
                continue;
            const Bytes packet = way[0].packet;
            const auto Take = [&](const Bytes &bytes) {
                return isToServer ? server.Take(0, bytes.data(), (int)bytes.size(), broken.now) : player.client.Take(bytes.data(), (int)bytes.size(), broken.now);
            };
            Bytes other = packet;
            other.pop_back();
            CHECK(!Take(other));
            other = packet;
            other.push_back(0);
            CHECK(!Take(other));
            other = packet;
            other[4] ^= 1;
            CHECK(!Take(other) && !Take({}) && !Take(Bytes(packet.begin(), packet.begin() + 1)));
            Bytes noise((size_t)broken.dice.Below(100));
            broken.dice.Fill(noise.data(), (int)noise.size());
            for (size_t i = 0; i < std::min(noise.size(), (size_t)5); i++)
                noise[i] = packet[i];
            if (isToServer)
                server.Take(1, noise.data(), (int)noise.size(), broken.now);
        }
    }
    CHECK(broken.players[0]->nextPlay > 1700);
}

static void TestSession()
{
    cNetwork network(21, GoodNetwork);
    cComputer host(network), a(network), b(network), c(network), stranger(network, 78);
    a.session.StartSearch(network.Now());
    network.Step(10);
    CHECK(a.session.GetGameCount() == 0);
    host.session.Host("The first game of all, with a name that is too long", 3);
    CHECK(host.session.GetState() == NET_SESSION_HOSTING && host.List() == std::vector<int>({ 1 }) && host.session.GetPlayer(0).isHost);
    stranger.session.StartSearch(network.Now());
    network.Step(110);
    CHECK(a.session.GetGameCount() == 1 && stranger.session.GetGameCount() == 1);
    const sNetGame game = a.session.GetGame(0);
    CHECK(game.address == host.address && game.players == 1 && game.mostPlayers == 3 && !game.otherData && stranger.session.GetGame(0).otherData);
    CHECK(strcmp(game.name, "The first game of all, with a n") == 0);

    stranger.Join(host);
    network.Step(20);
    CHECK(stranger.IsOver(NET_END_OTHER_DATA) && host.List().size() == 1);
    a.session.Join(game, network.Now());
    CHECK(a.session.GetState() == NET_SESSION_JOINING && !a.session.Send(NET_EVERYONE, "x", 1, NET_SURELY));
    network.Step(20);
    b.Join(host);
    network.Step(20);
    CHECK(a.session.GetState() == NET_SESSION_JOINED && b.session.GetState() == NET_SESSION_JOINED);
    CHECK(host.List() == std::vector<int>({ 1, 2, 3 }) && a.List() == host.List() && b.List() == host.List());
    CHECK(a.session.GetOwnNumber() == 2 && b.session.GetOwnNumber() == 3);
    for (int i = 0; i < 3; i++)
        CHECK(b.session.GetPlayer(i).isHost == (b.session.GetPlayer(i).number == 1));
    c.Join(host);
    network.Step(20);
    CHECK(c.IsOver(NET_END_FULL) && a.session.GetSlowestRoundTrip() > 0 && a.session.GetSlowestRoundTrip() < 50);

    // Everybody to everybody and to each one, both ways. Nobody gets the own message.
    cComputer *all[3] = { &host, &a, &b };
    for (eNetDelivery delivery : { NET_SURELY, NET_ONCE_AT_MOST }) {
        for (int i = 0; i < 3; i++) {
            for (int to = 0; to <= 3; to++) {
                const unsigned char text[2] = { (unsigned char)(i + 1), (unsigned char)to };
                CHECK(all[i]->session.Send(to, text, 2, delivery) == (to != i + 1));
            }
        }
        CHECK(!a.session.Send(4, "x", 1, delivery) && !a.session.Send(1, "x", -1, delivery));
        network.Step(20);
        for (int i = 0; i < 3; i++) {
            CHECK(all[i]->messages.size() == 4);
            for (const cComputer::sMessage &message : all[i]->messages)
                CHECK(message.message.size() == 2 && message.message[0] == message.from && message.from != i + 1
                      && (message.message[1] == NET_EVERYONE || message.message[1] == i + 1));
            all[i]->messages.clear();
        }
    }
    static unsigned char large[NET_LONGEST_DATA + 1];
    CHECK(a.session.Send(3, large, NET_LONGEST_DATA, NET_SURELY) && !a.session.Send(3, large, NET_LONGEST_DATA + 1, NET_SURELY));
    CHECK(a.session.Send(3, large, NET_LONGEST_LOSSY_DATA, NET_ONCE_AT_MOST) && !a.session.Send(3, large, NET_LONGEST_LOSSY_DATA + 1, NET_ONCE_AT_MOST));
    network.Step(20);
    CHECK(b.messages.size() == 2 && b.messages[0].message.size() + b.messages[1].message.size() == (size_t)(NET_LONGEST_DATA + NET_LONGEST_LOSSY_DATA));

    // Leaving, coming back and taking the free place; the numbers are new ones.
    a.session.Leave();
    CHECK(a.IsOver(NET_END_LEFT));
    network.Step(10);
    CHECK(host.List() == std::vector<int>({ 1, 3 }) && b.List() == host.List());
    c.Join(host);
    network.Step(20);
    CHECK(c.session.GetOwnNumber() == 4 && b.List() == std::vector<int>({ 1, 3, 4 }) && c.List() == b.List());
    c.Join(host);       // without a word to the others
    network.Step(20);
    CHECK(c.session.GetOwnNumber() == 5 && host.List() == std::vector<int>({ 1, 3, 5 }) && b.List() == host.List() && c.List() == b.List());

    // The host sends one away, who may come back; it cannot send itself away, and a player cannot do that at all.
    b.session.Dismiss(5);
    host.session.Dismiss(1);
    host.session.Dismiss(0);
    network.Step(20);
    CHECK(host.List() == std::vector<int>({ 1, 3, 5 }) && b.List() == host.List() && c.List() == host.List());
    host.session.Dismiss(5);
    network.Step(20);
    CHECK(c.IsOver(NET_END_HOST_LEFT) && host.List() == std::vector<int>({ 1, 3 }) && b.List() == host.List());
    c.Join(host);
    network.Step(20);
    CHECK(c.session.GetOwnNumber() == 6 && b.List() == std::vector<int>({ 1, 3, 6 }));

    // A locked game is not found and takes nobody, but those inside stay.
    host.isLocked = true;
    host.session.SetLocked(true);
    b.session.Leave();
    network.Step(700);
    CHECK(a.session.GetGameCount() == 0 && c.session.GetState() == NET_SESSION_JOINED);
    a.Join(host);
    network.Step(20);
    CHECK(a.IsOver(NET_END_LOCKED));
    host.isLocked = false;
    host.session.SetLocked(false);

    // Somebody disappears; the host disappears; the host leaves; nobody is there.
    b.Join(host);
    a.Join(host);
    network.Step(20);
    CHECK(host.List().size() == 3 && (a.IsOver(NET_END_FULL) || b.IsOver(NET_END_FULL)));
    cComputer &stays = a.session.GetState() == NET_SESSION_JOINED ? a : b;
    c.isDead = true;
    network.Step(1100);
    CHECK(host.List().size() == 2 && stays.List() == host.List() && c.IsOver(NET_END_LOST));
    c.isDead = false;
    host.isDead = true;
    network.Step(1100);
    CHECK(stays.IsOver(NET_END_LOST) && host.List().size() == 1);
    c.Join(host);
    network.Step(520);
    CHECK(c.IsOver(NET_END_LOST));
    host.isDead = false;
    stays.Join(host);
    network.Step(20);
    host.session.Leave();
    network.Step(10);
    CHECK(stays.IsOver(NET_END_HOST_LEFT) && host.IsOver(NET_END_LEFT));
}

// A room on a server: who is in it, who chooses the race, and what only that one may do.
struct cRoomNetwork final : cNetwork, cNetRoomUser {
    const std::unique_ptr<cNetRoom> memory;

    cRoomNetwork(unsigned int seed, const sNetworkQuality &quality_, int mostPlayers) : cNetwork(seed, quality_), memory(new cNetRoom(*this))
    {
        room = memory.get();
        room->Open("room", mostPlayers);
    }
    void SendPacket(const sPlatformAddress &to, const unsigned char *packet, int size) override { Send(roomAddress, to, packet, size); }
    void GetRandomBytes(unsigned char *bytes, int size) override { dice.Fill(bytes, size); }
    std::vector<int> List() const
    {
        std::vector<int> list;
        for (int i = 0; i < room->GetSession().GetPlayerCount(); i++)
            list.push_back(room->GetSession().GetPlayer(i).number);
        return list;
    }
};

static bool FindRoom(cComputer &computer, sNetGame &game)
{
    computer.session.StartSearch(computer.network.Now());
    computer.network.Step(20);
    for (int i = 0; i < computer.session.GetGameCount(); i++) {
        game = computer.session.GetGame(i);
        if (game.address == computer.network.roomAddress)
            return true;
    }
    return false;
}

// Somebody is silent for almost as long as a race allows, and the others go on sending what has to arrive: all of it is there afterwards, in its order.
// Who gets far too much meanwhile is given up, and the others do not notice.
static void TestSilentGuest()
{
    cNetwork network(91, { 5, 10, 2, 2 });
    cComputer host(network), sender(network), silent(network);
    host.session.Host("game", 4);
    sender.Join(host);
    network.Step(50);
    silent.Join(host);
    network.Step(50);
    CHECK(host.List().size() == 3 && silent.List().size() == 3);
    for (cComputer *computer : { &host, &sender, &silent }) {
        computer->session.SetPatient(true);
        computer->messages.clear();
    }
    const auto SendNumber = [](cComputer &from, int number) {
        const unsigned char message[20] = { (unsigned char)(number >> 8), (unsigned char)number };
        return from.session.Send(NET_EVERYONE, message, sizeof(message), NET_SURELY) != 0;
    };
    silent.isDead = true;
    const int COUNT = 600;
    for (int i = 0; i < COUNT; i++) {
        CHECK(SendNumber(i % 2 == 0 ? host : sender, i));
        network.Step(3);
    }
    CHECK(host.List().size() == 3 && silent.messages.empty());
    silent.isDead = false;
    network.Step(600);
    CHECK(host.List().size() == 3 && silent.List().size() == 3 && silent.messages.size() == (size_t)COUNT);
    int next[2] = { 0, 1 };                     // those of each one are in their order
    for (const cComputer::sMessage &message : silent.messages) {
        int &wanted = next[message.from == host.session.GetOwnNumber() ? 0 : 1];
        CHECK(message.message.size() == 20 && (message.message[0] << 8 | message.message[1]) == wanted);
        wanted += 2;
    }
    silent.isDead = true;
    const unsigned char large[1000] = {};
    for (int i = 0; i < 100; i++) {
        CHECK(host.session.Send(NET_EVERYONE, large, sizeof(large), NET_SURELY));
        network.Step(5);
    }
    CHECK(host.List().size() == 2 && sender.List() == host.List());
}

static void TestRoom()
{
    cRoomNetwork network(23, GoodNetwork, 3);
    cComputer a(network), b(network), c(network), d(network), stranger(network, 78);
    const auto Join = [&](cComputer &computer) {
        sNetGame game;
        if (!FindRoom(computer, game))
            return false;
        computer.session.Join(game, network.Now());
        network.Step(20);
        return computer.session.GetState() == NET_SESSION_JOINED;
    };
    const auto HostOf = [](const cComputer &computer) {         // as in the list
        int host = 0;
        for (int i = 0; i < computer.session.GetPlayerCount(); i++) {
            if (computer.session.GetPlayer(i).isHost)
                host = host == 0 ? computer.session.GetPlayer(i).number : -1;
        }
        return host;
    };
    sNetGame game;
    CHECK(FindRoom(a, game) && game.players == 0 && game.mostPlayers == 3 && !game.otherData && FindRoom(stranger, game) && !game.otherData);
    CHECK(Join(a) && a.session.IsRoom() && a.List() == std::vector<int>({ 1 }) && a.hostNow == 1 && HostOf(a) == 1 && network.List() == a.List());
    CHECK(FindRoom(stranger, game) && game.otherData);          // now it is for the race data of the first one
    stranger.session.Join(game, network.Now());
    network.Step(20);
    CHECK(stranger.IsOver(NET_END_OTHER_DATA));
    CHECK(Join(b) && Join(c) && b.List() == std::vector<int>({ 1, 2, 3 }) && a.List() == b.List() && c.List() == b.List());
    CHECK(HostOf(a) == 1 && HostOf(b) == 1 && HostOf(c) == 1 && b.session.GetOwnNumber() == 2);
    CHECK(!Join(d) && d.IsOver(NET_END_FULL));

    // Messages reach the players as in any game. Those for the server alone reach nobody else.
    CHECK(a.session.Send(NET_EVERYONE, "e", 1, NET_SURELY) && b.session.Send(3, "3", 1, NET_SURELY) && c.session.Send(NET_ROOM, "r", 1, NET_SURELY));
    network.Step(20);
    CHECK(a.messages.empty() && b.messages.size() == 1 && b.messages[0].from == 1 && c.messages.size() == 2);

    // Only the host locks the room and sends somebody away.
    sNetGame open;
    b.session.SetLocked(true);
    b.session.Dismiss(3);
    network.Step(20);
    CHECK(network.List().size() == 3 && FindRoom(d, open));
    a.session.Dismiss(3);
    a.session.Dismiss(1);
    network.Step(20);
    CHECK(c.IsOver(NET_END_HOST_LEFT) && network.List() == std::vector<int>({ 1, 2 }) && b.List() == network.List());
    a.session.SetLocked(true);
    network.Step(700);
    CHECK(!FindRoom(d, game));
    d.session.Join(open, network.Now());
    network.Step(20);
    CHECK(d.IsOver(NET_END_LOCKED));

    // The host goes, and the next one takes over the room as it is.
    b.session.SetLocked(false);
    a.session.Leave();
    network.Step(20);
    CHECK(b.List() == std::vector<int>({ 2 }) && b.hostNow == 2 && HostOf(b) == 2 && b.session.IsLocked() && !FindRoom(d, game));
    b.session.SetLocked(false);
    network.Step(20);
    CHECK(Join(c) && Join(d) && HostOf(c) == 2 && HostOf(d) == 2);
    b.isDead = true;            // without a word
    network.Step(1100);
    CHECK(c.hostNow == c.session.GetOwnNumber() && d.hostNow == c.hostNow && HostOf(d) == c.hostNow && d.List().size() == 2);

    // An empty room is for everybody again, open and for any race data.
    c.session.SetLocked(true);
    network.Step(20);
    CHECK(network.room->GetSession().IsLocked());
    c.session.Leave();
    d.session.Leave();
    network.Step(20);
    CHECK(network.List().empty() && Join(stranger) && HostOf(stranger) == stranger.session.GetOwnNumber());
    // In an ordinary game nobody can speak to a server.
    cComputer host(network), guest(network);
    host.session.Host("game", 4);
    guest.Join(host);
    network.Step(20);
    CHECK(guest.session.GetState() == NET_SESSION_JOINED && !guest.session.IsRoom() && !guest.session.Send(NET_ROOM, "x", 1, NET_SURELY));
    guest.session.SetLocked(true);
    guest.session.Dismiss(1);
    network.Step(20);
    CHECK(guest.session.GetState() == NET_SESSION_JOINED && !host.session.IsLocked());
}

// Races in a room over a bad network: all have the same steps, whoever leaves, and the race goes on without the one who began it.
static void TestRoomRace()
{
    struct sDriver final : cStepPacketUser {
        cComputer                computer;
        cStepClient              steps{ *this };
        std::vector<sClosedStep> closed;

        explicit sDriver(cNetwork &network) : computer(network) {}
        void SendStepPacket(int, const unsigned char *packet, int size) override { computer.session.Send(NET_ROOM, packet, size, NET_ONCE_AT_MOST); }
        void Update(unsigned int now)
        {
            for (const cComputer::sMessage &message : computer.messages) {
                if (message.from == NET_ROOM && !message.message.empty() && message.message[0] == NET_STEP_CLOSED)
                    steps.Take(message.message.data(), (int)message.message.size(), now);
            }
            computer.messages.clear();
            unsigned int step;
            while (steps.MustSend(now, step)) {
                cControlData inputs;
                inputs.ClearData();
                inputs.m_buttons[1] = (unsigned char)(step * 7 + (unsigned int)computer.session.GetOwnNumber());
                steps.Send(inputs, now);
            }
            steps.Update(now);
            while (steps.Has((unsigned int)closed.size()))
                closed.push_back(steps.Get((unsigned int)closed.size()));
            steps.Played((unsigned int)closed.size());
        }
    };
    cRoomNetwork network(24, { 5, 5, 10, 60 }, NET_MOST_PLAYERS);
    std::vector<std::unique_ptr<sDriver>> drivers;
    for (int i = 0; i < 4; i++) {
        drivers.push_back(std::make_unique<sDriver>(network));
        sNetGame game;
        for (int tries = 0; tries < 20 && drivers.back()->computer.session.GetState() != NET_SESSION_JOINED; tries++) {
            if (FindRoom(drivers.back()->computer, game))
                drivers.back()->computer.session.Join(game, network.Now());
            network.Step(100);
        }
    }
    CHECK(network.List().size() == 4);
    const std::vector<int> players = network.List();
    if (players.size() != 4)
        return;
    int ids[4] = { players[2], players[0], players[3], players[1] };         // the order on the grid
    const bool present[4] = { true, true, true, true };
    unsigned char message[NET_BEGIN_SIZE];
    // Not from anybody else, and nothing that is not a race.
    drivers[1]->computer.session.Send(NET_ROOM, message, WriteNetStepBegin(message, 5, ids, present, 4), NET_SURELY);
    const int twice[2] = { players[0], players[0] };
    drivers[0]->computer.session.Send(NET_ROOM, message, WriteNetStepBegin(message, 5, twice, present, 2), NET_SURELY);
    drivers[0]->computer.session.Send(NET_ROOM, message, WriteNetStepBegin(message, 5, ids, present, 4) - 1, NET_SURELY);
    network.Step(100);
    CHECK(!network.room->IsRacing());

    const auto Run = [&](int rounds) {
        for (int i = 0; i < rounds; i++) {
            network.Step();
            for (const std::unique_ptr<sDriver> &driver : drivers) {
                if (driver->computer.session.GetState() == NET_SESSION_JOINED)
                    driver->Update(network.Now());
            }
        }
    };
    for (unsigned int race = 6; race < 8; race++) {
        const int first = race == 6 ? 0 : 1;            // who chooses it
        for (int place = 0; place < 4; place++) {
            for (const std::unique_ptr<sDriver> &driver : drivers) {
                if (driver->computer.session.GetOwnNumber() == ids[place])
                    driver->steps.Start(place, race, 60);
            }
        }
        for (const std::unique_ptr<sDriver> &driver : drivers)
            driver->closed.clear();
        drivers[(size_t)first]->computer.session.Send(NET_ROOM, message, WriteNetStepBegin(message, race, ids, present, 4), NET_SURELY);
        Run(1000);
        CHECK(network.room->IsRacing());
        if (race == 6) {
            drivers[0]->computer.session.Leave();       // the one who began it
            Run(1000);
        }
        const std::vector<sClosedStep> &all = drivers[1]->closed;
        CHECK(all.size() > (race == 6 ? 500u : 250u) && network.room->GetNextStep() - all.size() < 20);
        for (size_t i = 2; i < 4; i++) {
            const std::vector<sClosedStep> &same = drivers[i]->closed;
            bool isSame = same.size() + 20 > all.size();
            for (size_t step = 0; step < same.size() && step < all.size(); step++) {
                for (int place = 0; place < 4; place++) {
                    isSame = isSame && same[step].sources[place] == all[step].sources[place]
                          && memcmp(same[step].inputs[place].m_buttons, all[step].inputs[place].m_buttons, sizeof(all[step].inputs[place].m_buttons)) == 0;
                }
            }
            CHECK(isSame);
        }
        CHECK(all.empty() || (all.back().sources[1] == STEP_GONE && all[0].sources[1] != (race == 6 ? STEP_GONE : STEP_CAME)));
        CHECK(network.room->IsRacing());
        network.Step(2100);         // nobody drives any more
        CHECK(!network.room->IsRacing() && network.List().size() == 3);
    }
}

// Somebody in a room who has the keys, but not the manners: first as a guest, then as the one who chooses the race.
static void TestRoomNonsense()
{
    cDice dice(61);
    int races = 0;
    for (int round = 0; round < 40; round++) {
        cRoomNetwork network((unsigned int)round + 1, GoodNetwork, NET_MOST_PLAYERS);
        cComputer a(network), b(network), rude(network);
        sNetGame game;
        CHECK(FindRoom(a, game));
        a.session.Join(game, network.Now());
        network.Step(5);
        b.session.Join(game, network.Now());
        network.Step(5);
        unsigned char fresh[NET_KEY_SIZE];
        dice.Fill(fresh, NET_KEY_SIZE);
        cHand hand(true, { 1, 1, 0, (unsigned char)round }, game.key, fresh);
        unsigned short sequence = 0;
        const auto Give = [&](const Bytes &packet) { network.room->TakePacket(rude.address, packet.data(), (int)packet.size(), network.Now()); };
        const auto Say = [&](const Bytes &message) {
            Bytes content = { 0, 0, 0, 0, 0, 0, 7, (unsigned char)(sequence >> 8), (unsigned char)sequence, 0, (unsigned char)message.size() };
            content.insert(content.end(), message.begin(), message.end());
            sequence++;
            Give(hand.Seal(content));
        };
        Give(hand.Greet());
        CHECK(!network.flying.empty() && network.flying.back().to == rude.address && hand.Take(network.flying.back().packet));
        Say({ 1, 0, 0, 0, 77 });
        CHECK(network.List() == std::vector<int>({ 1, 2, 3 }));
        const auto Nonsense = [&](int count) {
            for (int i = 0; i < count; i++) {
                Bytes message = { 6, 0xff, 0xff, (unsigned char)(132 + dice.Below(3)), 0, 0, 0, 9 };
                message.resize((size_t)(dice.Below(3) == 0 ? 3 + dice.Below(6) : 8 + dice.Below(34)));
                for (size_t at = 8; at < message.size(); at++)
                    message[at] = (unsigned char)(dice.Below(3) ? dice.Next() & 3 : dice.Next());
                if (message.size() > 8 && dice.Below(2))    // as long as it says
                    message[8] = (unsigned char)((message.size() - 9) / 3), message.resize(9 + (message.size() - 9) / 3 * 3);
                Say(message);
                races += network.room->IsRacing();
                if (i % 8 == 0)
                    network.Step();
            }
        };
        Say({ 8, 0, 1 });           // lock it
        Say({ 9, 0, 1 });           // and out with the host
        network.Step(5);
        CHECK(network.List().size() == 3 && !network.room->GetSession().IsLocked());
        Nonsense(100);
        CHECK(!network.room->IsRacing() && a.session.GetState() == NET_SESSION_JOINED && b.session.GetState() == NET_SESSION_JOINED);
        a.session.Leave();
        b.session.Leave();
        network.Step(5);
        if (network.List() == std::vector<int>({ 3 }))      // unless it was thrown out for what it said
            Nonsense(100);
        network.Step(2100);
        CHECK(network.List().empty() && !network.room->IsRacing());
    }
    CHECK(races > 100);         // else this has not tested much
}

// Eight players in a bad network, one comes and goes. Each gets all sure messages of the others in order.
static void TestFullGame(const char *name, const sNetworkQuality &quality)
{
    const int count = 200;
    cNetwork network(31, quality);
    std::deque<cComputer> computers;
    for (int i = 0; i < NET_MOST_PLAYERS + 1; i++)
        computers.emplace_back(network);
    cComputer &host = computers[0], &guest = computers[8];
    host.session.Host("Full", 9);
    for (int i = 1; i < NET_MOST_PLAYERS; i++)
        computers[(size_t)i].Join(host);
    int waited = 0;
    while (waited < 3000) {
        network.Step();
        waited++;
        int ready = 0;
        for (int i = 0; i < NET_MOST_PLAYERS; i++)
            ready += computers[(size_t)i].session.GetPlayerCount() == NET_MOST_PLAYERS;
        if (ready == NET_MOST_PLAYERS)
            break;
    }
    CHECK(waited < 3000);
    for (int round = 0; round < count; round++) {
        for (int i = 0; i < NET_MOST_PLAYERS; i++) {
            const unsigned char sure[3] = { 1, (unsigned char)(round >> 8), (unsigned char)round };
            const unsigned char lossy[3] = { 0, (unsigned char)(round >> 8), (unsigned char)round };
            CHECK(computers[(size_t)i].session.Send(NET_EVERYONE, sure, 3, NET_SURELY));
            CHECK(computers[(size_t)i].session.Send(NET_EVERYONE, lossy, 3, NET_ONCE_AT_MOST));
        }
        if (round == 50)
            guest.Join(host);       // no place
        network.Step(quality.longest > 100 ? 40 : 5);      // not more than can be on their way
    }
    network.Step(2000);
    CHECK(guest.IsOver(NET_END_FULL));
    size_t lossy = 0;
    for (int i = 0; i < NET_MOST_PLAYERS; i++) {
        const cComputer &computer = computers[(size_t)i];
        CHECK(computer.session.GetPlayerCount() == NET_MOST_PLAYERS && computer.List() == host.List());
        for (int player : host.List()) {
            int next = 0;
            for (const cComputer::sMessage &message : computer.messages) {
                if (message.from != player)
                    continue;
                if (message.message[0] == 0)
                    lossy++;
                else
                    CHECK((message.message[1] << 8 | message.message[2]) == next++);
            }
            CHECK(next == (player == computer.session.GetOwnNumber() ? 0 : count));
        }
    }
    printf("%s, 8 players: all in after %d ms, all sure messages in order, of the others %.1f %% arrived\n", name, waited * 10,
           100.0 * (double)lossy / (double)(8 * 7 * count));
}

// These have to stay the same in all versions, so that old and new ones can tell each other why they do not fit.
static void TestSessionFormat()
{
    cNetwork network(41, { 0, 0, 0, 0 });
    cComputer host(network, 0x01020304), other(network, 0x01020304);
    const auto Answer = [&](const Bytes &packet) {
        network.flying.clear();
        host.session.TakePacket(other.address, packet.data(), (int)packet.size(), network.Now());
        host.session.Update(network.Now());
        return network.flying.empty() ? Bytes() : network.flying[0].packet;
    };
    const Bytes search = { 'L', 'R', NET_PROTOCOL, 2, 1, 2, 3, 4 };
    CHECK(Answer(search).empty());
    host.session.Host("Ab", 5);
    Bytes offer = Answer(search);
    CHECK(offer.size() == 82);
    offer.resize(82);
    Bytes beginning(offer.begin(), offer.begin() + 50);     // behind it is the key of the host
    for (size_t i = 8; i < 12; i++)
        beginning[i] = 0;       // the number of the game is random
    Bytes expected = { 'L', 'R', NET_PROTOCOL, 3, 1, 2, 3, 4, 0, 0, 0, 0, 1, 2, 3, 4, 1, 5, 'A', 'b' };
    expected.resize(50);
    CHECK(beginning == expected);

    // Another version finds the game too, and is found.
    Bytes otherSearch = search;
    otherSearch[2]++;
    CHECK(Answer(otherSearch).size() == 82);
    network.flying.clear();
    other.session.StartSearch(network.Now());
    CHECK(!network.flying.empty());
    const Bytes asked = network.flying.empty() ? Bytes(8) : network.flying[0].packet;
    std::copy(asked.begin() + 4, asked.begin() + 8, offer.begin() + 4);
    Bytes later(offer.begin(), offer.begin() + 50);
    later[2] = NET_PROTOCOL + 1;
    later.push_back(99);        // which has more to say
    other.session.TakePacket(host.address, later.data(), (int)later.size(), network.Now());
    CHECK(other.session.GetGameCount() == 1 && other.session.GetGame(0).otherVersion && !other.session.GetGame(0).otherData);
    network.flying.clear();
    other.session.Join(other.session.GetGame(0), network.Now());
    CHECK(other.IsOver(NET_END_OTHER_VERSION) && network.flying.empty());
    Bytes wrong = offer;
    wrong.push_back(99);
    other.session.TakePacket(host.address, wrong.data(), (int)wrong.size(), network.Now());
    other.session.TakePacket(host.address, wrong.data(), 50, network.Now());
    CHECK(other.session.GetGameCount() == 1);           // for our own version that is wrong
    for (int i = 0; i < 2; i++)
        other.session.TakePacket(host.address, offer.data(), (int)offer.size(), network.Now());
    CHECK(other.session.GetGameCount() == 2 && !other.session.GetGame(1).otherVersion);
    CHECK(memcmp(other.session.GetGame(1).key, offer.data() + 50, NET_KEY_SIZE) == 0);
    offer[81] ^= 1;             // another key: not the same game, whatever its number says
    other.session.TakePacket(host.address, offer.data(), (int)offer.size(), network.Now());
    CHECK(other.session.GetGameCount() == 3 && memcmp(other.session.GetGame(1).key, offer.data() + 50, NET_KEY_SIZE) != 0);
    other.session.StopSearch();

    // How versions 3 and the next one open a connection.
    CHECK(Answer({ 'L', 'R', 3, 0, 0, 0, 0, 9, 0, 0, 0, 0, 0, 0, 7, 0, 0, 0, 5, 1, 1, 2, 3, 4 }) == Bytes({ 'L', 'R', NET_PROTOCOL, 4, 0, 0, 0, 9, 3 }));
    CHECK(Answer({ 'L', 'R', NET_PROTOCOL + 1, 5, 0, 0, 0, 9, 1 }) == Bytes({ 'L', 'R', NET_PROTOCOL, 4, 0, 0, 0, 9, 3 }));

    const sNetGame game = host.Offer();
    unsigned char fresh[NET_KEY_SIZE];
    network.dice.Fill(fresh, NET_KEY_SIZE);
    const Bytes join = { 0, 0, 0, 0, 0, 0, 7, 0, 0, 0, 5, 1, 1, 2, 3, 4 };
    Bytes changed = join;
    changed[15]++;
    cHand stranger(true, { 0, 0, 0, 9 }, game.key, fresh);
    CHECK(stranger.Take(Answer(stranger.Greet())));
    CHECK(Answer(stranger.Seal(changed)) == Bytes({ 'L', 'R', NET_PROTOCOL, 4, 0, 0, 0, 9, 4 }));
    CHECK(Answer(stranger.Seal(changed)) == Bytes({ 'L', 'R', NET_PROTOCOL, 4, 0, 0, 0, 9, 4 }) && host.List().size() == 1);     // once more, if it got lost

    network.dice.Fill(fresh, NET_KEY_SIZE);
    cHand guest(true, { 0, 0, 0, 8 }, game.key, fresh);
    CHECK(guest.Take(Answer(guest.Greet())) && host.List().size() == 1);
    CHECK(guest.Open(Answer(guest.Seal(join))) == Bytes({ 0, 0, 1, 0, 0, 0, 0, 7, 0, 0, 0, 3, 2, 0, 2, 7, 0, 1, 0, 3, 4, 0, 1 }));
    CHECK(host.List().size() == 2);
    host.session.Dismiss(2);
    host.session.Update(network.Now());
    CHECK(host.List().size() == 1);
    for (int i = 0; i < 2; i++)     // the packets that said so got lost
        CHECK(guest.Open(Answer(guest.Seal({ 0, 0, 0, 0, 0, 0 }))) == Bytes({ 1 }));

    // A host of another version answers: whatever else it says, that is the reason.
    other.Join(host);
    network.flying.clear();
    other.session.Update(network.Now());
    CHECK(network.flying.size() == 1);
    Bytes refused(network.flying.empty() ? Bytes(8) : network.flying[0].packet);
    refused.resize(9);
    refused[2] = NET_PROTOCOL + 1;
    refused[3] = 4;
    refused[8] = 200;
    other.session.TakePacket({ { 0, 0, 0xffff, 1 }, 0, 2 }, refused.data(), 9, network.Now());
    CHECK(other.session.GetState() == NET_SESSION_JOINING);
    other.session.TakePacket(host.address, refused.data(), 9, network.Now());
    CHECK(other.IsOver(NET_END_OTHER_VERSION));
}

// Packets that come too late or from somebody who does not keep to the rules.
static void TestSessionStrays()
{
    cNetwork network(61, { 0, 0, 0, 0 });
    cComputer host(network), a(network), b(network);
    const auto Give = [&](cComputer &to, const cComputer &from, const Bytes &packet) {
        to.session.TakePacket(from.address, packet.data(), (int)packet.size(), network.Now());
    };
    host.session.Host("x", 2);
    unsigned char fresh[NET_KEY_SIZE];
    const auto Open = [&](cHand &guest, const cComputer &from) {
        network.flying.clear();
        Give(host, from, guest.Greet());
        CHECK(network.flying.size() == 1 && guest.Take(network.flying.empty() ? Bytes() : network.flying[0].packet));
        network.flying.clear();
    };

    // The join comes once more after its sender has left: it must not take the place again.
    a.Join(host);
    a.session.Update(network.Now());
    CHECK(network.flying.size() == 1);
    const Bytes join = network.flying.empty() ? Bytes() : network.flying[0].packet;
    network.Step(5);
    CHECK(host.List().size() == 2);
    a.session.Leave();
    network.Step(5);
    CHECK(host.List().size() == 1);
    Give(host, a, join);
    network.Step(5);
    CHECK(host.List().size() == 1);
    b.Join(host);
    network.Step(5);
    CHECK(b.session.GetState() == NET_SESSION_JOINED);

    // Nobody hears that b leaves; it comes back at once and gets its place.
    b.isDead = true;
    b.session.Leave();
    b.isDead = false;
    b.Join(host);
    network.Step(10);
    CHECK(b.session.GetState() == NET_SESSION_JOINED && host.List().size() == 2 && b.List() == host.List());

    // Somebody else writes the address of b on a packet that opens a connection. That must not throw b out.
    network.dice.Fill(fresh, NET_KEY_SIZE);
    cHand forger(true, { 0, 0, 0, 76 }, host.Offer().key, fresh);
    const Bytes forged = forger.Greet();
    const int number = b.session.GetOwnNumber();
    for (int i = 0; i < 700; i++) {
        if (i % 50 == 0)
            Give(host, b, forged);
        network.Step();
    }
    CHECK(b.session.GetState() == NET_SESSION_JOINED && b.session.GetOwnNumber() == number && host.List().size() == 2 && b.List() == host.List());
    b.session.Leave();
    network.Step(5);

    // Somebody opens a connection, shows signs of life, but never joins: after a while the place is free.
    network.dice.Fill(fresh, NET_KEY_SIZE);
    cHand idle(true, { 0, 0, 0, 77 }, host.Offer().key, fresh);
    Open(idle, a);
    for (int i = 0; i < 60; i++) {
        Give(host, a, idle.Seal({ 0, 0, 0, 0, 0, 0 }));
        if (i == 10) {
            b.Join(host);
            network.Step(5);
            CHECK(b.IsOver(NET_END_FULL));
        }
        network.Step(10);
    }
    b.Join(host);
    network.Step(5);
    CHECK(b.session.GetState() == NET_SESSION_JOINED);
    b.session.Leave();
    network.Step(5);

    // A message without room for the player ends the connection.
    network.dice.Fill(fresh, NET_KEY_SIZE);
    cHand rude(true, { 0, 0, 0, 78 }, host.Offer().key, fresh);
    Open(rude, a);
    Give(host, a, rude.Seal({ 0, 0, 0, 0, 0, 0, 7, 0, 0, 0, 5, 1, 0, 0, 0, 77 }));
    CHECK(host.List().size() == 2);
    Give(host, a, rude.Seal({ 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 6 }));
    host.session.Update(network.Now());
    CHECK(host.List().size() == 1 && host.messages.empty());

    // An offer that answers another search.
    network.flying.clear();
    b.session.StartSearch(network.Now());
    CHECK(!network.flying.empty());
    Bytes search = network.flying.empty() ? Bytes(8) : network.flying[0].packet;
    network.flying.clear();
    search[7]++;
    Give(host, b, search);
    CHECK(network.flying.size() == 1);
    network.Step();
    CHECK(b.session.GetGameCount() == 0);
    search[7]--;
    Give(host, b, search);
    network.Step();
    CHECK(b.session.GetGameCount() == 1);
}

// Damaged and invented packets, for the host and for one who has joined. And a guest who has the keys, but sends the host whatever comes to mind.
static void TestSessionNonsense()
{
    cDice dice(51);
    for (int round = 0; round < 200; round++) {
        cNetwork network((unsigned int)round + 1, GoodNetwork);
        cComputer host(network), a(network), b(network), rude(network);
        std::optional<cHand> hand;
        unsigned short sequence = 0;
        host.session.Host("x", 8);
        a.Join(host);
        b.session.StartSearch(network.Now());
        network.Step(5);
        for (int i = 0; i < 300; i++) {
            if (dice.Below(4) == 0) {
                a.session.Send(dice.Below(4), "abcdef", 6, dice.Below(2) ? NET_SURELY : NET_ONCE_AT_MOST);
                host.session.Send(dice.Below(4), "abcdef", 6, dice.Below(2) ? NET_SURELY : NET_ONCE_AT_MOST);
            }
            for (cNetwork::sFlying &flying : network.flying) {
                for (int changes = dice.Below(3); changes > 0; changes--)
                    flying.packet[(size_t)dice.Below((int)flying.packet.size())] = (unsigned char)(dice.Below(2) ? dice.Next() : dice.Next() & 7);
            }
            const auto Give = [&](const Bytes &packet) { host.session.TakePacket(rude.address, packet.data(), (int)packet.size(), network.Now()); };
            const auto Say = [&](const Bytes &message) {
                Bytes content = { 0, 0, 0, 0, 0, 0, 7, (unsigned char)(sequence >> 8), (unsigned char)sequence, 0, (unsigned char)message.size() };
                content.insert(content.end(), message.begin(), message.end());
                sequence++;
                Give(hand->Seal(content));
            };
            if (i % 10 == 0) {
                unsigned char fresh[NET_KEY_SIZE];
                dice.Fill(fresh, NET_KEY_SIZE);
                hand.emplace(true, Bytes({ 1, 1, (unsigned char)(i >> 8), (unsigned char)i }), host.Offer().key, fresh);
                sequence = 0;
                Give(hand->Greet());
                CHECK(!network.flying.empty() && network.flying.back().to == rude.address && hand->Take(network.flying.back().packet));
                if (dice.Below(4) != 0) {
                    Say({ 1, 0, 0, 0, 77 });
                    CHECK(host.List().size() >= 2);
                }
            } else {
                Bytes message((size_t)dice.Below(9));
                for (unsigned char &byte : message)
                    byte = (unsigned char)(dice.Below(3) ? dice.Next() & 7 : dice.Next());
                Say(message);
            }
            network.Step();
            CHECK(host.List().size() <= 8 && a.List().size() <= 8 && b.session.GetGameCount() <= NET_MOST_GAMES);
        }
    }
}

// The server and everybody who sends something to it, packet by packet as in docs/NETWORK.md.
struct cServer final : cNetServerUser {
    struct sSent {
        sPlatformAddress to;
        Bytes packet;
    };
    std::vector<sSent> sent;
    unsigned int now;
    const std::unique_ptr<cNetServer> server;

    static const unsigned char *Secret()
    {
        static const unsigned char secret[NET_KEY_SIZE] = { 1, 2, 3 };
        return secret;
    }
    explicit cServer(unsigned int relaySpeed = 1000) : now(0xffffff00u), server(new cNetServer(*this, Secret(), relaySpeed, now)) {}
    void SendPacket(const sPlatformAddress &to, const unsigned char *packet, int size) override { sent.push_back({ to, Bytes(packet, packet + size) }); }
    void Wait(unsigned int milliseconds)
    {
        for (unsigned int i = 0; i < milliseconds; i += 1000) {
            now += 1000;
            server->Update(now);
        }
    }
    std::vector<sSent> Give(const sPlatformAddress &from, const Bytes &packet)
    {
        sent.clear();
        server->TakePacket(from, packet.data(), (int)packet.size(), now);
        size_t size = 0;
        for (const sSent &answer : sent)
            size += answer.to == from ? answer.packet.size() : 0;
        CHECK(size <= packet.size());       // or the server could be used to flood somebody whose address is written on the packet
        return sent;
    }
    Bytes Ask(const sPlatformAddress &from, const Bytes &packet)       // the one answer, to the one who asked
    {
        const std::vector<sSent> answers = Give(from, packet);
        CHECK(answers.size() == 1 && answers[0].to == from);
        return answers.size() == 1 ? answers[0].packet : Bytes(100);
    }
};

struct cHostKey {
    unsigned char secret[NET_KEY_SIZE], shared[NET_KEY_SIZE];
    explicit cHostKey(cDice &dice)
    {
        dice.Fill(secret, NET_KEY_SIZE);
        NetPublicKey(shared, secret);
    }
    Bytes Code() const
    {
        Bytes code(10);
        NetCode(code.data(), shared);
        return code;
    }
};

static Bytes operator+(Bytes a, const Bytes &b)
{
    a.insert(a.end(), b.begin(), b.end());
    return a;
}

static Bytes SignInPacket(const cHostKey &key, const Bytes &number) { return cHand::Header(7, number) + Bytes(key.shared, key.shared + 32) + Bytes(16); }

static Bytes ProofPacket(const cHostKey &key, const Bytes &number, const Bytes &check, cDice &dice)
{
    unsigned char fresh[NET_KEY_SIZE], nothing[1];
    dice.Fill(fresh, NET_KEY_SIZE);
    CHECK(check.size() == 56 && Bytes(check.begin(), check.begin() + 8) == cHand::Header(8, number));
    cNetHandshake handshake(false, check.data(), 8, key.secret, fresh);
    Bytes proof = cHand::Header(9, number) + Bytes(key.shared, key.shared + 32) + Bytes(48);
    if (check.size() == 56 && handshake.Read(nothing, check.data() + 8, 48))
        CHECK(handshake.Write(proof.data() + 40, 0, 0));
    return proof;
}

static Bytes AddressBytes(const sPlatformAddress &address)
{
    Bytes bytes;
    for (unsigned int part : address.host) {
        for (int i = 24; i >= 0; i -= 8)
            bytes.push_back((unsigned char)(part >> i & 0xff));
    }
    bytes.push_back((unsigned char)(address.port >> 8));
    bytes.push_back((unsigned char)(address.port & 0xff));
    return bytes;
}

static Bytes AskPacket(const Bytes &code, const Bytes &number, const Bytes &cookie) { return cHand::Header(11, number) + code + cookie + Bytes(32); }

static int SignIn(cServer &server, const cHostKey &key, const sPlatformAddress &from, const Bytes &number, cDice &dice)
{
    const Bytes check = server.Ask(from, SignInPacket(key, number));
    const Bytes answer = server.Ask(from, ProofPacket(key, number, check, dice));
    CHECK(answer.size() == 27 && Bytes(answer.begin(), answer.begin() + 8) == cHand::Header(10, number) && Bytes(answer.begin() + 9, answer.end()) == AddressBytes(from));
    return answer[8];
}

static Bytes GetCookie(cServer &server, const Bytes &code, const sPlatformAddress &from, const Bytes &number)
{
    const Bytes answer = server.Ask(from, AskPacket(code, number, Bytes(16)));
    CHECK(answer.size() == 24 && Bytes(answer.begin(), answer.begin() + 8) == cHand::Header(12, number));
    return Bytes(answer.begin() + 8, answer.begin() + 24);
}

static void TestServer()
{
    const sPlatformAddress home = { { 0x20010db8, 1, 2, 3 }, 0, 2302 }, away = { { 0x20010db8, 9, 2, 3 }, 0, 2303 }, old = { { 0, 0, 0xffff, 0xc0000207 }, 0, 40000 };
    const Bytes hostNumber = { 9, 8, 7, 6 }, guestNumber = { 1, 2, 3, 4 };
    cDice dice(71);
    cServer server;
    const cHostKey key(dice), other(dice);
    for (unsigned char byte : cHostKey(dice).Code())
        printf("%02x", byte);
    printf("\n");

    // Nobody is there. Then the host signs in, and the guest finds it; both hear of each other.
    Bytes cookie = GetCookie(server, key.Code(), away, guestNumber);
    Bytes answer = server.Ask(away, AskPacket(key.Code(), guestNumber, cookie));
    CHECK(answer == cHand::Header(13, guestNumber) + Bytes({ 1 }) + Bytes(50));
    CHECK(SignIn(server, key, home, hostNumber, dice) == 0 && server.server->GetHostCount() == 1);
    std::vector<cServer::sSent> answers = server.Give(away, AskPacket(key.Code(), guestNumber, cookie));
    CHECK(answers.size() == 2);
    if (answers.size() == 2) {
        CHECK(answers[0].to == home && answers[0].packet == cHand::Header(14, hostNumber) + AddressBytes(away));
        CHECK(answers[1].to == away && answers[1].packet == cHand::Header(13, guestNumber) + Bytes({ 0 }) + Bytes(key.shared, key.shared + 32) + AddressBytes(home));
        CHECK(ReadNetAddress(answers[0].packet.data() + 8) == away);
    }
    CHECK(server.Ask(away, AskPacket(other.Code(), guestNumber, cookie))[8] == 1);

    // Over IPv4 it is not signed in; then it is, with the same code.
    const Bytes oldCookie = GetCookie(server, key.Code(), old, guestNumber);
    CHECK(server.Ask(old, AskPacket(key.Code(), guestNumber, oldCookie))[8] == 2);
    const sPlatformAddress home4 = { { 0, 0, 0xffff, 0xcb007105 }, 0, 2302 };
    CHECK(SignIn(server, key, home4, { 5, 5, 5, 5 }, dice) == 0 && server.server->GetHostCount() == 1);
    answers = server.Give(old, AskPacket(key.Code(), guestNumber, oldCookie));
    CHECK(answers.size() == 2 && answers[0].to == home4 && answers[1].packet == cHand::Header(13, guestNumber) + Bytes({ 0 }) + Bytes(key.shared, key.shared + 32) + AddressBytes(home4));

    // The version of the game does not matter: the server answers with that of the question.
    Bytes later = AskPacket(key.Code(), guestNumber, Bytes(16));
    later[2] = 200;
    answer = server.Ask(away, later);
    CHECK(answer.size() == 24 && answer[2] == 200);

    // A cookie is good for its sender only, and not for long. Nobody hears of a question without one.
    sPlatformAddress neighbour = away;
    neighbour.port++;
    CHECK(server.Ask(neighbour, AskPacket(key.Code(), guestNumber, cookie))[3] == 12);
    CHECK(server.Ask(away, AskPacket(key.Code(), hostNumber, cookie))[3] == 12);
    server.Wait(20000);
    CHECK(server.Give(away, AskPacket(key.Code(), guestNumber, cookie)).size() == 2);
    server.Wait(45000);
    CHECK(server.Ask(away, AskPacket(key.Code(), guestNumber, cookie))[3] == 12);
    CHECK(server.server->GetHostCount() == 0);      // the host has not signed in again
    cookie = GetCookie(server, key.Code(), away, guestNumber);
    CHECK(server.Ask(away, AskPacket(key.Code(), guestNumber, cookie))[8] == 1);

    // Somebody who has only the public key of the host, somebody who writes another address on the packet, and an old proof.
    const Bytes check = server.Ask(away, SignInPacket(key, guestNumber));
    cHostKey thief(key);
    dice.Fill(thief.secret, NET_KEY_SIZE);
    CHECK(server.Give(away, ProofPacket(thief, guestNumber, check, dice)).empty());
    const Bytes proof = ProofPacket(key, guestNumber, check, dice);
    CHECK(server.Give(home, proof).empty() && server.server->GetHostCount() == 0);
    Bytes changed = proof;
    changed[60] ^= 1;
    CHECK(server.Give(away, changed).empty());
    CHECK(server.Ask(away, proof)[8] == 0 && server.server->GetHostCount() == 1);
    server.Wait(70000);
    CHECK(server.Give(away, proof).empty() && server.server->GetHostCount() == 0);

    // A host that moves is found at the new address, one that stays remains signed in.
    CHECK(SignIn(server, key, home, hostNumber, dice) == 0);
    for (int i = 0; i < 6; i++) {
        server.Wait(20000);
        CHECK(SignIn(server, key, i < 5 ? home : away, hostNumber, dice) == 0);
    }
    cookie = GetCookie(server, key.Code(), home, guestNumber);
    answers = server.Give(home, AskPacket(key.Code(), guestNumber, cookie));
    CHECK(answers.size() == 2 && answers[0].to == away && server.server->GetHostCount() == 1);

    // From one house only so many hosts and questions, whatever port or address they come from; others do not notice.
    const auto Place = [](unsigned int house, unsigned int computer) { return sPlatformAddress{ { 0x20010db8, house, computer, 1 }, 0, (unsigned short)(2302 + computer) }; };
    for (unsigned int i = 0; i < 20; i++) {
        server.Wait(1000);
        CHECK(SignIn(server, cHostKey(dice), Place(50, i), hostNumber, dice) == (i < 16 ? 0 : 3));
    }
    CHECK(server.server->GetHostCount() == 17);
    int answered = 0;
    for (unsigned int i = 0; i < 1000; i++)
        answered += !server.Give(Place(51, i), AskPacket(key.Code(), guestNumber, Bytes(16))).empty();
    CHECK(answered == 40);
    CHECK(!server.Give(Place(52, 1), AskPacket(key.Code(), guestNumber, Bytes(16))).empty());
    server.Wait(1000);
    CHECK(!server.Give(Place(51, 1), AskPacket(key.Code(), guestNumber, Bytes(16))).empty());

    // Every other size and kind, and keys that no host can have.
    for (int kind = 0; kind < 24; kind++) {
        for (size_t size = 0; size < 130; size++) {
            Bytes packet = cHand::Header(kind, guestNumber) + Bytes(130);
            packet.resize(size);
            server.now += 100;
            const bool isQuestion = (kind == 11 || kind == 16) && size == 66;
            CHECK(server.Give(away, packet).size() == (isQuestion ? 1u : 0u));
        }
    }
}

static Bytes GameBytes(unsigned char dataSum, unsigned char players, const char *name)
{
    Bytes game(38);
    game[3] = dataSum;
    game[4] = players;
    game[5] = 8;
    for (size_t i = 0; name[i] && 6 + i < game.size(); i++)
        game[6 + i] = (unsigned char)name[i];
    return game;
}

// The list of public games.
static void TestPublicGames()
{
    const sPlatformAddress home = { { 0x20010db8, 1, 2, 3 }, 0, 2302 }, away = { { 0x20010db8, 9, 2, 3 }, 0, 2303 }, old = { { 0, 0, 0xffff, 0xc0000207 }, 0, 40000 };
    const Bytes hostNumber = { 9, 8, 7, 6 }, guestNumber = { 1, 2, 3, 4 };
    cDice dice(74);
    cServer server;
    const cHostKey key(dice);
    const auto Say = [&](const sPlatformAddress &from, const Bytes &number, const Bytes &game) { CHECK(server.Give(from, cHand::Header(19, number) + game).empty()); };
    const auto Question = [&](const Bytes &cookie, unsigned char dataSum) { return cHand::Header(20, guestNumber) + cookie + Bytes({ 0, 0, 0, dataSum }) + Bytes(765); };
    const auto List = [&](const sPlatformAddress &from, unsigned char dataSum) {
        const Bytes answer = server.Ask(from, Question(Bytes(16), dataSum));
        CHECK(answer.size() == 24 && answer[3] == 12);
        Bytes list = server.Ask(from, Question(Bytes(answer.begin() + 8, answer.end()), dataSum));
        CHECK(list.size() >= 9 && Bytes(list.begin(), list.begin() + 8) == cHand::Header(21, guestNumber));
        return Bytes(list.begin() + 8, list.end());
    };
    const Bytes nothing = { 0 }, game = GameBytes(7, 1, "Game"), listed = Bytes({ 1 }) + key.Code() + Bytes({ NET_PROTOCOL }) + game;

    // Only who has signed in can have a public game, and signing in alone does not make it public.
    Say(home, hostNumber, game);
    CHECK(List(away, 7) == nothing);
    CHECK(SignIn(server, key, home, hostNumber, dice) == 0 && List(away, 7) == nothing);
    Say(home, guestNumber, game);
    Say(away, hostNumber, game);
    CHECK(List(away, 7) == nothing && server.server->GetPublicCount() == 0);
    Say(home, hostNumber, game);
    CHECK(List(away, 7) == listed && List(old, 7) == listed && server.server->GetPublicCount() == 1);      // whoever can reach it, perhaps through the relay
    Say(home, hostNumber, GameBytes(7, 5, "Other"));
    CHECK(List(away, 7) == Bytes({ 1 }) + key.Code() + Bytes({ NET_PROTOCOL }) + GameBytes(7, 5, "Other"));

    // Closed, impossible, or silent for too long. The host stays signed in.
    for (const Bytes &end : { Bytes(38), GameBytes(7, 0, "Nobody"), GameBytes(7, 9, "Too many") }) {
        Say(home, hostNumber, game);
        CHECK(List(away, 7) == listed);
        Say(home, hostNumber, end);
        CHECK(List(away, 7) == nothing);
    }
    Say(home, hostNumber, game);
    server.Wait(20000);
    CHECK(List(away, 7) == listed);
    server.Wait(1000);
    CHECK(List(away, 7) == nothing && server.server->GetHostCount() == 1);

    // A name without an end gets one. Whoever comes to the place of a host that has gone is not public by that.
    Say(home, hostNumber, GameBytes(7, 1, "0123456789012345678901234567890123456789"));
    CHECK(List(away, 7).back() == 0);
    server.Wait(61000);
    CHECK(SignIn(server, cHostKey(dice), home, hostNumber, dice) == 0 && List(away, 7) == nothing);

    static const unsigned char DATA_SUMS[] = { 7, 6, 5 };
    // More than fit: first those that this guest can join.
    for (unsigned int i = 0; i < 40; i++) {
        const sPlatformAddress from = { { 0x20010db8, 100 + i, 0, 1 }, 0, 2302 };
        CHECK(SignIn(server, cHostKey(dice), from, hostNumber, dice) == 0);
        Say(from, hostNumber, GameBytes((unsigned char)(i % 4 == 0 ? 7 : 6), (unsigned char)(i == 0 ? 8 : 1), "Many"));
    }
    for (const unsigned char dataSum : DATA_SUMS) {
        server.Wait(1000);
        const Bytes list = List(away, dataSum);
        CHECK(list.size() == 785 && list[0] == 16);
        int fitting = 0;
        for (size_t i = 0; list.size() == 785 && i < 16; i++) {
            const bool isFitting = list[1 + i * 49 + 14] == dataSum && list[1 + i * 49 + 15] < 8;
            CHECK(!isFitting || fitting == (int)i);
            fitting += isFitting;
        }
        CHECK(fitting == (dataSum == 7 ? 9 : dataSum == 6 ? 16 : 0));
    }
}

// The code as text: published nowhere, so these are calculated by hand. 5 bits are one letter.
static void TestCodeText()
{
    const Bytes code = { 0x00, 0x44, 0x32, 0x14, 0xc7, 0x42, 0x54, 0xb6, 0x35, 0xcf };       // the numbers 0 to 15
    char text[NET_CODE_TEXT];
    NetCodeToText(text, code.data());
    CHECK(strcmp(text, "0123-4567-89AB-CDEF") == 0);
    Bytes read(10);
    for (const char *way : { "0123-4567-89AB-CDEF", "0123456789abcdef", "ol23 4567 89ab cdef", "-Oi234567-89AbCdEf " })
        CHECK(NetCodeFromText(read.data(), way) && read == code);
    for (const char *way : { "", "0123-4567-89AB-CDE", "0123-4567-89AB-CDEF0", "0123-4567-89AB-CDEU", "0123-4567-89AB-CDE\xe4", "0123-4567-89AB-CDEF-0123-4567" })
        CHECK(!NetCodeFromText(read.data(), way));
    cDice dice(73);
    for (int i = 0; i < 1000; i++) {
        Bytes random(10);
        dice.Fill(random.data(), 10);
        NetCodeToText(text, random.data());
        CHECK(strlen(text) == 19 && NetCodeFromText(read.data(), text) && read == random);
    }
}

// What the routers of players do with packets from outside. The names are those of RFC 4787.
enum eRouter {
    ROUTER_OPEN,                // lets everything in
    ROUTER_ADDRESS,             // what comes from an address that something was sent to (address-dependent filtering)
    ROUTER_PORT,                // and from the same port there (address and port-dependent filtering)
    ROUTER_OTHER_PORTS          // the same, and it uses a port of its own for each destination (address and port-dependent mapping)
};

struct cInternet;
struct cHome final : cNetSessionUser, cNetIntroductionUser {
    struct sWay {
        sPlatformAddress to;
        unsigned short   port;      // that others see
    };
    cInternet &internet;
    const sPlatformAddress address;
    const eRouter router;
    std::vector<sWay> ways;
    cNetSession session;
    cNetIntroduction introduction;

    cHome(cInternet &internet_, const sPlatformAddress &address_, eRouter router_);
    void SendPacket(const sPlatformAddress &to, const unsigned char *packet, int size) override;
    void SendPacketToEveryone(const unsigned char *packet, int size) override
    {
        sPlatformAddress known[cNetIntroduction::MOST_ADDRESSES];
        const int count = introduction.GetAddresses(known);
        for (int i = 0; i < count; i++)
            SendPacket(known[i], packet, size);
    }
    void GetRandomBytes(unsigned char *bytes, int size) override;
    void PlayerCame(int) override {}
    void PlayerGone(int) override {}
    void HostChanged(int) override {}
    void TakeMessage(int, const unsigned char *, int) override {}
    bool LetsIn(const sPlatformAddress &from, unsigned short port) const
    {
        for (const sWay &way : ways) {
            sPlatformAddress to = way.to;
            if (router == ROUTER_ADDRESS)
                to.port = from.port;
            if (port == way.port && (router == ROUTER_OPEN || to == from))
                return true;
        }
        return router == ROUTER_OPEN && port == address.port;
    }
};

struct cInternet final : cNetServerUser, cNetRoomUser {
    struct sFlying {
        unsigned int time;
        sPlatformAddress from, to;
        Bytes packet;
    };
    cDice dice;
    sNetworkQuality quality;
    unsigned int time;
    std::vector<sFlying> flying;
    std::vector<cHome *> homes;
    std::unique_ptr<cNetRooms> rooms;       // of the server, if it has any
    std::unique_ptr<cNetServer> server;
    bool hasServer;
    const unsigned int relaySpeed;
    const sPlatformAddress places[2];       // of the server

    cInternet(unsigned int seed, const sNetworkQuality &quality_, unsigned int relaySpeed_ = 1000, int roomCount = 0)
        : dice(seed), quality(quality_), time(0xffff0000u), hasServer(true), relaySpeed(relaySpeed_),
          places{ { { 0, 0, 0xffff, 0x01010101 }, 0, 2310 }, { { 0x20010db8, 0, 0, 1 }, 0, 2310 } }
    {
        if (roomCount > 0)
            rooms.reset(new cNetRooms(*this, roomCount));
        StartServer();
    }
    void GetRandomBytes(unsigned char *bytes, int size) override { dice.Fill(bytes, size); }
    void StartServer()
    {
        unsigned char secret[NET_KEY_SIZE];
        dice.Fill(secret, NET_KEY_SIZE);
        server.reset(new cNetServer(*this, secret, relaySpeed, time, rooms.get()));
    }
    void Fly(const sPlatformAddress &from, const sPlatformAddress &to, const unsigned char *packet, int size)
    {
        if (dice.Below(100) < quality.lost)
            return;
        for (int copies = dice.Below(100) < quality.doubled ? 2 : 1; copies > 0; copies--)
            flying.push_back({ time + (unsigned int)(quality.shortest + dice.Below(quality.longest - quality.shortest + 1)), from, to, Bytes(packet, packet + size) });
    }
    void SendPacket(const sPlatformAddress &to, const unsigned char *packet, int size) override { Fly(places[IsNetIPv4(to) ? 0 : 1], to, packet, size); }
    void Step()
    {
        time += 10;
        for (size_t i = 0; i < flying.size();) {
            if ((int)(flying[i].time - time) > 0) {
                i++;
                continue;
            }
            const sFlying packet = flying[i];
            flying.erase(flying.begin() + (std::ptrdiff_t)i);
            if (hasServer && (packet.to == places[0] || packet.to == places[1])
                && !(rooms && rooms->TakePacket(packet.from, packet.packet.data(), (int)packet.packet.size(), time)))
                server->TakePacket(packet.from, packet.packet.data(), (int)packet.packet.size(), time);
            for (cHome *home : homes) {
                sPlatformAddress to = packet.to;
                to.port = home->address.port;
                if (!(to == home->address) || !home->LetsIn(packet.from, packet.to.port))
                    continue;
                sPlatformAddress from = packet.from;
                int size = (int)packet.packet.size();
                if (const unsigned char *const inner = home->introduction.TakeRelayed(from, packet.packet.data(), size))
                    home->session.TakePacket(from, inner, size, time);
                else if (!home->introduction.TakePacket(packet.from, packet.packet.data(), (int)packet.packet.size(), time))
                    home->session.TakePacket(packet.from, packet.packet.data(), (int)packet.packet.size(), time);
            }
        }
        if (rooms)
            rooms->Update(time);
        server->Update(time);
        for (cHome *home : homes) {
            home->session.Update(time);
            if (home->session.GetGameCount() > 0)
                home->introduction.SetReached();
            home->introduction.Update(time);
        }
    }
    template <class T> int StepUntil(int most, T isDone)       // milliseconds, or -1
    {
        for (int i = 0; i < most; i += 10) {
            if (isDone())
                return i;
            Step();
        }
        return isDone() ? most : -1;
    }
};

cHome::cHome(cInternet &internet_, const sPlatformAddress &address_, eRouter router_)
    : internet(internet_), address(address_), router(router_), session(*this, 7), introduction(*this)
{
    internet.homes.push_back(this);
}
void cHome::GetRandomBytes(unsigned char *bytes, int size) { internet.dice.Fill(bytes, size); }
void cHome::SendPacket(const sPlatformAddress &to, const unsigned char *packet, int size)
{
    if (cNetIntroduction::IsRelayed(to)) {
        introduction.SendRelayed(to, packet, size);
        return;
    }
    size_t i = 0;
    while (i < ways.size() && !(ways[i].to == to))
        i++;
    if (i == ways.size())
        ways.push_back({ to, router == ROUTER_OTHER_PORTS ? (unsigned short)(40000 + ways.size()) : address.port });
    sPlatformAddress from = address;
    from.port = ways[i].port;
    internet.Fly(from, to, packet, size);
}

static Bytes CodeOf(const cHome &host)
{
    unsigned char key[NET_KEY_SIZE];
    Bytes code(10);
    NetPublicKey(key, host.session.GetSecretKey());
    NetCode(code.data(), key);
    return code;
}

static const sPlatformAddress HOME4 = { { 0, 0, 0xffff, 0x02020202 }, 0, 2302 }, AWAY4 = { { 0, 0, 0xffff, 0x03030303 }, 0, 51000 };
static const sPlatformAddress HOME6 = { { 0x20010db8, 2, 0, 2 }, 0, 2302 }, AWAY6 = { { 0x20010db8, 3, 0, 3 }, 0, 51000 };

// Finds each other through the server and plays. Milliseconds until the guest is in the game, or -1.
static int Introduce(unsigned int seed, const sNetworkQuality &quality, bool isHostIPv4, bool isGuestIPv4, eRouter hostRouter, eRouter guestRouter, int most, bool *isRelayed = 0,
                     unsigned int relaySpeed = 1000)
{
    cInternet internet(seed, quality, relaySpeed);
    const std::unique_ptr<cHome> host(new cHome(internet, isHostIPv4 ? HOME4 : HOME6, hostRouter)), guest(new cHome(internet, isGuestIPv4 ? AWAY4 : AWAY6, guestRouter));
    host->session.Host("Far away", 8);
    host->introduction.StartHosting(internet.places + (isHostIPv4 ? 0 : 1), 1, host->session.GetSecretKey(), internet.time);
    CHECK(internet.StepUntil(20000, [&] { return host->introduction.GetState() == NET_INTRODUCTION_DONE; }) >= 0);
    guest->session.StartSearch(internet.time);
    guest->introduction.StartAsking(internet.places + (isGuestIPv4 ? 0 : 1), 1, CodeOf(*host).data(), internet.time);
    const int found = internet.StepUntil(most, [&] { return guest->session.GetGameCount() > 0; });
    if (found < 0)
        return -1;
    const sNetGame game = guest->session.GetGame(0);
    CHECK(memcmp(game.key, guest->introduction.GetHostKey(), NET_KEY_SIZE) == 0);
    if (isRelayed)
        *isRelayed = cNetIntroduction::IsRelayed(game.address);
    guest->session.Join(game, internet.time);
    guest->introduction.Stop();         // as the game does; what is relayed goes on
    const int joined = internet.StepUntil(10000, [&] { return guest->session.GetState() == NET_SESSION_JOINED; });
    internet.StepUntil(90000, [] { return false; });        // longer than the server remembers a relay that nobody uses, and nobody is lost
    CHECK(joined < 0 || (guest->session.GetState() == NET_SESSION_JOINED && host->session.GetPlayerCount() == 2));
    return joined < 0 ? -1 : found + joined;
}

// From the list into the game, and out of the list again.
static void TestPublicGame(const sNetworkQuality &quality, unsigned int seed, bool isHostIPv4, bool isGuestIPv4, eRouter router)
{
    cInternet internet(seed, quality);
    const std::unique_ptr<cHome> host(new cHome(internet, isHostIPv4 ? HOME4 : HOME6, router)), guest(new cHome(internet, isGuestIPv4 ? AWAY4 : AWAY6, router));
    host->session.Host("Everybody's", 8);
    host->introduction.StartHosting(internet.places + (isHostIPv4 ? 0 : 1), 1, host->session.GetSecretKey(), internet.time);
    guest->introduction.StartListing(internet.places + (isGuestIPv4 ? 0 : 1), 1, 7, internet.time);
    const cNetIntroduction &list = guest->introduction;
    CHECK(internet.StepUntil(30000, [&] { return host->introduction.GetState() == NET_INTRODUCTION_DONE && list.GetState() == NET_INTRODUCTION_DONE; }) >= 0);
    CHECK(list.IsListing() && list.GetListedCount() == 0);
    sNetListing game = { 7, 1, 8, "Everybody's" };
    host->introduction.Offer(&game);
    CHECK(internet.StepUntil(30000, [&] { return list.GetListedCount() == 1; }) >= 0);
    const sNetListed listed = list.GetListed(0);
    CHECK(Bytes(listed.code, listed.code + 10) == CodeOf(*host) && listed.protocol == NET_PROTOCOL && listed.game.dataSum == 7 && listed.game.players == 1 && listed.game.mostPlayers == 8
          && strcmp(listed.game.name, "Everybody's") == 0);
    game.players = 2;
    host->introduction.Offer(&game);
    CHECK(internet.StepUntil(30000, [&] { return list.GetListedCount() == 1 && list.GetListed(0).game.players == 2; }) >= 0);
    internet.StepUntil(60000, [] { return false; });
    CHECK(quality.lost > 0 || list.GetListedCount() == 1);

    guest->session.StartSearch(internet.time);
    guest->introduction.StartAsking(internet.places + (isGuestIPv4 ? 0 : 1), 1, listed.code, internet.time);
    CHECK(list.GetListedCount() == 0 && !list.IsListing());
    CHECK(internet.StepUntil(60000, [&] { return guest->session.GetGameCount() > 0; }) >= 0);
    if (guest->session.GetGameCount() > 0)
        guest->session.Join(sNetGame(guest->session.GetGame(0)), internet.time);
    CHECK(internet.StepUntil(10000, [&] { return guest->session.GetState() == NET_SESSION_JOINED; }) >= 0);
    guest->introduction.Stop();

    CHECK(internet.StepUntil(30000, [&] { return internet.server->GetPublicCount() == 1; }) >= 0);
    if (seed % 2 == 0)
        host->introduction.Offer(0);        // the race begins, and the host stays signed in
    else
        host->introduction.Stop();
    CHECK(internet.StepUntil(quality.lost > 0 ? 40000 : 200, [&] { return internet.server->GetPublicCount() == 0; }) >= 0);
    CHECK(internet.server->GetHostCount() == 1);
}

static const unsigned char ANY_ROOM[NET_CODE_SIZE] = {};

// Asks the server for a room and goes in. Milliseconds, or -1.
static int EnterRoom(cInternet &internet, cHome &home, const unsigned char *code, int most)
{
    home.introduction.StartAsking(internet.places + (IsNetIPv4(home.address) ? 0 : 1), 1, code, internet.time);
    sNetGame game = {};
    const int asked = internet.StepUntil(most, [&] { return home.introduction.GetRoom(game.address, game.key, game.ticket); });
    home.introduction.Stop();
    if (asked < 0)
        return -1;
    home.session.Join(game, internet.time);
    const int joined = internet.StepUntil(most, [&] { return home.session.GetState() == NET_SESSION_JOINED && home.session.GetPlayerCount() > 0; });
    return joined < 0 ? -1 : asked + joined;
}

// The first one gets a free room of the server, names it, and the others find it in the list.
static void TestServerRooms(const sNetworkQuality &quality, unsigned int seed, eRouter router)
{
    cInternet internet(seed, quality, 1000, 2);
    const cNetRooms &rooms = *internet.rooms;
    const std::unique_ptr<cHome> first(new cHome(internet, HOME4, router)), second(new cHome(internet, AWAY6, router)), third(new cHome(internet, AWAY4, router)),
        fourth(new cHome(internet, HOME6, router));
    const int time = EnterRoom(internet, *first, ANY_ROOM, 30000);
    CHECK(time >= 0 && (quality.lost > 0 || time < 1000) && first->session.IsRoom() && first->session.GetOwnNumber() == 1 && rooms.GetUsedCount() == 1);
    unsigned char code[NET_CODE_SIZE];
    sNetListing game;
    CHECK(!rooms.GetListing(0, code, game) && !rooms.GetListing(1, code, game));       // without a name it is nobody's business
    first->session.NameRoom("Mine", true);

    second->introduction.StartListing(internet.places + 1, 1, 7, internet.time);
    CHECK(internet.StepUntil(30000, [&] { return second->introduction.GetListedCount() == 1; }) >= 0);
    const sNetListed listed = second->introduction.GetListed(0);
    CHECK(strcmp(listed.game.name, "Mine") == 0 && listed.game.players == 1 && listed.game.mostPlayers == 8 && listed.game.dataSum == 7 && listed.protocol == NET_PROTOCOL);
    CHECK(EnterRoom(internet, *second, listed.code, 30000) >= 0 && second->session.GetOwnNumber() == 2 && rooms.GetUsedCount() == 1 && rooms.GetPlayerCount() == 2);
    second->session.NameRoom("Theirs", true);       // only the first one may

    // Another room for the next one. A third there is not, but the known one can still be entered.
    CHECK(EnterRoom(internet, *third, ANY_ROOM, 30000) >= 0 && third->session.GetOwnNumber() == 1 && rooms.GetUsedCount() == 2 && rooms.GetPlayerCount() == 3);
    CHECK(EnterRoom(internet, *fourth, ANY_ROOM, 5000) < 0);
    CHECK(internet.StepUntil(30000, [&] { return rooms.GetListing(0, code, game) || rooms.GetListing(1, code, game); }) >= 0 && strcmp(game.name, "Mine") == 0 && game.players == 2);

    // A locked room is in no list, and nobody comes in.
    first->session.SetLocked(true);
    CHECK(internet.StepUntil(10000, [&] { return !rooms.GetListing(0, code, game) && !rooms.GetListing(1, code, game); }) >= 0);
    CHECK(EnterRoom(internet, *fourth, listed.code, 5000) < 0);
    first->session.SetLocked(false);

    // The room goes on without the first one, and once all have left it is free for others, with another code.
    first->session.Leave();
    CHECK(internet.StepUntil(30000, [&] { return rooms.GetPlayerCount() == 2; }) >= 0);
    CHECK(internet.StepUntil(30000, [&] { return second->session.GetPlayerCount() == 1 && second->session.GetPlayer(0).isHost; }) >= 0);
    second->session.Leave();
    CHECK(internet.StepUntil(30000, [&] { return rooms.GetUsedCount() == 1; }) >= 0);
    CHECK(EnterRoom(internet, *fourth, listed.code, 5000) < 0);
    CHECK(EnterRoom(internet, *fourth, ANY_ROOM, 30000) >= 0 && fourth->session.GetOwnNumber() == 1 && rooms.GetUsedCount() == 2);
}

// The players hear at once that the server ends.
static void TestServerEnds()
{
    cInternet internet(6, GoodNetwork, 1000, 2);
    const std::unique_ptr<cHome> first(new cHome(internet, HOME4, ROUTER_PORT)), second(new cHome(internet, AWAY6, ROUTER_PORT));
    CHECK(EnterRoom(internet, *first, ANY_ROOM, 30000) >= 0 && EnterRoom(internet, *second, ANY_ROOM, 30000) >= 0 && internet.rooms->GetUsedCount() == 2);
    internet.rooms->Close();
    CHECK(internet.StepUntil(200, [&] { return first->session.GetEnd() == NET_END_HOST_LEFT && second->session.GetEnd() == NET_END_HOST_LEFT; }) >= 0);
}

// Who only wants to keep the server busy.
static void TestRoomTickets()
{
    cInternet internet(5, GoodNetwork, 1000, 8);
    cNetRooms &rooms = *internet.rooms;
    unsigned char key[NET_KEY_SIZE], packet[NET_OPEN_SIZE] = {};
    unsigned int number = 0, again = 0;
    sPlatformAddress from = AWAY4;
    CHECK(rooms.GetTicket(from, ANY_ROOM, internet.time, key, number) && number != 0 && rooms.GetTicket(from, ANY_ROOM, internet.time, key, again) && again == number);
    for (int i = 1; i < 20; i++) {                      // many at one address do not get all rooms
        from.port++;
        CHECK(rooms.GetTicket(from, ANY_ROOM, internet.time, key, number) == (i < cNetRooms::MOST_RESERVED_AT_ONE_PLACE));
    }
    CHECK(rooms.GetTicket(HOME4, ANY_ROOM, internet.time, key, number));
    // Without the number, or from elsewhere, the server does not answer.
    internet.flying.clear();
    WriteNetHeader(packet, { NET_PROTOCOL, NET_PACKET_OPEN, number + 2 });
    CHECK(rooms.TakePacket(HOME4, packet, sizeof(packet), internet.time));
    WriteNetHeader(packet, { NET_PROTOCOL, NET_PACKET_OPEN, number });
    CHECK(rooms.TakePacket(HOME6, packet, sizeof(packet), internet.time));
    WriteNetHeader(packet, { NET_PROTOCOL, NET_PACKET_SEARCH, number });
    CHECK(!rooms.TakePacket(HOME4, packet, sizeof(packet), internet.time));
    CHECK(internet.flying.empty() && rooms.GetPlayerCount() == 0);
    // Rooms that nobody came for are free again.
    rooms.Update(internet.time + cNetRooms::TICKET_VALID);
    CHECK(rooms.GetTicket(from, ANY_ROOM, internet.time + cNetRooms::TICKET_VALID, key, number));
}

static void TestIntroduction()
{
    for (eRouter router : { ROUTER_OPEN, ROUTER_PORT, ROUTER_OTHER_PORTS })
        TestServerRooms({ 0, 0, 20, 60 }, 700 + (unsigned int)router, router);
    for (unsigned int seed = 710; seed < 720; seed++)
        TestServerRooms({ 20, 10, 10, 200 }, seed, ROUTER_PORT);
    TestRoomTickets();
    TestServerEnds();
    unsigned int next = 90;
    for (int i = 0; i < 4; i++) {
        TestPublicGame({ 0, 0, 20, 60 }, next++, i % 2 == 0, i % 2 == 0, i < 2 ? ROUTER_PORT : ROUTER_OTHER_PORTS);
        TestPublicGame({ 0, 0, 20, 60 }, next++, i % 2 == 0, i % 2 != 0, ROUTER_PORT);
        TestPublicGame({ 20, 10, 10, 200 }, next++, i % 2 == 0, i % 2 == 0, ROUTER_PORT);
    }
    // Each kind of router with each other. Those that only let in known ports do not get along with those that use another port each time, and need the relay.
    const eRouter routers[] = { ROUTER_OPEN, ROUTER_ADDRESS, ROUTER_PORT, ROUTER_OTHER_PORTS };
    for (bool isIPv4 : { true, false }) {
        printf(isIPv4 ? "introduced over IPv4:" : "introduced over IPv6:");
        for (eRouter host : routers) {
            for (eRouter guest : routers) {
                bool isRelayed = false;
                const int time = Introduce(81, { 0, 0, 20, 60 }, isIPv4, isIPv4, host, guest, 30000, &isRelayed);
                const bool isHopeless = (host == ROUTER_OTHER_PORTS && guest >= ROUTER_PORT) || (guest == ROUTER_OTHER_PORTS && host >= ROUTER_PORT);
                CHECK(isHopeless == isRelayed && time >= 0 && time < (isHopeless ? 7000 : 4000));
                printf(" %d", time);
            }
        }
        printf("\n");
    }
    for (bool isIPv4 : { true, false }) {
        bool isRelayed = false;
        const int time = Introduce(84, { 0, 0, 20, 60 }, isIPv4, !isIPv4, ROUTER_OTHER_PORTS, ROUTER_PORT, 30000, &isRelayed);
        CHECK(isRelayed && time >= 0 && time < 3000);
        CHECK(Introduce(84, { 0, 0, 20, 60 }, isIPv4, !isIPv4, ROUTER_OPEN, ROUTER_OPEN, 30000, 0, 0) < 0);        // a server without relays
    }
    int longest = 0;
    for (unsigned int seed = 1; seed <= 100; seed++) {
        const int time = Introduce(seed, { 20, 10, 10, 200 }, seed % 2 == 0, seed % 2 == 0, ROUTER_PORT, seed % 4 < 2 ? ROUTER_PORT : ROUTER_OTHER_PORTS, 60000);
        CHECK(time >= 0);
        longest = time > longest ? time : longest;
    }
    printf("introduced in a bad network: after %d ms at most\n", longest);

    cInternet internet(82, { 0, 0, 5, 5 });
    const std::unique_ptr<cHome> host(new cHome(internet, HOME4, ROUTER_PORT)), guest(new cHome(internet, AWAY4, ROUTER_PORT)), newGuest(new cHome(internet, AWAY6, ROUTER_PORT));
    const auto State = [](const cHome &home) { return home.introduction.GetState(); };
    host->session.Host("x", 8);
    const Bytes code = CodeOf(*host);
    CHECK(State(*guest) == NET_INTRODUCTION_NONE);

    // The guest asks before the host is there, and one who has only IPv6 gets to it only through the server.
    guest->introduction.StartAsking(internet.places, 2, code.data(), internet.time);
    guest->session.StartSearch(internet.time);
    newGuest->introduction.StartAsking(internet.places + 1, 1, code.data(), internet.time);
    CHECK(State(*guest) == NET_INTRODUCTION_WAITING);
    CHECK(internet.StepUntil(1000, [&] { return State(*guest) == NET_INTRODUCTION_UNKNOWN; }) >= 0);
    host->introduction.StartHosting(internet.places, 1, host->session.GetSecretKey(), internet.time);
    CHECK(internet.StepUntil(6000, [&] { return guest->session.GetGameCount() == 1; }) >= 0);
    CHECK(internet.StepUntil(6000, [&] { return State(*newGuest) == NET_INTRODUCTION_OTHER_NETWORK; }) >= 0);
    CHECK(State(*guest) == NET_INTRODUCTION_DONE && newGuest->session.GetGameCount() == 0);
    sPlatformAddress relayed[cNetIntroduction::MOST_ADDRESSES];
    CHECK(internet.StepUntil(1000, [&] { return newGuest->introduction.GetAddresses(relayed) == 1; }) >= 0 && cNetIntroduction::IsRelayed(relayed[0]));
    CHECK(guest->introduction.GetAddresses(relayed) == 1 && !cNetIntroduction::IsRelayed(relayed[0]) && internet.server->GetRelayCount() == 1);

    // The server starts again and knows nobody; soon it does. Then it is gone for good, and both notice.
    internet.StartServer();
    CHECK(internet.server->GetHostCount() == 0);
    CHECK(internet.StepUntil(21000, [&] { return internet.server->GetHostCount() == 1; }) >= 0);
    internet.StepUntil(300000, [] { return false; });
    CHECK(internet.server->GetHostCount() == 1 && State(*host) == NET_INTRODUCTION_DONE);
    internet.hasServer = false;
    CHECK(internet.StepUntil(90000, [&] { return State(*host) == NET_INTRODUCTION_WAITING && State(*guest) == NET_INTRODUCTION_WAITING; }) >= 0);
    CHECK(guest->session.GetGameCount() == 1);      // which does not disturb the search

    // Somebody in between with a key of their own: the guest does not go there.
    guest->introduction.StartAsking(internet.places, 1, code.data(), internet.time);
    internet.flying.clear();
    cHostKey thief(internet.dice);
    unsigned char asked[NET_PACKET_SIZE] = {};
    guest->introduction.Stop();
    guest->introduction.StartAsking(internet.places, 1, code.data(), internet.time);
    CHECK(internet.flying.size() == 1 && internet.flying[0].packet.size() == 66);
    if (!internet.flying.empty())
        std::copy(internet.flying[0].packet.begin(), internet.flying[0].packet.end(), asked);
    const Bytes number(asked + 4, asked + 8);
    const auto Give = [&](const sPlatformAddress &from, const Bytes &packet) { CHECK(guest->introduction.TakePacket(from, packet.data(), (int)packet.size(), internet.time)); };
    const Bytes forged = cHand::Header(13, number) + Bytes({ 0 }) + Bytes(thief.shared, thief.shared + 32) + AddressBytes(HOME4);
    sPlatformAddress addresses[cNetIntroduction::MOST_ADDRESSES];
    Give(internet.places[0], forged);
    CHECK(guest->introduction.GetAddresses(addresses) == 0 && State(*guest) == NET_INTRODUCTION_WAITING);
    unsigned char key[NET_KEY_SIZE];
    NetPublicKey(key, host->session.GetSecretKey());
    const Bytes right = cHand::Header(13, number) + Bytes({ 0 }) + Bytes(key, key + 32) + AddressBytes(HOME4);
    Give(HOME4, right);                 // not from the server
    Give(internet.places[0], cHand::Header(13, { 1, 1, 1, 1 }) + Bytes(right.begin() + 8, right.end()));
    Give(internet.places[0], Bytes(right.begin(), right.end() - 1));
    CHECK(guest->introduction.GetAddresses(addresses) == 0);
    Give(internet.places[0], right);
    CHECK(guest->introduction.GetAddresses(addresses) == 1 && addresses[0] == HOME4);
    // A hello from another port of the host is worth a try, one from another address is not.
    sPlatformAddress other = HOME4;
    other.port = 999;
    Give(other, cHand::Header(15, { 0, 0, 0, 0 }));
    CHECK(guest->introduction.GetAddresses(addresses) == 2 && addresses[1] == other);
    Give(AWAY4, cHand::Header(15, { 0, 0, 0, 0 }));
    CHECK(guest->introduction.GetAddresses(addresses) == 2 && addresses[1] == other);
    // The packets of the session are for the session.
    for (int kind = 0; kind < 7; kind++) {
        const Bytes packet = cHand::Header(kind, number);
        CHECK(!guest->introduction.TakePacket(HOME4, packet.data(), (int)packet.size(), internet.time));
    }

    // The host says hello for two seconds, five times a second, and to 16 guests at most at the same time.
    host->introduction.StartHosting(internet.places, 1, host->session.GetSecretKey(), internet.time);
    const Bytes hostNumber(internet.flying.back().packet.begin() + 4, internet.flying.back().packet.begin() + 8);
    const auto CountHellos = [&](const Bytes &packet, int guests) {
        int hellos = 0;
        for (int i = 0; i < guests; i++) {
            Bytes one = packet;
            one[25] = (unsigned char)(one[25] + i);
            for (int twice = 0; twice < 2; twice++)
                CHECK(host->introduction.TakePacket(internet.places[0], one.data(), (int)one.size(), internet.time));
        }
        for (int i = 0; i < 500; i++) {
            for (const cInternet::sFlying &flying : internet.flying)
                hellos += flying.packet.size() == 8 && flying.packet[3] == 15;
            internet.flying.clear();
            internet.time += 10;
            host->introduction.Update(internet.time);
        }
        return hellos;
    };
    const Bytes news = cHand::Header(14, hostNumber) + AddressBytes(AWAY4);
    CHECK(CountHellos(news, 1) == 10);
    CHECK(CountHellos(news, 40) == 40 - 16 + 160);
    CHECK(CountHellos(cHand::Header(14, number) + AddressBytes(AWAY4), 1) == 0);

    // Nonsense.
    cDice dice(83);
    for (int i = 0; i < 20000; i++) {
        cHome &home = i % 2 ? *host : *guest;
        const Bytes &its = i % 2 ? hostNumber : number;
        Bytes packet = cHand::Header(7 + dice.Below(12), its) + Bytes((size_t)dice.Below(80));
        for (size_t j = 8; j < packet.size(); j++)
            packet[j] = (unsigned char)dice.Next();
        home.introduction.TakePacket(dice.Below(8) ? internet.places[0] : HOME4, packet.data(), (int)packet.size(), internet.time);
        sPlatformAddress from = internet.places[0];
        int size = (int)packet.size();
        sPlatformAddress wrong = HOME4;
        CHECK(home.introduction.TakeRelayed(wrong, packet.data(), size) == 0 && wrong == HOME4);
        const unsigned char *const inner = home.introduction.TakeRelayed(from, packet.data(), size);
        CHECK(inner == 0 ? size == (int)packet.size() : inner == packet.data() + 8 && size == (int)packet.size() - 8);
        home.introduction.Update(internet.time += 10);
        CHECK(internet.flying.size() < 100);
        internet.flying.clear();
    }
}

// The relay by itself: who may use it, how much, and how long.
static void TestRelay()
{
    const sPlatformAddress home = { { 0x20010db8, 1, 2, 3 }, 0, 2302 }, moved = { { 0x20010db8, 1, 2, 3 }, 0, 999 }, away = { { 0, 0, 0xffff, 0xc0000207 }, 0, 40000 };
    const sPlatformAddress stranger = { { 0x20010db8, 7, 2, 3 }, 0, 2302 };
    const Bytes hostNumber = { 9, 8, 7, 6 }, guestNumber = { 1, 2, 3, 4 };
    cDice dice(75);
    cServer server;
    const cHostKey key(dice), other(dice);
    CHECK(SignIn(server, key, home, hostNumber, dice) == 0);
    const auto AskRelay = [&](cServer &at, const sPlatformAddress &from, const cHostKey &host) {
        Bytes ask = AskPacket(host.Code(), guestNumber, GetCookie(at, host.Code(), from, guestNumber));
        ask[3] = 16;
        const Bytes answer = at.Ask(from, ask);
        CHECK(answer.size() == 13 && Bytes(answer.begin(), answer.begin() + 8) == cHand::Header(17, guestNumber));
        return Bytes(answer.begin() + 8, answer.end());
    };
    // Only with a cookie, only to a host that is there, and the same one for who asks again.
    Bytes withoutCookie = AskPacket(key.Code(), guestNumber, Bytes(16));
    withoutCookie[3] = 16;
    CHECK(server.Ask(away, withoutCookie)[3] == 12 && server.server->GetRelayCount() == 0);
    CHECK(AskRelay(server, away, other) == Bytes({ 1, 0, 0, 0, 0 }));
    const Bytes relay = AskRelay(server, away, key), number(relay.begin() + 1, relay.end());
    CHECK(relay[0] == 0 && AskRelay(server, away, key) == relay && server.server->GetRelayCount() == 1);

    // What one of the two sends goes to the other one as it is; what somebody else sends goes nowhere.
    const Bytes content = cHand::Header(0, { 4, 3, 2, 1 }) + Bytes({ 1, 2, 3 }), packet = cHand::Header(18, number) + content;
    const auto Arrives = [&](const sPlatformAddress &from, const Bytes &what, const sPlatformAddress &to) {
        const std::vector<cServer::sSent> sent = server.Give(from, what);
        CHECK(sent.size() <= 1);
        return sent.size() == 1 && sent[0].to == to && sent[0].packet == what;
    };
    const auto IsLost = [&](const sPlatformAddress &from, const Bytes &what) { return server.Give(from, what).empty(); };
    CHECK(Arrives(away, packet, home) && Arrives(home, packet, away));
    CHECK(IsLost(stranger, packet) && IsLost(moved, packet) && IsLost(away, cHand::Header(18, guestNumber) + content));
    CHECK(IsLost(away, cHand::Header(18, number)) && IsLost(away, cHand::Header(18, number) + Bytes(20)));
    const Bytes largest = packet + Bytes((size_t)PLATFORM_PACKET_SIZE - packet.size());
    CHECK(Arrives(away, largest, home) && IsLost(away, largest + Bytes(1)));

    // The router of the host gives it another port: the relay goes along.
    CHECK(SignIn(server, key, moved, hostNumber, dice) == 0);
    CHECK(Arrives(away, packet, moved) && Arrives(moved, packet, away) && IsLost(home, packet));

    // It stays as long as the guest sends something, not the host.
    for (int i = 0; i < 6; i++) {
        server.Wait(20000);
        CHECK(Arrives(away, packet, moved));
    }
    server.Wait(20000);
    CHECK(Arrives(moved, packet, away));
    server.Wait(11000);
    CHECK(server.server->GetRelayCount() == 0 && IsLost(away, packet) && IsLost(moved, packet));

    // 100 kilobytes per second for each guest, and no more than 100 at once.
    CHECK(SignIn(server, key, home, hostNumber, dice) == 0);
    const auto Flood = [&](cServer &at, const sPlatformAddress &from, const Bytes &with) {
        int bytes = 0;
        for (int i = 0; i < 1000; i++)
            bytes += at.Give(from, with).empty() ? 0 : (int)with.size();
        return bytes;
    };
    const auto Filled = [&](const Bytes &its) { return cHand::Header(18, Bytes(its.begin() + 1, its.end())) + content + Bytes(981); };       // 1000 bytes
    const Bytes again = AskRelay(server, away, key);
    CHECK(again[0] == 0 && again != relay);
    CHECK(Flood(server, away, Filled(again)) == 100000);
    server.now += 100;
    CHECK(Flood(server, home, Filled(again)) == 10000);
    server.now += 5000;
    CHECK(Flood(server, away, Filled(again)) == 100000);

    // All together have a limit as well; and one house has only so many.
    cServer small(150);
    CHECK(SignIn(small, key, home, hostNumber, dice) == 0);
    small.now += 1000;
    const auto Neighbour = [](unsigned int house, unsigned int computer) { return sPlatformAddress{ { 0x20010db8, house, computer, 1 }, 0, 2302 }; };
    const Bytes first = AskRelay(small, Neighbour(60, 1), key), second = AskRelay(small, Neighbour(61, 1), key);
    CHECK(Flood(small, Neighbour(60, 1), Filled(first)) + Flood(small, Neighbour(61, 1), Filled(second)) == 150000);
    for (unsigned int i = 2; i <= 17; i++) {
        small.now += 1000;
        CHECK(AskRelay(small, Neighbour(60, i), key)[0] == (i <= 16 ? 0 : 3));
    }
    CHECK(AskRelay(small, Neighbour(62, 1), key)[0] == 0 && small.server->GetRelayCount() == 18);

    // No room at all, and a server that does without.
    small.now += 1000;
    CHECK(SignIn(small, key, home, hostNumber, dice) == 0);
    std::vector<Bytes> numbers;
    for (unsigned int i = 0; i < (unsigned int)cNetServer::MOST_RELAYS + 1 - 18; i++) {
        const Bytes one = AskRelay(small, Neighbour(100 + i, 1), key);
        CHECK(one[0] == (i < (unsigned int)cNetServer::MOST_RELAYS - 18 ? 0 : 3));
        CHECK(one[0] != 0 || std::find(numbers.begin(), numbers.end(), one) == numbers.end());
        numbers.push_back(one);
    }
    cServer without(0);
    CHECK(SignIn(without, key, home, hostNumber, dice) == 0 && AskRelay(without, away, key)[0] == 3);
}

// More hosts than there is room for.
static void TestFullServer()
{
    cDice dice(72);
    cServer server;
    for (unsigned int i = 0; i <= (unsigned int)cNetServer::MOST_HOSTS; i++) {
        server.now += 10;
        const sPlatformAddress from = { { 0x20010db8, i, 0, 1 }, 0, 2302 };
        CHECK(SignIn(server, cHostKey(dice), from, { 0, 0, 0, 1 }, dice) == (i < (unsigned int)cNetServer::MOST_HOSTS ? 0 : 3));
    }
    CHECK(server.server->GetHostCount() == cNetServer::MOST_HOSTS);
    server.Wait(61000);
    CHECK(server.server->GetHostCount() == 0);
}

static Bytes FromHex(const char *text)
{
    Bytes bytes;
    for (; text[0] != 0; text += 2) {
        unsigned int byte = 0;
        CHECK(sscanf(text, "%2x", &byte) == 1);
        bytes.push_back((unsigned char)byte);
    }
    return bytes;
}

// The values that the Haskell library "cacophony" published for this handshake; others were compared with them as well.
static void TestCipherValues()
{
    const Bytes prologue = FromHex("4a6f686e2047616c74");
    const Bytes hostKey = FromHex("4a3acbfdb163dec651dfa3194dece676d437029c62a408b4c5ea9114246e4893");
    const Bytes hostPublicKey = FromHex("31e0303fd6418d2f8c0e78b91f22e8caed0fbe48656dcf4767e4834f701b8f62");
    const Bytes guestNewKey = FromHex("893e28b9dc6ca8d611ab664754b8ceb7bac5117349a4439a6b0569da977c464a");
    const Bytes hostNewKey = FromHex("bbdb4cdbd309f1a1f2e1456967fe288cadd6f712d65dc7b7793d5e63da6b375b");
    static const struct { const char *content, *sealed; } VALUES[] = {
        { "4c756477696720766f6e204d69736573",
          "ca35def5ae56cec33dc2036731ab14896bc4c75dbb07a61f879f8e3afa4c7944f3041e39b0c8ba56008f2d1183fea6ac83564ead0267b0842ec4c521ed1e1407" },
        { "4d757272617920526f746862617264",
          "95ebc60d2b1fa672c1f46a8aa265ef51bfe38e7ccb39ec5be34069f1448088432281dcc1835131f305dca14525e15e27d1f32294aa835e40fc18be480c1db9" },
        { "462e20412e20486179656b", "357e24e9f28ba22080666f7efacc01b2a0a4e358e742aeeff2aaf5" },
        { "4361726c204d656e676572", "8b23b34ff3169de06a39551e969ca7876cc5122a4acff74bf2ec29" },
        { "4a65616e2d426170746973746520536179", "5c104779b6f36e59fca73ed94b0ae092eae1d76dd109caf5060aaaedba385d7076" },
        { "457567656e2042f6686d20766f6e2042617765726b", "34ae0518d0cd3aa641ed372ea94935ceecd87f8c4b422ce21a33d3f6f5493891e3e915d83f" },
    };
    unsigned char key[NET_KEY_SIZE], buffer[128];
    NetPublicKey(key, hostKey.data());
    CHECK(memcmp(key, hostPublicKey.data(), NET_KEY_SIZE) == 0);

    cNetHandshake guest(true, prologue.data(), (int)prologue.size(), hostPublicKey.data(), guestNewKey.data());
    cNetHandshake host(false, prologue.data(), (int)prologue.size(), hostKey.data(), hostNewKey.data());
    cNetCipher sending[2], receiving[2];        // of the guest, of the host
    int messages = 0;
    for (const auto &value : VALUES) {
        const Bytes content = FromHex(value.content), sealed = FromHex(value.sealed);
        const int size = (int)content.size(), from = messages % 2;
        if (messages < 2) {
            cNetHandshake &writer = from == 0 ? guest : host, &reader = from == 0 ? host : guest;
            CHECK(!reader.Write(buffer, content.data(), size) && !writer.Read(buffer, sealed.data(), (int)sealed.size()) && !writer.IsDone());
            CHECK(writer.Write(buffer, content.data(), size) && (int)sealed.size() == size + NET_HANDSHAKE_SIZE);
            CHECK(memcmp(buffer, sealed.data(), sealed.size()) == 0);
            CHECK(reader.Read(buffer, sealed.data(), (int)sealed.size()) && memcmp(buffer, content.data(), content.size()) == 0);
        } else {
            const uint64_t counter = (uint64_t)(messages / 2 - 1);
            sending[from].Seal(buffer, content.data(), size, 0, 0, counter);
            CHECK((int)sealed.size() == size + NET_TAG_SIZE && memcmp(buffer, sealed.data(), sealed.size()) == 0);
            CHECK(receiving[1 - from].Open(buffer, sealed.data(), (int)sealed.size(), 0, 0, counter) && memcmp(buffer, content.data(), content.size()) == 0);
        }
        if (++messages != 2)
            continue;
        CHECK(guest.IsDone() && host.IsDone());
        CHECK(memcmp(guest.GetHash(), host.GetHash(), NET_HASH_SIZE) == 0 && memcmp(guest.GetHash(),
            FromHex("f87aa4eb6416e5b0d2b6e6f0b7bc41f3c5986a5d32d55c08d67cbd412f3ec2fa04d8e358ab95b3bbfab054a140a98eccf4284bb6309b600981d451ecac484932").data(), NET_HASH_SIZE) == 0);
        guest.GetCiphers(sending[0], receiving[0]);
        host.GetCiphers(sending[1], receiving[1]);
    }
}

// Whatever is changed on the way is noticed.
static void TestCipherChanges()
{
    unsigned char hostKey[NET_KEY_SIZE], publicKey[NET_KEY_SIZE], guestNewKey[NET_KEY_SIZE], hostNewKey[NET_KEY_SIZE];
    for (int i = 0; i < NET_KEY_SIZE; i++) {
        hostKey[i] = (unsigned char)(i + 1);
        guestNewKey[i] = (unsigned char)(i * 3 + 7);
        hostNewKey[i] = (unsigned char)(200 - i);
    }
    NetPublicKey(publicKey, hostKey);
    const unsigned char prologue[1] = { 3 }, content[5] = { 1, 2, 3, 4, 5 }, open[2] = { 8, 9 };
    unsigned char first[5 + NET_HANDSHAKE_SIZE], second[5 + NET_HANDSHAKE_SIZE], sealed[5 + NET_TAG_SIZE], taken[5 + NET_HANDSHAKE_SIZE];

    cNetHandshake guest(true, prologue, 1, publicKey, guestNewKey), host(false, prologue, 1, hostKey, hostNewKey);
    CHECK(guest.Write(first, content, 5) && host.Read(taken, first, sizeof(first)) && host.Write(second, content, 5));
    CHECK(guest.Read(taken, second, sizeof(second)) && memcmp(taken, content, 5) == 0);
    for (int i = 0; i < (int)sizeof(first); i++) {
        first[i] ^= 0x10;
        second[i] ^= 0x10;
        cNetHandshake otherHost(false, prologue, 1, hostKey, hostNewKey), otherGuest(true, prologue, 1, publicKey, guestNewKey);
        CHECK(!otherHost.Read(taken, first, sizeof(first)) && !otherHost.Write(taken, content, 5));
        CHECK(otherGuest.Write(taken, content, 5) && !otherGuest.Read(taken, second, sizeof(second)) && !otherGuest.IsDone());
        first[i] ^= 0x10;
        second[i] ^= 0x10;
    }
    for (int size = 0; size < (int)sizeof(first); size++) {
        cNetHandshake shortened(false, prologue, 1, hostKey, hostNewKey);
        CHECK(!shortened.Read(taken, first, size));
    }
    // Another host, another prologue, and a public key with which every secret is 0.
    const unsigned char otherPrologue[1] = { 4 }, zeros[NET_KEY_SIZE] = {};
    cNetHandshake stranger(false, prologue, 1, hostNewKey, hostKey), otherVersion(false, otherPrologue, 1, hostKey, hostNewKey);
    CHECK(!stranger.Read(taken, first, sizeof(first)) && !otherVersion.Read(taken, first, sizeof(first)));
    cNetHandshake fooled(true, prologue, 1, zeros, guestNewKey), again(false, prologue, 1, hostKey, hostNewKey);
    CHECK(!fooled.Write(taken, content, 5));
    memset(first, 0, NET_KEY_SIZE);
    CHECK(!again.Read(taken, first, sizeof(first)));

    cNetCipher toHost, toGuest, fromGuest, fromHost;
    guest.GetCiphers(toHost, fromHost);
    host.GetCiphers(toGuest, fromGuest);
    const uint64_t counter = 0x123456789abcull;
    toHost.Seal(sealed, content, 5, open, 2, counter);
    CHECK(fromGuest.Open(taken, sealed, sizeof(sealed), open, 2, counter) && memcmp(taken, content, 5) == 0);
    CHECK(!fromGuest.Open(taken, sealed, sizeof(sealed), open, 2, counter + 1) && !fromGuest.Open(taken, sealed, sizeof(sealed), open, 1, counter));
    CHECK(!fromHost.Open(taken, sealed, sizeof(sealed), open, 2, counter) && !fromGuest.Open(taken, sealed, NET_TAG_SIZE - 1, open, 2, counter));
    for (int i = 0; i < (int)sizeof(sealed); i++) {
        sealed[i] ^= 1;
        CHECK(!fromGuest.Open(taken, sealed, sizeof(sealed), open, 2, counter));
        sealed[i] ^= 1;
    }
    toGuest.Seal(sealed, content, 0, open, 2, 0);
    CHECK(fromHost.Open(taken, sealed, NET_TAG_SIZE, open, 2, 0));
}

// "nettest rooms": only those, while they are worked on
int main(int argc, char **argv)
{
    if (argc > 1 && strcmp(argv[1], "rooms") == 0) {
        TestRoom();
        TestRoomRace();
        TestRoomNonsense();
        TestIntroduction();
        puts(failed ? "network: FAILED" : "network: ok");
        return failed;
    }
    TestCipherValues();
    TestCipherChanges();
    TestSessionFormat();
    TestSession();
    TestSilentGuest();
    TestRoom();
    TestRoomRace();
    TestRoomNonsense();
    TestLostCalls();
    TestSteps();
    TestSessionStrays();
    TestSessionNonsense();
    TestFullGame("cable", GoodNetwork);
    TestFullGame("bad", { 25, 10, 5, 150 });
    TestFormat();
    TestSealing();
    TestServer();
    TestPublicGames();
    TestFullServer();
    TestCodeText();
    TestRelay();
    TestIntroduction();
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
