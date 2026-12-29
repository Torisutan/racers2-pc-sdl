// SunShadows.cpp -- what the sun sees (SunShadows.h). Port only.
#include "SunShadows.h"
#include <algorithm>
#include <float.h>
#include <math.h>
#include <string.h>

// The balls, in units of the game: a car is about three long.
static const float s_radii[cSunShadows::TILES] = { 9.0f, 28.0f, 90.0f, 300.0f };
// So far towards the sun something still throws a shadow at its right depth. What is further away counts as if it were here.
static const float BEHIND = 500.0f;
static const float EDGE_PIXELS = 8.0f;
// A lamp looks at a ball of LAMP_RADIUS, LAMP_AHEAD in front of the camera. It does not see what is nearer than LAMP_NEAR: that is the lamp itself.
static const float LAMP_RADIUS = 30.0f, LAMP_AHEAD = 12.0f, LAMP_NEAR = 2.0f;
static const float WIDEST = 2.0f;           // half of what it sees across at a distance of 1

typedef float tPlace[3];

static float Dot(const tPlace &a, const tPlace &b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }

static void Cross(const tPlace &a, const tPlace &b, tPlace &result)
{
    for (int i = 0; i < 3; i++)
        result[i] = a[(i + 1) % 3] * b[(i + 2) % 3] - a[(i + 2) % 3] * b[(i + 1) % 3];
}

static bool MakeLong1(tPlace &a)
{
    const float size = sqrtf(Dot(a, a));
    if (!(size > 0.0f))
        return false;
    for (float &part : a)
        part /= size;
    return true;
}

void cSunShadows::Begin(int size, int cameras)
{
    m_tiles.clear();
    m_used = m_numLamps = 0;
    m_size = size;
    m_across = cameras > 1 ? 4 : 2;
}

// Where the camera is: the place that `view` moves to 0, 0, 0. Its axes stand upright on each other.
static void FindCamera(const sMatrix4 &view, tPlace &eye, tPlace &forward)
{
    const float (&m)[4][4] = view.m;
    tPlace sizes;
    for (int j = 0; j < 3; j++)
        sizes[j] = m[0][j] * m[0][j] + m[1][j] * m[1][j] + m[2][j] * m[2][j];
    for (int i = 0; i < 3; i++) {
        eye[i] = 0.0f;
        for (int j = 0; j < 3; j++)
            eye[i] -= sizes[j] > 0.0f ? m[3][j] * m[i][j] / sizes[j] : 0.0f;
        forward[i] = m[i][2];
    }
}

int cSunShadows::Add(const sMatrix4 &view, const Vector &direction)
{
    if (m_used + TILES > m_across * m_across)
        return -1;
    tPlace eye, forward, light = { direction.x, direction.y, direction.z }, right, up;
    FindCamera(view, eye, forward);
    if (!MakeLong1(forward) || !MakeLong1(light))
        return -1;
    const tPlace above = { fabsf(light[1]) < 0.9f ? 0.0f : 1.0f, fabsf(light[1]) < 0.9f ? 1.0f : 0.0f, 0.0f };
    Cross(above, light, right);
    MakeLong1(right);
    Cross(light, right, up);
    const int first = (int)m_tiles.size(), size = m_size / m_across;
    for (float radius : s_radii) {
        sShadowTile tile = {};
        tile.away[3] = 1.0f;
        tile.size = (float)size;
        tile.corner[0] = (float)(m_used % m_across * size);
        tile.corner[1] = (float)(m_used / m_across * size);
        tile.edge = 2.0f * EDGE_PIXELS / tile.size;
        tile.pixel = 2.0f * radius / tile.size;
        tile.depth = BEHIND + radius;
        tPlace middle;
        for (int i = 0; i < 3; i++)
            middle[i] = eye[i] + forward[i] * radius * 0.8f;
        // Only by whole pixels, else the edges of all shadows would crawl when the camera moves.
        const float x = floorf(Dot(middle, right) / tile.pixel) * tile.pixel, y = floorf(Dot(middle, up) / tile.pixel) * tile.pixel;
        const float z = Dot(middle, light) - BEHIND;
        for (int i = 0; i < 3; i++) {
            tile.toTile[i][0] = right[i] / radius;
            tile.toTile[i][1] = up[i] / radius;
            tile.toTile[i][2] = light[i] / tile.depth;
        }
        tile.toTile[3][0] = -x / radius;
        tile.toTile[3][1] = -y / radius;
        tile.toTile[3][2] = -z / tile.depth;
        m_tiles.push_back(tile);
        m_used++;
    }
    return first;
}

// Where the lamp looks
static bool FindFocus(const sMatrix4 &view, tPlace &focus)
{
    tPlace eye, forward;
    FindCamera(view, eye, forward);
    if (!MakeLong1(forward))
        return false;
    for (int i = 0; i < 3; i++)
        focus[i] = eye[i] + forward[i] * LAMP_AHEAD;
    return true;
}

