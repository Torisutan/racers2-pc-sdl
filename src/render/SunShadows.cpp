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
    m_used = 0;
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

bool cSunShadows::Reaches(const sShadowTile &tile, const float (&middle)[3], float radius)
{
    float there[3];
    for (int i = 0; i < 3; i++)
        there[i] = tile.toTile[0][i] * middle[0] + tile.toTile[1][i] * middle[1] + tile.toTile[2][i] * middle[2] + tile.toTile[3][i];
    const float side = 1.0f + radius * 2.0f / (tile.pixel * tile.size);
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
