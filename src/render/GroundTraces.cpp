// Port only: see GroundTraces.h
#include "GroundTraces.h"
#include <algorithm>
#include <cmath>

cGroundTraces gGroundTraces;

// A straight way is one long piece, a bend is many short ones.
static const float SHORTEST = 0.5f, LONGEST = 6.0f, MOST_OFF = 0.2f, JUMP = 8.0f, OTHER_SLIP = 2.0f;

static float GetLength(const Vector &a) { return std::sqrt(a.x * a.x + a.y * a.y + a.z * a.z); }
static Vector GetWay(const Vector &from, const Vector &to) { return Vector(to.x - from.x, to.y - from.y, to.z - from.z); }

void cGroundTraces::SetWanted(bool isWanted)
{
    if (!isWanted && m_isWanted) {
        Reset();
        std::vector<sTrace>().swap(m_pieces);
    }
    m_isWanted = isWanted;
}

void cGroundTraces::Reset()
{
    m_count = 0;
    m_race++;
    m_wheels.clear();
}

void cGroundTraces::Close(sWheel &wheel)
{
    if (!wheel.hasWay)
        return;
    if (m_pieces.empty())
        m_pieces.resize(MAX_PIECES);
    m_pieces[m_count++ % MAX_PIECES] = wheel.open;
    wheel.open.start += GetLength(GetWay(wheel.open.from, wheel.open.to));
    wheel.open.from = wheel.open.to;
    wheel.open.isJoined = true;
    wheel.hasWay = false;
}

void cGroundTraces::Roll(const void *wheel, const Vector &at, float width, float slip)
{
    if (!m_isWanted)
        return;
    const auto known = m_wheels.find(wheel);
    if (known == m_wheels.end() || GetLength(GetWay(known->second.open.to, at)) > JUMP) {
        Lift(wheel);
        m_wheels[wheel] = { { at, at, width, 0.0f, slip, false }, Vector(0.0f, 0.0f, 0.0f), false };
        return;
    }
    sWheel &it = known->second;
    sTrace &open = it.open;
    if (it.hasWay) {
        const Vector all = GetWay(open.from, at);
        const float along = all.x * it.way.x + all.y * it.way.y + all.z * it.way.z, length = GetLength(all);
        const float off = std::sqrt(std::max(length * length - along * along, 0.0f));
        if (along < 0.0f || off > MOST_OFF || length > LONGEST || std::fabs(slip - open.slip) > OTHER_SLIP) {
            Close(it);
            open.slip = slip;
        }
    }
    const Vector way = GetWay(open.from, at);
    const float length = GetLength(way);
    if (!it.hasWay && length < SHORTEST)            // standing, or as good as
        return;
    if (!it.hasWay) {
        it.way = Vector(way.x / length, way.y / length, way.z / length);
        it.hasWay = true;
    }
    open.to = at;
    open.width = width;
    open.slip = std::max(open.slip, slip);
}

void cGroundTraces::Lift(const void *wheel)
{
    const auto known = m_wheels.find(wheel);
    if (known == m_wheels.end())
        return;
    Close(known->second);
    m_wheels.erase(known);
}

void cGroundTraces::GetOpen(std::vector<sTrace> &pieces) const
{
    pieces.clear();
    for (const auto &wheel : m_wheels)
        if (wheel.second.hasWay)
            pieces.push_back(wheel.second.open);
}
