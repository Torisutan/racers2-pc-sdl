// Port only: see Splashes.h
#include "Splashes.h"
#include "BaseForceObjects.h"
#include "SubFrame.h"
#include <algorithm>
#include <cmath>

cLiquids  gLiquids;
cSplashes gSplashes;

static const float FAR_AWAY = 1000.0f;
static const float SEEN_FROM = 120.0f;      // a portal further from every wheel draws nothing in, and a waterfall throws nothing up
static const float JUMP = 8.0f;             // further in one step: it was put there
static const float DRIPS = 2.0f;            // for so many seconds after it came out
static const float WET = 6.0f;              // so many seconds after that it still prints wet spots
static const float SMOKES = 6.0f;           // a tyre that slides faster over a road
static const float SLOWEST = 3.0f;          // a wheel below this speed makes no spray

// Many small ones and few large ones, as a part of the wheel's radius.
static float GetSize(float random) { return 0.06f + 0.2f * random * random * random; }
static const float RING_WAY = 1.6f;         // a wheel in a liquid leaves a ring each time it has gone so far
static float GetLength(const Vector &a) { return std::sqrt(a.x * a.x + a.y * a.y + a.z * a.z); }

void cLiquids::AddPiece(const void *owner, int texture, const Vector (&corners)[4])
{
    sPiece piece = { owner, texture, corners[0].x, corners[0].x, corners[0].z, corners[0].z, { corners[0], corners[1], corners[2], corners[3] } };
    for (const Vector &corner : corners) {
        piece.left = std::min(piece.left, corner.x);
        piece.right = std::max(piece.right, corner.x);
        piece.back = std::min(piece.back, corner.z);
        piece.front = std::max(piece.front, corner.z);
    }
    m_pieces.push_back(piece);
}

void cLiquids::AddSheet(const void *owner, int texture, const Vector &middle, const Quaternion &turn, float width, float length)
{
    // Its rows and columns lie along x and z before it is turned.
    const float x = turn.x, y = turn.y, z = turn.z, w = turn.w;
    const Vector across((1.0f - 2.0f * (y * y + z * z)) * width * 0.5f, 2.0f * (x * y + z * w) * width * 0.5f, 2.0f * (x * z - y * w) * width * 0.5f);
    const Vector along(2.0f * (x * z + y * w) * length * 0.5f, 2.0f * (y * z - x * w) * length * 0.5f, (1.0f - 2.0f * (x * x + y * y)) * length * 0.5f);
    const float upwards = 1.0f - 2.0f * (x * x + z * z);
    if (upwards < 0.9f) {                           // it stands, like a portal
        if (std::abs(upwards) < 0.5f)
            m_gates.push_back({ owner, texture, middle, across, along, Vector(2.0f * (x * y - z * w), upwards, 2.0f * (y * z + x * w)), FAR_AWAY, 0.0f });
        return;
    }
    const Vector corners[4] = { Vector(middle.x - across.x - along.x, middle.y - across.y - along.y, middle.z - across.z - along.z),
                                Vector(middle.x + across.x - along.x, middle.y + across.y - along.y, middle.z + across.z - along.z),
                                Vector(middle.x + across.x + along.x, middle.y + across.y + along.y, middle.z + across.z + along.z),
                                Vector(middle.x - across.x + along.x, middle.y - across.y + along.y, middle.z - across.z + along.z) };
    AddPiece(owner, texture, corners);
}

void cLiquids::Remove(const void *owner)
{
    m_pieces.erase(std::remove_if(m_pieces.begin(), m_pieces.end(), [owner](const sPiece &piece) { return piece.owner == owner; }), m_pieces.end());
    m_gates.erase(std::remove_if(m_gates.begin(), m_gates.end(), [owner](const sGate &gate) { return gate.owner == owner; }), m_gates.end());
}

