// PortableMaths.cpp -- port: sine, cosine, tangent and their inverses with the same result on every system.
// Compilers must not contract a * b + c into one operation (GCC and Clang: -ffp-contract=off).
#include "PortableMaths.h"
#include <math.h>
#include <stdint.h>

// The FPU takes pi as a number of 66 bits, which shows close to its multiples. Here half of it, in two parts of 33 and 32 bits,
// so that a whole number of up to 20 bits times one of them is exact.
static const double HALF_PI_HIGH = 6746518852.0 / 4294967296.0;                    // 0x1921fb544 / 2^32
static const double HALF_PI_LOW = 2242054355.0 / 4294967296.0 / 8589934592.0;      // 0x85a308d3 / 2^65

// Half of pi with 106 bits, for the inverse functions.
static const double HALF_PI = 1.57079632679489661923;
static const double HALF_PI_REST = 6.12323399573676603587e-17;

static double LR2_SSE SinSeries(double r)        // |r| <= pi / 4
{
    if (r == 0.0)
        return r;                            // keeps the sign
    double r2 = r * r, sum = 0.0;
    for (int n = 19; n >= 3; n -= 2)
        sum = (sum + 1.0) * (-r2 / (n * (n - 1)));
    return r + r * sum;
}

static double LR2_SSE CosSeries(double r)
{
    double r2 = r * r, sum = 0.0;
    for (int n = 20; n >= 2; n -= 2)
        sum = (sum + 1.0) * (-r2 / (n * (n - 1)));
    return 1.0 + sum;
}

// x without its multiples of half pi; `quarter` says how many there were, 0 to 3.
static double LR2_SSE Reduce(double x, int &quarter)
{
    if (!(fabs(x) < 1099511627776.0))        // 2^40: no angle of the game. Not a number stays so.
        x = fmod(x, 4.0 * HALF_PI);
    double n = floor(x / HALF_PI + 0.5);
    double large = floor(n / 1048576.0) * 1048576.0, small = n - large;
    x -= large * HALF_PI_HIGH;
    x -= small * HALF_PI_HIGH;
    x -= large * HALF_PI_LOW;
    x -= small * HALF_PI_LOW;
    double fours = n - 4.0 * floor(n / 4.0);
    quarter = fours >= 0.0 ? (int)fours : 0;
    return x;
}

static double LR2_SSE SinOfQuarter(double r, int quarter)
{
    double value = quarter & 1 ? CosSeries(r) : SinSeries(r);
    return quarter & 2 ? -value : value;
}

double LR2_SSE Sin(double x)
{
    int quarter;
    double r = Reduce(x, quarter);
    return SinOfQuarter(r, quarter);
}

double LR2_SSE Cos(double x)
{
    int quarter;
    double r = Reduce(x, quarter);
    return SinOfQuarter(r, quarter + 1);
}

double LR2_SSE Tan(double x)
{
    int quarter;
    double r = Reduce(x, quarter);
    return SinOfQuarter(r, quarter) / SinOfQuarter(r, quarter + 1);
}

static double LR2_SSE AtanUpTo1(double x)        // 0 <= x <= 1
{
    static const double eighths[9] = {   // atan(i / 8)
        0.0, 0.12435499454676143503, 0.24497866312686415417, 0.35877067027057222040, 0.46364760900080611621,
        0.55859931534356243597, 0.64350110879328438680, 0.71882999962162450542, 0.78539816339744830962
    };
    int i = (int)(x * 8.0 + 0.5);
    double c = i / 8.0;
    double r = (x - c) / (1.0 + x * c);      // |r| <= 1 / 16
    double r2 = r * r, sum = 0.0;
    for (int n = 17; n >= 3; n -= 2)
        sum = -r2 * (1.0 / n + sum);
    return eighths[i] + (r + r * sum);
}

// The angle of a point with x and y >= 0.
static double LR2_SSE Angle(double y, double x)
{
    if (y == 0.0)
        return 0.0;
    if (y == x)                              // also both infinite
        return 0.5 * HALF_PI;
    if (y < x)
        return AtanUpTo1(y / x);
    return HALF_PI - (AtanUpTo1(x / y) - HALF_PI_REST);
}

double LR2_SSE Atan(double x)
{
    if (x != x || x == 0.0)
        return x;
    double angle = Angle(fabs(x), 1.0);
    return x < 0.0 ? -angle : angle;
}

double LR2_SSE Atan2(double y, double x)
{
    if (x != x || y != y)
        return x + y;
    double angle = Angle(fabs(y), fabs(x));
    if (signbit(x))
        angle = 2.0 * HALF_PI - (angle - 2.0 * HALF_PI_REST);
    return signbit(y) ? -angle : angle;
}

float LR2_SSE Acos(float x)
{
    float sum = 1.0f + x, difference = 1.0f - x;
    float product = sum * difference;
    return (float)Atan2((float)sqrt(product), x);
}

static const double LN_2 = 0.693147180559945309417;
static const double LOG10_2 = 0.301029995663981195214;
static const double LOG10_E = 0.434294481903251827651;
static const double LOG2_10 = 3.32192809488736234787;

double LR2_SSE Log10(double x)
{
    int exponent;
    double part = frexp(x, &exponent);              // 0.5 to 1, exact
    if (part < 0.70710678118654752440) {
        part *= 2.0;
        exponent--;
    }
    const double s = (part - 1.0) / (part + 1.0), s2 = s * s;
    double sum = 0.0;                               // of the series of atanh; |s| < 0.172
    for (int n = 25; n >= 1; n -= 2)
        sum = sum * s2 + 1.0 / n;
    return exponent * LOG10_2 + 2.0 * s * sum * LOG10_E;
}

double LR2_SSE Exp10(double x)
{
    const double twos = x * LOG2_10;
    const double whole = floor(twos + 0.5);
    const double r = (twos - whole) * LN_2;         // |r| < 0.35
    double sum = 1.0;
    for (int n = 16; n >= 1; n--)
        sum = 1.0 + sum * r / n;
    return ldexp(sum, (int)whole);
}

int CRand()
{
    static uint32_t state = 1;
    state = state * 214013u + 2531011u;
    return (int)(state >> 16 & 0x7fff);
}
