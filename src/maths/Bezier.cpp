#include "MathsConstants.h"
#include "Maths.h"   // Vector
#include <float.h>
#include <math.h>   // pow (VC6 _CIpow 0x0051b2a0)

// pow as the original computes it: Visual C++ 6 uses the logarithm and power instructions of the FPU, and the game has the
// FPU round every sum to 24 bits, also the two inside pow.
static float DoublePow(double base, int exponent)
{
    if (exponent == 0)
        return 1.0f;
    if (base == 0.0)
        return 0.0f;
    double logarithm = exponent * log2(base);
    double whole = nearbyint(logarithm);
    float fraction = (float)(logarithm - whole);
    return (float)ldexp((float)(expm1(fraction * 0.69314718055994530942) + 1.0), (int)whole);
}

float FpuPow(double base, int exponent)
{
#ifdef _M_IX86
    unsigned before, now;   // main.cpp has the FPU round to float; this needs doubles
    __control87_2(0, 0, &before, 0);
    __control87_2(_PC_53, _MCW_PC, &now, 0);
    float result = DoublePow(base, exponent);
    __control87_2(before, _MCW_PC, &now, 0);
    return result;
#else
    return DoublePow(base, exponent);
#endif
}

// 0x0050d860  Factorial(int)  (Bezier.cpp)
float Factorial(int n)
{
    float product = 1.0f;
    for (int i = 1; i <= n; ++i)
        product *= i;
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
        weight *= FpuPow(t, i);
        weight *= FpuPow(1.0f - t, n - i);
        out.x += points[i].x * weight;
        out.y += points[i].y * weight;
        out.z += points[i].z * weight;
    }
}