bool cLiquids::Find(const Vector &at, sLiquidPlace &place) const
{
    bool isIn = false;
    for (const sPiece &piece : m_pieces) {
        if (at.x < piece.left || at.x > piece.right || at.z < piece.back || at.z > piece.front)
            continue;
        int sides = 0;
        float weights = 0.0f, height = 0.0f;
        for (int i = 0; i < 4; i++) {
            const Vector &a = piece.corners[i], &b = piece.corners[(i + 1) % 4];
            sides += (b.x - a.x) * (at.z - a.z) - (b.z - a.z) * (at.x - a.x) >= 0.0f ? 1 : -1;
            const float weight = 1.0f / ((a.x - at.x) * (a.x - at.x) + (a.z - at.z) * (a.z - at.z) + 0.01f);
            weights += weight;
            height += a.y * weight;
        }
        height /= weights;
        if (std::abs(sides) == 4 && at.y < height && (!isIn || height < place.height)) {
            place = { height, piece.texture };
            isIn = true;
        }
    }
    return isIn;
}

void cSplashes::SetWanted(bool isWanted)
{
    if (!isWanted && m_isWanted) {
        Reset();
        std::vector<sSplashDrop>().swap(m_drops);
    }
    m_isWanted = isWanted;
}

void cSplashes::Reset()
{
    m_count = 0;
    m_race++;
    m_lastEnd = -1.0f;
    m_wheels.clear();
}

float cSplashes::Random()
{
    m_random = m_random * 1664525u + 1013904223u;
    return (float)(m_random >> 8) * (1.0f / 16777216.0f);
}

void cSplashes::Add(const Vector &from, const Vector &speed, float life, float size, float floor, int texture, eSplash kind, unsigned colour)
{
    if (m_drops.empty())
        m_drops.resize(MAX_DROPS);
    m_drops[m_count++ % MAX_DROPS] = { from, speed, m_now, life, size, floor, texture, kind, colour };
    m_lastEnd = std::max(m_lastEnd, m_now + life);
}

// A crown: a ring that flies up and outwards, and a few in the middle that fly higher.
void cSplashes::Burst(const Vector &at, const Vector &speed, float fall, float radius, int texture)
{
    const float forward = std::sqrt(speed.x * speed.x + speed.z * speed.z), strength = std::min(0.3f * forward + 0.6f * fall, 16.0f);
    const int number = (int)std::min(8.0f + strength * 2.5f, 44.0f);
    Add(at, Vector(0.0f, 0.0f, 0.0f), 1.6f, radius * (3.0f + 0.35f * strength), at.y - 1.0f, texture, SPLASH_RING);
    for (int i = 0; i < number; i++) {
        const float angle = 6.2831853f * ((float)i + Random() * 0.8f) / (float)number, x = std::cos(angle), z = std::sin(angle);
        const float out = strength * (0.25f + 0.25f * Random()), up = strength * (0.45f + 0.5f * Random());
        Add(Vector(at.x + x * radius, at.y, at.z + z * radius), Vector(x * out + speed.x * 0.3f, up, z * out + speed.z * 0.3f), 2.5f, radius * GetSize(Random()), at.y - 0.1f, texture);
    }
}

