#include "MathsConstants.h"
#include "Maths.h"   // Vector
#include "FPUControl.h"
#include <math.h>   // pow (VC6 _CIpow 0x0051b2a0)

// The logarithm to base 2 and 2^x - 1 (for |x| <= 0.5) out of additions, multiplications and divisions only, which give the same
// result everywhere. Those of the C libraries differ in the last bits from system to system.
static const double LN2 = 0.69314718055994530942;

static double Log2(double x)
{
    int exponent;
    double m = frexp(x, &exponent);
    if (m < 0.70710678118654752440) {
        m *= 2.0;
        exponent--;
    }
    double s = (m - 1.0) / (m + 1.0);   // |s| < 0.172
    double s2 = s * s;
    double sum = 0.0;
    for (int n = 23; n >= 1; n -= 2)
        sum = sum * s2 + 1.0 / n;
    return exponent + 2.0 * s * sum / LN2;
}

static double Exp2Minus1(double x)
{
    x *= LN2;
    double sum = 1.0;
    for (int n = 15; n >= 2; n--)
        sum = 1.0 + sum * x / n;
    return sum * x;
}

// pow as the original computes it: Visual C++ 6 uses the logarithm and power instructions of the FPU, and the game has the
// FPU round every sum to 24 bits, also the two inside pow.
float FpuPow(double base, int exponent)
{
    cDoublePrecision precision;
    if (exponent == 0)
        return 1.0f;
    if (base == 0.0)
        return 0.0f;
    double logarithm = exponent * Log2(base);
    double whole = nearbyint(logarithm);
    float fraction = (float)(logarithm - whole);
    return (float)ldexp((float)(Exp2Minus1((double)fraction) + 1.0), (int)whole);
}

// 0x0050d860  Factorial(int)  (Bezier.cpp)
float Factorial(int n)
{
    float product = 1.0f;
    for (int i = 1; i <= n; ++i)
        product *= (float)i;
    return product;
}

// 0x0050d890  GetBezierPoint(const Vector*,int,float,Vector&)  (Bezier.cpp; PS2 0x00370480; LR2.MAP
// GetBezierPoint__FPC6VectorifR6Vector) -- the point at t on the Bezier curve over `count` control points:
// the sum of each point weighted by its Bernstein polynomial n!/(i!(n-i)!) * t^i * (1-t)^(n-i).
void GetBezierPoint(const Vector *points, int count, float t, Vector &out)
{
    int n = count - 1;
    out = Vector(0.0f, 0.0f, 0.0f);
    for (int i = 0; i < n + 1; i++) {
        float weight = Factorial(n);
        weight /= Factorial(i);
        weight /= Factorial(n - i);
        weight *= FpuPow((double)t, i);
        weight *= FpuPow((double)(1.0f - t), n - i);
        out.x += points[i].x * weight;
        out.y += points[i].y * weight;
        out.z += points[i].z * weight;
    }
}