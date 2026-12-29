// SkyLight.cpp -- the light of the sky (SkyLight.h). Port only.
#include "SkyLight.h"
#include <algorithm>
#include <math.h>

static const float PI = 3.14159265f;
static const float GROUND = 0.35f;          // so much of the light it gets the ground gives back
static const float COLOURED = 0.5f;         // How much of the sky's own colour the light has. The colours of the lights of 2001 already say some of it
static const float LOW = 0.2f;              // the sine of the angle up to which the sky counts as horizon
static const float HAZE = 1.0f / 1300.0f;
static const int PARTS = 12;                // each side of a triangle is cut into

struct sLinear {
    float values[256];
    sLinear() : values()
    {
        for (int i = 0; i < 256; i++) {
            const float value = (float)i / 255.0f;
            values[i] = value <= 0.04045f ? value / 12.92f : powf((value + 0.055f) / 1.055f, 2.4f);
        }
    }
};
static float ToLinear(unsigned char seen)
{
    static const sLinear linear;
    return linear.values[seen];
}

static float GetBrightness(const float (&light)[3]) { return light[0] * 0.2126f + light[1] * 0.7152f + light[2] * 0.0722f; }

void cSkyLight::Begin()
{
    for (float (&row)[3] : m_light)
        for (float &value : row)
            value = 0.0f;
    for (float &value : m_horizon)
        value = 0.0f;
    m_size = 0.0f;
}

void cSkyLight::AddTriangle(const float (&places)[3][3], const float (&uv)[3][2], const unsigned char *pixels)
{
    float a[3], b[3], across[3];
    for (int i = 0; i < 3; i++) {
        a[i] = places[1][i] - places[0][i];
        b[i] = places[2][i] - places[0][i];
    }
    for (int i = 0; i < 3; i++)             // as long as twice the triangle is large
        across[i] = (a[(i + 1) % 3] * b[(i + 2) % 3] - a[(i + 2) % 3] * b[(i + 1) % 3]) / (float)(2 * PARTS * PARTS);
    for (int row = 0; row < PARTS; row++)
        for (int part = 0; part < 2 * (PARTS - row) - 1; part++) {
            // The middle of a small triangle. Every second one stands on its head.
            const float third = part & 1 ? 2.0f / 3.0f : 1.0f / 3.0f;
            const float s = ((float)(part / 2) + third) / (float)PARTS, t = ((float)row + third) / (float)PARTS;
            float way[3], squared = 0.0f, facing = 0.0f;
            for (int i = 0; i < 3; i++) {
                way[i] = places[0][i] + a[i] * s + b[i] * t;
                squared += way[i] * way[i];
                facing += way[i] * across[i];
            }
            if (!(squared > 0.0f) || !(way[1] > 0.0f))
                continue;
            const float distance = sqrtf(squared), size = fabsf(facing) / (squared * distance);
            const float u = uv[0][0] + (uv[1][0] - uv[0][0]) * s + (uv[2][0] - uv[0][0]) * t;
            const float v = uv[0][1] + (uv[1][1] - uv[0][1]) * s + (uv[2][1] - uv[0][1]) * t;
            const int x = (int)(std::min(std::max(u, 0.0f), 0.999f) * (float)SMALL), y = (int)(std::min(std::max(v, 0.0f), 0.999f) * (float)SMALL);
            const unsigned char *const pixel = pixels + (y * SMALL + x) * 4;
            const float low = way[1] < LOW * distance ? size : 0.0f;
            m_size += size;
            m_horizon[3] += low;
            for (int colour = 0; colour < 3; colour++) {
                const float light = ToLinear(pixel[colour]) * size;
                m_light[0][colour] += light;
                m_horizon[colour] += ToLinear(pixel[colour]) * low;
                for (int i = 0; i < 3; i++)
                    m_light[i + 1][colour] += light * way[i] / distance;
            }
        }
}

sSkyLight cSkyLight::Nothing()
{
    return { { { 1.0f, 1.0f, 1.0f }, { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f } }, { 0.0f, 0.0f, 0.0f }, 0.0f };
}

sSkyLight cSkyLight::Finish() const
{
    if (m_size < 1.5f * PI)
        return Nothing();
    sSkyLight sky;
    for (int colour = 0; colour < 3; colour++) {
        const float ground = m_light[0][colour] / m_size * GROUND;
        // The first two steps of spherical harmonics: the average over all directions, and two times that of the light times where it comes from.
        sky.way[0][colour] = 0.5f * (m_light[0][colour] / m_size + ground);
        for (int i = 1; i < 4; i++)
            sky.way[i][colour] = m_light[i][colour] / m_size - (i == 2 ? 0.5f * ground : 0.0f);
    }
    const float all = GetBrightness(sky.way[0]);
    if (!(all > 0.0001f))
        return Nothing();
    float grey[4];
    for (int i = 0; i < 4; i++)
        grey[i] = GetBrightness(sky.way[i]) / all;
    for (int i = 0; i < 4; i++)
        for (float &value : sky.way[i])
            value = grey[i] + (value / all - grey[i]) * COLOURED;
    const bool known = m_horizon[3] > 0.0f;
    for (int colour = 0; colour < 3; colour++)
        sky.horizon[colour] = known ? m_horizon[colour] / m_horizon[3] : 0.0f;
    sky.haze = known ? HAZE : 0.0f;
    return sky;
}