static float Dot(const Vector &a, const Vector &b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static Vector GetAt(const Vector &from, const Vector &a, float s, const Vector &b, float t, const Vector &c, float u)
{
    return Vector(from.x + a.x * s + b.x * t + c.x * u, from.y + a.y * s + b.y * t + c.y * u, from.z + a.z * s + b.z * t + c.z * u);
}

// Lights are drawn into each portal, more and faster ones as somebody comes near.
void cSplashes::MoveGates()
{
    for (cLiquids::sGate &gate : gLiquids.m_gates) {
        const float near_ = 1.0f - gate.nearest / SEEN_FROM;
        gate.nearest = FAR_AWAY;
        if (near_ <= 0.0f)
            continue;
        for (gate.rest += (4.0f + 30.0f * near_ * near_) * cAtomPhysics::PhysicsDeltaTime; gate.rest >= 1.0f; gate.rest -= 1.0f) {
            const float angle = 6.2831853f * Random(), x = std::cos(angle), y = std::sin(angle), far = (3.0f + 5.0f * Random()) * (Random() < 0.5f ? -1.0f : 1.0f), life = 1.7f - 0.8f * near_;
            const Vector from = GetAt(gate.middle, gate.across, x * 1.1f, gate.up, y * 1.1f, gate.normal, far), to = GetAt(gate.middle, gate.across, x * 0.3f, gate.up, y * 0.3f, gate.normal, 0.0f);
            Add(from, Vector((to.x - from.x) / life, (to.y - from.y) / life, (to.z - from.z) / life), life, 0.1f + 0.16f * Random(), -FAR_AWAY, gate.texture, SPLASH_SPARK);
        }
    }
}

// A wheel has gone from one place to another: if a portal lies between them, light bursts out of it.
void cSplashes::Cross(const Vector &from, const Vector &to, const Vector &speed, float radius)
{
    for (cLiquids::sGate &gate : gLiquids.m_gates) {
        const Vector before(from.x - gate.middle.x, from.y - gate.middle.y, from.z - gate.middle.z), after(to.x - gate.middle.x, to.y - gate.middle.y, to.z - gate.middle.z);
        gate.nearest = std::min(gate.nearest, GetLength(after));
        const float a = Dot(before, gate.normal), b = Dot(after, gate.normal);
        if (a * b > 0.0f || a == b || std::abs(Dot(after, gate.across)) > Dot(gate.across, gate.across) || std::abs(Dot(after, gate.up)) > Dot(gate.up, gate.up))
            continue;
        const Vector at = GetAt(from, Vector(to.x - from.x, to.y - from.y, to.z - from.z), a / (a - b), speed, 0.0f, speed, 0.0f);
        const float strength = std::clamp(GetLength(speed) * 0.4f, 3.0f, 12.0f), width = GetLength(gate.across), height = GetLength(gate.up);
        const Vector right = GetAt(Vector(0.0f, 0.0f, 0.0f), gate.across, 1.0f / std::max(width, 0.01f), gate.up, 0.0f, gate.up, 0.0f), up = GetAt(Vector(0.0f, 0.0f, 0.0f), gate.up, 1.0f / std::max(height, 0.01f), right, 0.0f, right, 0.0f);
        Add(at, gate.normal, 0.9f, radius * 3.0f + strength * 0.5f, -FAR_AWAY, gate.texture, SPLASH_GATE);
        for (int i = 0; i < 24; i++) {
            const float angle = 6.2831853f * ((float)i + Random()) / 24.0f, out = strength * (0.4f + 0.6f * Random()), back = strength * 0.8f * (Random() - 0.5f);
            Add(at, GetAt(Vector(0.0f, 0.0f, 0.0f), right, std::cos(angle) * out, up, std::sin(angle) * out, gate.normal, back), 0.5f + 0.5f * Random(), 0.1f + 0.2f * Random(), -FAR_AWAY, gate.texture, SPLASH_SPARK);
        }
    }
}

void cSplashes::Move(const void *wheel, const Vector &at, const Vector &speed, float radius)
{
    if (!m_isWanted)
        return;
    const float now = (float)gStepNumber * cAtomPhysics::PhysicsDeltaTime;
    m_now = now;
    if (now != m_gatesAt) {
        m_gatesAt = now;
        MoveGates();
    }
    const auto known = m_wheels.find(wheel);
    const Vector bottom(at.x, at.y - radius, at.z);
    sLiquidPlace place = {};
    const bool isIn = gLiquids.Find(bottom, place);
    if (known == m_wheels.end()) {
        m_wheels[wheel] = { isIn, place.texture, place.height, -DRIPS, 0.0f, 0.0f, at };
        return;
    }
    sWheel &it = known->second;
    const bool hasJumped = GetLength(Vector(at.x - it.at.x, at.y - it.at.y, at.z - it.at.z)) > JUMP;
    const bool wasIn = it.isIn;
    if (!hasJumped)
        Cross(it.at, at, speed, radius);
    it.at = at;
    it.isIn = isIn;
    if (isIn) {
        it.texture = place.texture;
        it.height = place.height;
    }
    if (hasJumped) {
        it.left = -DRIPS;
        return;
    }
    const float forward = std::sqrt(speed.x * speed.x + speed.z * speed.z), step = cAtomPhysics::PhysicsDeltaTime;
    if (isIn && !wasIn) {
        Burst(Vector(at.x, place.height, at.z), speed, std::max(-speed.y, 0.0f), radius, place.texture);
        it.rest = it.way = 0.0f;
    } else if (isIn && forward > SLOWEST && place.height < at.y + radius) {     // a wheel that is under it altogether throws nothing up
        const float x = speed.x / forward, z = speed.z / forward;
        it.way += forward * step;
        if (it.way > RING_WAY) {
            it.way = 0.0f;
            Add(Vector(at.x, place.height, at.z), Vector(0.0f, 0.0f, 0.0f), 1.1f, radius * (2.2f + 0.05f * forward), place.height - 1.0f, place.texture, SPLASH_RING);
        }
        for (it.rest += std::min(forward * 2.0f, 70.0f) * step; it.rest >= 1.0f; it.rest -= 1.0f) {
            const float side = Random() < 0.5f ? -1.0f : 1.0f, out = forward * (0.15f + 0.25f * Random()) * side, up = forward * (0.15f + 0.3f * Random()), on = forward * (0.1f + 0.4f * Random());
            Add(Vector(at.x - z * side * radius * 0.5f, place.height, at.z + x * side * radius * 0.5f), Vector(x * on - z * out, up, z * on + x * out), 2.0f, radius * GetSize(Random()),
                place.height - 0.1f, place.texture);
        }
    } else if (!isIn && wasIn) {
        it.left = m_now;
        it.rest = 0.0f;
    } else if (!isIn && m_now - it.left < DRIPS) {
        for (it.rest += 14.0f * (1.0f - (m_now - it.left) / DRIPS) * step; it.rest >= 1.0f; it.rest -= 1.0f)
            Add(Vector(at.x + (Random() - 0.5f) * radius, at.y - radius * 0.5f * Random(), at.z + (Random() - 0.5f) * radius), Vector(speed.x * 0.8f, speed.y * 0.5f, speed.z * 0.8f), 0.7f,
                radius * (0.06f + 0.08f * Random()), at.y - radius * 1.3f, it.texture);
    }
}

// GetChance and GetHills in water.glsl, and GetPuddle in wet.glsl
static float GetChance(int x, int y)
{
    const unsigned a = (unsigned)x;
    unsigned mixed = a * 0x9e3779b1u + ((unsigned)y ^ a >> 15) * 0x85ebca77u;
    mixed = (mixed ^ mixed >> 15) * 0xc2b2ae3du;
    return (float)(mixed >> 8 & 0xffff) / 65535.0f;
}

static float GetHills(float x, float y)
{
    const float left = std::floor(x), top = std::floor(y), u = x - left, v = y - top;
    const float across = u * u * u * (u * (u * 6.0f - 15.0f) + 10.0f), down = v * v * v * (v * (v * 6.0f - 15.0f) + 10.0f);
    const int column = (int)left, row = (int)top;
    const float a = GetChance(column, row), b = GetChance(column + 1, row), c = GetChance(column, row + 1), d = GetChance(column + 1, row + 1);
    return a + (b - a) * across + (c - a) * down + (a - b - c + d) * across * down;
}

static bool IsPuddle(const Vector &at, float normal, float grown)
{
    return normal > 0.96f && GetHills(at.x / 11.0f, at.z / 11.0f) * 0.7f + GetHills(at.z / 3.7f + 7.0f, at.x / 3.7f + 7.0f) * 0.3f > 0.84f - 0.24f * grown;
}

void cSplashes::Dust(const void *wheel, const Vector &at, const Vector &normal, const Vector &speed, float radius, float slip, float dusty, unsigned colour, bool isRoad)
{
    if (isRoad && dusty < 0.1f && slip > SMOKES) {
        dusty = std::min((slip - SMOKES) * 0.1f, 1.0f);
        colour = 0xa8a8acu;
    }
    const auto known = m_isWanted ? m_wheels.find(wheel) : m_wheels.end();
    if (known == m_wheels.end() || known->second.isIn)
        return;
    const float forward = std::sqrt(speed.x * speed.x + speed.z * speed.z), since = m_now - known->second.left;
    if (since < WET && !m_isRaining) {                  // it prints wet spots until it is dry, and wet wheels make no dust
        known->second.way += forward * cAtomPhysics::PhysicsDeltaTime;
        if (known->second.way > radius * 0.5f) {
            known->second.way = 0.0f;
            Add(at, normal, 5.0f * (1.0f - since / WET) + 0.5f, radius * 0.5f, -FAR_AWAY, -1, SPLASH_TRACK);
        }
        if (since < DRIPS)
            return;
    }
    if (m_isRaining) {
        if (forward > SLOWEST && IsPuddle(at, normal.y, m_puddles)) {
            const float x = speed.x / forward, z = speed.z / forward;
            for (known->second.rest += std::min(forward, 30.0f) * cAtomPhysics::PhysicsDeltaTime; known->second.rest >= 1.0f; known->second.rest -= 1.0f) {
                const float out = forward * (0.1f + 0.15f * Random()) * (Random() < 0.5f ? -1.0f : 1.0f), on = forward * (0.1f + 0.3f * Random());
                Add(at, Vector(x * on - z * out, forward * (0.08f + 0.14f * Random()), z * on + x * out), 1.0f, radius * GetSize(Random()) * 0.8f, at.y - 0.1f, -1, SPLASH_DROP, 0xb8c4ccu);
            }
        }
        return;
    }
    if (dusty <= 0.0f)
        return;
    const float much = std::min(dusty, 1.0f) * (std::min(forward * 0.1f, 3.0f) + std::min(slip * 0.6f, 7.0f));
    if (forward < SLOWEST && slip < SLOWEST)
        return;
    for (known->second.rest += much * cAtomPhysics::PhysicsDeltaTime; known->second.rest >= 1.0f; known->second.rest -= 1.0f)
        Add(Vector(at.x + (Random() - 0.5f) * radius, at.y + radius * 0.3f, at.z + (Random() - 0.5f) * radius),
            Vector(speed.x * 0.15f + Random() - 0.5f, 0.6f + Random() * 1.2f, speed.z * 0.15f + Random() - 0.5f), 0.7f + 0.5f * Random(), radius * (1.0f + 0.9f * Random()), at.y - 2.0f, -1, SPLASH_DUST, colour);
}

void cSplashes::RemoveBeam(const void *owner)
{
    m_beams.erase(std::remove_if(m_beams.begin(), m_beams.end(), [owner](const sBeam &beam) { return beam.owner == owner; }), m_beams.end());
}

void cSplashes::Beam(const void *owner, const Vector &start, const Vector &end, float red, float green, float blue, float bright, bool throwsSparks)
{
    if (!m_isWanted) {
        m_beams.clear();
        return;
    }
    auto known = std::find_if(m_beams.begin(), m_beams.end(), [owner](const sBeam &beam) { return beam.owner == owner; });
    if (known == m_beams.end())
        known = m_beams.insert(m_beams.end(), { owner, start, end, red, green, blue, 0.0f, 0.0f });
    known->start = start;
    known->end = end;
    known->bright += (bright - known->bright) * 0.3f;
    if (!throwsSparks || bright <= 0.0f)
        return;
    m_now = (float)gStepNumber * cAtomPhysics::PhysicsDeltaTime;
    const unsigned colour = (unsigned)(red * 255.0f) << 16 | (unsigned)(green * 255.0f) << 8 | (unsigned)(blue * 255.0f);
    for (known->rest += 14.0f * cAtomPhysics::PhysicsDeltaTime; known->rest >= 1.0f; known->rest -= 1.0f) {
        const bool isStart = Random() < 0.3f;
        const float angle = 6.2831853f * Random(), out = 2.0f + 5.0f * Random();
        Add(isStart ? start : end, Vector(std::cos(angle) * out, 2.0f + 6.0f * Random(), std::sin(angle) * out), 0.4f + 0.5f * Random(), 0.05f + 0.05f * Random(), -FAR_AWAY, -1, SPLASH_BOLT, colour);
    }
}

void cSplashes::Land(const Vector &a, const Vector &b, float size, float &rest)
{
    if (!m_isWanted)
        return;
    const auto IsNear = [&a](const auto &wheel) { const Vector &at = wheel.second.at; return GetLength(Vector(at.x - a.x, at.y - a.y, at.z - a.z)) < SEEN_FROM; };
    if (std::none_of(m_wheels.begin(), m_wheels.end(), IsNear))
        return;
    m_now = (float)gStepNumber * cAtomPhysics::PhysicsDeltaTime;
    const Vector along(b.x - a.x, b.y - a.y, b.z - a.z);
    for (rest += std::min(GetLength(along) / std::max(size, 0.1f), 12.0f) * 4.0f * cAtomPhysics::PhysicsDeltaTime; rest >= 1.0f; rest -= 1.0f) {
        const float part = Random();
        const Vector at(a.x + along.x * part, a.y + along.y * part, a.z + along.z * part);
        sLiquidPlace place = {};
        if (!gLiquids.Find(Vector(at.x, at.y - 0.5f, at.z), place) || at.y - place.height > 2.0f)
            continue;
        const float turn = 6.2831853f * Random(), out = 1.0f + 2.0f * Random();
        Add(Vector(at.x, place.height, at.z), Vector(std::cos(turn) * out, 3.0f + 5.0f * Random(), std::sin(turn) * out), 2.0f, size * (0.1f + 0.22f * Random()), place.height - 0.1f, place.texture);
        if (Random() < 0.3f)
            Add(Vector(at.x, place.height, at.z), Vector(0.0f, 0.0f, 0.0f), 1.8f, size * (1.2f + Random()), place.height - 1.0f, place.texture, SPLASH_RING);
    }
}

// Two that come and go in turn are always as strong together.
void cSplashes::Oil(const Vector &at, const Vector &normal, float size)
{
    const int half = std::max((int)(1.0f / cAtomPhysics::PhysicsDeltaTime + 0.5f) / 2, 1);
    if (!m_isWanted || gStepNumber % (unsigned)half != 0)
        return;
    m_now = (float)gStepNumber * cAtomPhysics::PhysicsDeltaTime;
    Add(at, normal, (float)(half * 2) * cAtomPhysics::PhysicsDeltaTime, size, -FAR_AWAY, -1, SPLASH_OIL);
}

void cSplashes::Scrape(const Vector &at, const Vector &speed)
{
    const float fast = GetLength(speed);
    if (!m_isWanted || fast < 8.0f)
        return;
    m_now = (float)gStepNumber * cAtomPhysics::PhysicsDeltaTime;
    for (int i = 0; i < 4; i++)
        Add(at, Vector(speed.x * 0.5f * Random() + (Random() - 0.5f) * 6.0f, 1.0f + 5.0f * Random(), speed.z * 0.5f * Random() + (Random() - 0.5f) * 6.0f), 0.25f + 0.35f * Random(), 0.03f + 0.03f * Random(),
            -FAR_AWAY, -1, SPLASH_BOLT, 0xffb040u);
}
