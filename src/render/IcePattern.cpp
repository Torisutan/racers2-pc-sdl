// The cracks and bubbles inside the ice, see IcePattern.h.
#include "IcePattern.h"
#include "PlatformThread.h"
#include <algorithm>
#include <cmath>
#include <cstdint>

// Between 0 and 1, always the same for the same numbers
static float Chance(int x, int y, unsigned int seed)
{
    uint32_t n = (uint32_t)x * 0x8da6b343u ^ (uint32_t)y * 0xd8163841u ^ seed * 0xcb1ab31fu;
    n = (n ^ (n >> 15)) * 0x2c1b3c6du;
    n = (n ^ (n >> 12)) * 0x297a2d39u;
    return (float)((n ^ (n >> 15)) >> 8) / 16777216.0f;
}

static int Wrap(int n, int size) { return ((n % size) + size) % size; }

// Soft hills, `cells` of them each way. x and y from 0 to 1, where it repeats
static float Hills(float x, float y, int cells, unsigned int seed)
{
    x *= (float)cells;
    y *= (float)cells;
    const int left = (int)floorf(x), top = (int)floorf(y);
    float u = x - (float)left, v = y - (float)top;
    u = u * u * (3.0f - 2.0f * u);
    v = v * v * (3.0f - 2.0f * v);
    const auto corner = [&](int i, int j) { return Chance(Wrap(left + i, cells), Wrap(top + j, cells), seed); };
    return (corner(0, 0) * (1.0f - u) + corner(1, 0) * u) * (1.0f - v) + (corner(0, 1) * (1.0f - u) + corner(1, 1) * u) * v;
}

// Cracks run where two of the scattered points are equally far away. Not all of them are there. `cells` points each way
static float Cracks(float x, float y, int cells, float missing, unsigned int seed)
{
    x *= (float)cells;
    y *= (float)cells;
    const int left = (int)floorf(x), top = (int)floorf(y);
    struct sPoint { float x, y, away; int number; } points[25], nearest = { 0.0f, 0.0f, 1.0e9f, 0 };
    int count = 0;
    for (int j = -2; j <= 2; j++)
        for (int i = -2; i <= 2; i++) {
            const int column = Wrap(left + i, cells), row = Wrap(top + j, cells);
            sPoint &point = points[count++];
            point.x = (float)(left + i) + Chance(column, row, seed) - x;
            point.y = (float)(top + j) + Chance(column, row, seed + 1) - y;
            point.away = point.x * point.x + point.y * point.y;
            point.number = row * cells + column;
            if (point.away < nearest.away)
                nearest = point;
        }
    float most = 0.0f;
    const float pixels = (float)cIcePattern::SIZE / (float)cells;
    for (const sPoint &point : points) {
        const float right = point.x - nearest.x, down = point.y - nearest.y, apart = sqrtf(right * right + down * down);
        if (apart < 1.0e-4f)
            continue;
        const float strength = Chance(std::min(point.number, nearest.number), std::max(point.number, nearest.number), seed + 2);
        if (strength < missing)
            continue;
        const float away = ((point.x + nearest.x) * right + (point.y + nearest.y) * down) * 0.5f / apart * pixels;
        const float line = 0.8f * expf(-away * away / 1.6f) + 0.2f * expf(-away / 5.0f);
        most = std::max(most, line * (0.35f + 0.65f * (strength - missing) / (1.0f - missing)));
    }
    return most;
}

// Small balls in groups, brighter at their edge
static float Bubbles(float x, float y, unsigned int seed)
{
    const int CELLS = 30;
    const float group = Hills(x, y, 5, seed + 3);
    x *= (float)CELLS;
    y *= (float)CELLS;
    const int left = (int)floorf(x), top = (int)floorf(y);
    float most = 0.0f;
    for (int j = -1; j <= 1; j++)
        for (int i = -1; i <= 1; i++) {
            const int column = Wrap(left + i, CELLS), row = Wrap(top + j, CELLS);
            const float size = Chance(column, row, seed + 2);
            if (size > group * group * 1.2f)
                continue;
            const float right = (float)(left + i) + Chance(column, row, seed) - x, down = (float)(top + j) + Chance(column, row, seed + 1) - y;
            const float radius = 0.08f + 0.17f * Chance(column, row, seed + 4), away = sqrtf(right * right + down * down) / radius;
            if (away < 1.0f)
                most = std::max(most, (0.35f + 0.65f * away * away) * std::min((1.0f - away) * 5.0f, 1.0f));
        }
    return most;
}

static unsigned char ToByte(float light)
{
    light = std::min(std::max(light, 0.0f), 1.0f);
    const float seen = light <= 0.0031308f ? light * 12.92f : 1.055f * powf(light, 1.0f / 2.4f) - 0.055f;
    return (unsigned char)(seen * 255.0f + 0.5f);
}

cSystemVector<cSystemVector<unsigned char>> cIcePattern::Make()
{
    cSystemVector<float> light((size_t)SIZE * SIZE * 3);
    for (int row = 0; row < SIZE; row++)
        for (int column = 0; column < SIZE; column++) {
            const float x = ((float)column + 0.5f) / (float)SIZE, y = ((float)row + 0.5f) / (float)SIZE;
            // No crack is straight.
            const float bentX = x + (Hills(x, y, 9, 11) - 0.5f) * 0.035f + (Hills(x, y, 40, 12) - 0.5f) * 0.006f;
            const float bentY = y + (Hills(x, y, 9, 13) - 0.5f) * 0.035f + (Hills(x, y, 40, 14) - 0.5f) * 0.006f;
            const float fine = std::max(Hills(x, y, 4, 15) * 1.8f - 0.7f, 0.0f);
            float *const to = &light[((size_t)row * SIZE + (size_t)column) * 3];
            to[0] = std::max(Cracks(bentX, bentY, 5, 0.35f, 21), Cracks(bentX, bentY, 14, 0.5f, 31) * std::min(fine, 1.0f) * 0.7f);
            to[1] = Bubbles(x, y, 41);
            to[2] = Hills(x, y, 4, 51) * 0.5f + Hills(x, y, 9, 52) * 0.3f + Hills(x, y, 21, 53) * 0.2f;
        }
    cSystemVector<cSystemVector<unsigned char>> levels;
    for (int size = SIZE; size > 0; size /= 2) {
        cSystemVector<unsigned char> bytes((size_t)size * (size_t)size * 4, 255);
        for (size_t i = 0; i < (size_t)size * (size_t)size; i++)
            for (size_t k = 0; k < 3; k++)
                bytes[i * 4 + k] = ToByte(light[i * 3 + k]);
        levels.push_back(bytes);
        const size_t half = (size_t)size / 2, whole = (size_t)size;
        for (size_t row = 0; row < half; row++)             // each is only written when it has been read
            for (size_t column = 0; column < half; column++)
                for (size_t k = 0; k < 3; k++) {
                    const size_t from = (row * 2 * whole + column * 2) * 3 + k;
                    light[(row * half + column) * 3 + k] = (light[from] + light[from + 3] + light[from + whole * 3] + light[from + whole * 3 + 3]) * 0.25f;
                }
    }
    return levels;
}

void cIcePattern::Start()
{
    if (m_levels.empty() && m_thread == 0)
        m_thread = PlatformStartThread(Thread, this, "Ice", PRIORITY_NORMAL);
}

void cIcePattern::Stop()
{
    PlatformJoinThread(m_thread);
    m_thread = 0;
}

const cSystemVector<cSystemVector<unsigned char>> &cIcePattern::Get()
{
    Stop();
    if (m_levels.empty())
        m_levels = Make();
    return m_levels;
}
