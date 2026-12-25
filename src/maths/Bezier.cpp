#include "MathsConstants.h"
#include "Maths.h"   // Vector
#include <math.h>   // pow (VC6 _CIpow 0x0051b2a0)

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
        weight *= (float)pow(t, i);
        weight *= (float)pow(1.0f - t, n - i);
        out.x += points[i].x * weight;
        out.y += points[i].y * weight;
        out.z += points[i].z * weight;
    }
}