float cSunShadows::GetStrength(const sMatrix4 &view, const sLightSettings &lamp)
{
    tPlace focus;
    if (lamp.type == LIGHT_DIRECTIONAL || !(lamp.range > LAMP_NEAR) || !(lamp.attenuation > 0.0f) || !FindFocus(view, focus))
        return 0.0f;
    const tPlace way = { focus[0] - lamp.position.x, focus[1] - lamp.position.y, focus[2] - lamp.position.z };
    const float distance = std::max(sqrtf(Dot(way, way)), 1.0f), far = distance / lamp.range;
    if (far >= 1.0f)
        return 0.0f;
    const float fade = 1.0f - far * far * far * far;           // as Meet in light.glsl
    return std::max(std::max(std::max(lamp.diffuse.r, lamp.diffuse.g), lamp.diffuse.b), 0.0f) * fade * fade / (distance * lamp.attenuation);
}

int cSunShadows::AddLamp(const sMatrix4 &view, const sLightSettings &lamp)
{
    tPlace light, right, up;
    const tPlace from = { lamp.position.x, lamp.position.y, lamp.position.z };
    if (m_numLamps == LAMPS || !(lamp.range > LAMP_NEAR) || !FindFocus(view, light))
        return -1;
    for (int i = 0; i < 3; i++)
        light[i] -= from[i];
    const float squared = Dot(light, light) - LAMP_RADIUS * LAMP_RADIUS;
    if (!MakeLong1(light))
        light[1] = -1.0f;                   // it is just there
    const float wide = squared > 0.0f ? std::min(LAMP_RADIUS / sqrtf(squared), WIDEST) : WIDEST;
    const tPlace above = { fabsf(light[1]) < 0.9f ? 0.0f : 1.0f, fabsf(light[1]) < 0.9f ? 1.0f : 0.0f, 0.0f };
    Cross(above, light, right);
    MakeLong1(right);
    Cross(light, right, up);
    sShadowTile tile = {};
    tile.size = (float)(m_size / LAMPS);
    tile.corner[0] = (float)(m_numLamps++) * tile.size;
    tile.corner[1] = (float)m_size;
    tile.edge = 2.0f * EDGE_PIXELS / tile.size;
    tile.pixel = 2.0f * wide / tile.size;
    tile.depth = lamp.range;
    const float deep = lamp.range / (lamp.range - LAMP_NEAR);
    for (int i = 0; i < 3; i++) {
        tile.toTile[i][0] = right[i] / wide;
        tile.toTile[i][1] = up[i] / wide;
        tile.toTile[i][2] = light[i] * deep;
        tile.away[i] = light[i];
    }
    tile.toTile[3][0] = -Dot(from, right) / wide;
    tile.toTile[3][1] = -Dot(from, up) / wide;
    tile.toTile[3][2] = -(Dot(from, light) + LAMP_NEAR) * deep;
    tile.away[3] = -Dot(from, light);
    m_tiles.push_back(tile);
    return (int)m_tiles.size() - 1;
}

bool cSunShadows::Reaches(const sShadowTile &tile, const float (&middle)[3], float radius)
{
    float there[3];
    for (int i = 0; i < 3; i++)
        there[i] = tile.toTile[0][i] * middle[0] + tile.toTile[1][i] * middle[1] + tile.toTile[2][i] * middle[2] + tile.toTile[3][i];
    const float half = tile.pixel * tile.size * 0.5f;
    if (tile.away[0] != 0.0f || tile.away[1] != 0.0f || tile.away[2] != 0.0f) {
        const float away = tile.away[0] * middle[0] + tile.away[1] * middle[1] + tile.away[2] * middle[2] + tile.away[3];
        const float side = away + radius * sqrtf(1.0f + 1.0f / (half * half));
        return away + radius > 0.0f && away - radius < tile.depth && fabsf(there[0]) <= side && fabsf(there[1]) <= side;
    }
    const float side = 1.0f + radius / half;
    return fabsf(there[0]) <= side && fabsf(there[1]) <= side && there[2] <= 1.0f + radius / tile.depth;
}

float FindBall(const unsigned char *places, size_t stride, size_t count, float (&middle)[3])
{
    float least[3] = { FLT_MAX, FLT_MAX, FLT_MAX }, most[3] = { -FLT_MAX, -FLT_MAX, -FLT_MAX };
    for (size_t i = 0; i < count; i++) {
        tPlace place;
        memcpy(place, places + i * stride, sizeof(place));
        for (int j = 0; j < 3; j++) {
            least[j] = std::min(least[j], place[j]);
            most[j] = std::max(most[j], place[j]);
        }
    }
    if (count == 0)
        return -1.0f;
    float squared = 0.0f;
    for (int j = 0; j < 3; j++) {
        middle[j] = (least[j] + most[j]) * 0.5f;
        squared += (most[j] - least[j]) * (most[j] - least[j]) * 0.25f;
    }
    return sqrtf(squared);
}
