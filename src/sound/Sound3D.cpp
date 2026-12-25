// Sound3D.cpp -- see Sound3D.h. Port only.
#include "Sound3D.h"
#include "PortableMaths.h"
#include <math.h>

static double LR2_SSE Dot(const Vector &a, const Vector &b)
{
    return (double)a.x * (double)b.x + (double)a.y * (double)b.y + (double)a.z * (double)b.z;
}

static Vector Difference(const Vector &a, const Vector &b)
{
    Vector result;
    result.x = a.x - b.x;
    result.y = a.y - b.y;
    result.z = a.z - b.z;
    return result;
}

// A share of the energy in hundredths of a decibel
static double LR2_SSE ToVolume(double share)
{
    return share > 1e-10 ? 1000.0 * Log10(share) : -10000.0;
}

sHeardSound HearSound(const sSoundPlace &sound, const sSoundListener3D &listener, float minDistance, float maxDistance)
{
    const Vector way = Difference(sound.position, listener.position);
    const double distance = sqrt(Dot(way, way));
    sHeardSound  heard;

    // Distance
    const double full = minDistance > 0.0f ? (double)minDistance : 1.0;
    const double limited = maxDistance > 0.0f && distance > (double)maxDistance ? (double)maxDistance : distance;
    const double fall = limited > full ? 2000.0 * Log10(limited / full) : 0.0;

    // Direction. Both ears together always get a third of the energy (-4.8 dB). Its split follows the tangent of half the angle from straight
    // ahead: 0 = even, 1 = all on one side. Height does not matter, nor whether the sound is in front or behind. Nearer than 2.5 units to
    // the listener it moves to the middle.
    Vector right;               // up x front
    right.x = listener.up.y * listener.front.z - listener.up.z * listener.front.y;
    right.y = listener.up.z * listener.front.x - listener.up.x * listener.front.z;
    right.z = listener.up.x * listener.front.y - listener.up.y * listener.front.x;
    const double side = Dot(way, right), ahead = Dot(way, listener.front);
    const double level = sqrt(side * side + ahead * ahead);
    double turn = level > 0.0 ? fabs(side) / (level + fabs(ahead)) : 0.0;
    if (level < 2.5)
        turn *= level / 2.5;
    if (turn > 1.0)
        turn = 1.0;
    const double nearEar = -480.0 + ToVolume((1.0 + turn) / 2.0);
    const double farEar = -480.0 + ToVolume((1.0 - turn) / 2.0);
    heard.volume = (int)floor(nearEar - fall + 0.5);
    heard.pan = (int)(nearEar - farEar + 0.5);
    if (side < 0.0)
        heard.pan = -heard.pan;

    // Doppler effect. Only the speed towards each other counts, for DirectSound both ways the same.
    double approach = 0.0;
    if (distance > 0.0)
        approach = Dot(way, Difference(listener.velocity, sound.velocity)) / distance * 0.75 / 360.0;
    approach = approach > 0.5 ? 0.5 : approach < -0.5 ? -0.5 : approach;
    heard.pitch = (int)(65536.0 / (1.0 - approach) + 0.5);
    return heard;
}
