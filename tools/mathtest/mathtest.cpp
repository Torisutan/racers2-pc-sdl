/* mathtest.cpp -- calls the game's maths functions alone, with many values, and writes every result to a file.
   Built twice: by Visual C++ 6 from the source of racers2-pc-decomp (the bytes of the original game) and by a current
   compiler from this repository. mathtest.py compares the two files. Has to stay valid for Visual C++ 6. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <float.h>
#include "Maths.h"
#if _MSC_VER < 1300      /* the original: instructions of the FPU, as in the game */
#pragma intrinsic(sin, cos, tan, atan, atan2, acos)
#define Sin sin
#define Cos cos
#define Tan tan
#define Atan atan
#define Atan2 atan2
#define Acos acos
#else
#include "PortableMaths.h"
#endif

float Factorial(int n);
void GetBezierPoint(const Vector *points, int count, float t, Vector &out);
int IntSqrt(int n);
void CalculateDisplacementRatio(float massA, float massB, float &ratioA, float &ratioB);
float ComputeDisplacementAmount(float speed);

static FILE *out;
static unsigned int seed;
static int kind;

static unsigned int Next()
{
    seed ^= seed << 13;
    seed ^= seed >> 17;
    seed ^= seed << 5;
    return seed;
}

static float FromBits(unsigned int bits)
{
    float f;
    memcpy(&f, &bits, 4);
    return f;
}

/* Sign, exponent and mantissa are put together as bits, so both compilers get exactly the same value. */
static float MakeFloat(int low, int high)
{
    unsigned int exponent = 127 + low + Next() % (high - low + 1);
    return FromBits((Next() & 0x807fffff) | (exponent << 23));
}

/* kind 0: sizes met in the game; 1: also very small and large; 2: often 0, 1 or a half, or equal to each other;
   3: any size a float has short of overflow in a product. */
static float F()
{
    static const unsigned int special[8] = { 0, 0x80000000, 0x3f800000, 0xbf800000, 0x3f000000, 0xbf000000, 0x40000000, 0x3f7fffff };
    switch (kind) {
    case 0:  return MakeFloat(-6, 8);
    case 1:  return MakeFloat(-20, 14);
    case 2:  return (Next() & 0x300) ? FromBits(special[Next() & 7]) : MakeFloat(-2, 2);
    default: return MakeFloat(-60, 30);
    }
}

static float Positive(float f) { unsigned int bits; memcpy(&bits, &f, 4); return FromBits(bits & 0x7fffffff); }
static float Unit() { return FromBits(0x3f800000 | (Next() & 0x7fffff)) - 1.0f; }   /* 0 <= f < 1, exact */
static Vector V() { float x = F(); float y = F(); float z = F(); return Vector(x, y, z); }
static Quaternion Q() { Vector v = V(); float w = F(); return Quaternion(v, w); }
static Matrix M() { Matrix m; for (int i = 0; i < 9; i++) m.m[i] = F(); return m; }

/* A rotation as the game has them. The divisions only make inputs, but both compilers must make the same
   ones: whole numbers and a division by a power of two are exact everywhere. */
static Quaternion UnitQ()
{
    int c[4], sum = 0, root = 1, i;
    for (i = 0; i < 4; i++) {
        c[i] = (int)(Next() % 2001) - 1000;
        sum += c[i] * c[i];
    }
    while (root * root < sum)
        root++;
    for (i = 0; i < 4; i++)
        c[i] = c[i] * 16384 / root;
    return Quaternion(Vector(c[0] / 16384.0f, c[1] / 16384.0f, c[2] / 16384.0f), c[3] / 16384.0f);
}

static void W(const void *data, int size) { fwrite(data, 1, size, out); }
static void W(float f) { W(&f, 4); }
static void W(int i) { W(&i, 4); }
static void W(const Vector &v) { W(&v, 12); }
static void W(const Quaternion &q) { W(&q, 16); }
static void W(const Matrix &m) { W(&m, 36); }

/* Only functions with code of their own: an inline one would be compiled into this file, which is not the original code. */
#define TEST(name) static void name()
TEST(Vector_LinearInterpolation) { Vector a = V(), b = V(), r; r.LinearInterpolation(a, b, Unit()); W(r); }
TEST(Vector_Normalise) { Vector a = V(); float l = a.Normalise(); W(l); W(a); }
TEST(Vector_mulMatrix) { Vector a = V(); Matrix m = M(); a *= m; W(a); }
TEST(Vector_TransposedMatMul) { Vector a = V(); Matrix m = M(); a.TransposedMatMul(m); W(a); }
TEST(Quaternion_Normalise) { Quaternion q = Q(); float l = q.Normalise(); W(l); W(q); }
TEST(Quaternion_mul) { Quaternion a = Q(), b = Q(); a *= b; W(a); }
TEST(Quaternion_mulUnit) { Quaternion a = UnitQ(), b = UnitQ(); a *= b; W(a); }
TEST(Quaternion_LinearInterpolatation) { Quaternion a = UnitQ(), b = UnitQ(), r(Vector(0, 0, 0), 1); r.LinearInterpolatation(a, b, Unit()); W(r); }
TEST(Quaternion_fromMatrix) { Matrix m; m = UnitQ(); Quaternion q; q = m; W(q); }
TEST(Quaternion_fromAnyMatrix) { Matrix m = M(); Quaternion q; q = m; W(q); }
TEST(Quaternion_CreateReorientationQuat) { Vector a = V(), b = V(); Quaternion q(Vector(0, 0, 0), 1); q.CreateReorientationQuat(a, b); W(q); }
TEST(Quaternion_CreateLineOfSightOri) { Vector a = V(), b = V(), c = V(); Quaternion q(Vector(0, 0, 0), 1); q.CreateLineOfSightOri(a, b, c, Next() % 3); W(q); }
/* Not here: Quaternion::CreateDirectionOri. The decomp's version is not byte-identical, so Visual C++ 6 is no reference for it. */
TEST(CompressedQuat) { Quaternion q = UnitQ(); cCompressedQuat c; c = q; W(&c, 4); Quaternion r; r = c; W(r); }
TEST(Matrix_fromQuaternion) { Quaternion q = Q(); Matrix m; m = q; W(m); }
TEST(Matrix_GetMatMul) { Matrix a = M(), b = M(), r; r.GetMatMul(a, b); W(r); }
TEST(Matrix_GetMatMulTransposedFirst) { Matrix a = M(), b = M(), r; r.GetMatMulTransposedFirst(a, b); W(r); }
TEST(Matrix_TransposedDiagMatMul) { Matrix a = M(), r; Vector d = V(); r.TransposedDiagMatMul(MatDiag(d.x, d.y, d.z), a); W(r); }
TEST(Matrix_Transpose) { Matrix a = M(), r; r.Transpose(a); W(r); }
TEST(Matrix_RotAnglesToMatrix) { Matrix r; r.RotAnglesToMatrix(V()); W(r); }
TEST(Matrix_Invert) { Matrix a = M(), r; r.Invert(a); W(r); }
TEST(Matrix_CreateSkewSymTransSquared) { Matrix r; r.CreateSkewSymTransSquared(V()); W(r); }
TEST(Matrix_add) { Matrix a = M(), b = M(); a += b; W(a); }
TEST(Matrix_Determinant) { Matrix a = M(); W(a.Determinant()); }
TEST(Matrix_CreateReorientationMatrix) { Vector a = V(), b = V(); Matrix r; r.CreateReorientationMatrix(a, b); W(r); }
TEST(RotVector) { Vector a = V(), b = V(); RotVectorAroundAnAxis(a, b, F(), 1); W(a); }
TEST(RotVectorUnit) { Vector a = V(); Vector b(0, 0, 1); RotVectorAroundAnAxis(a, b, F(), 0); W(a); }
TEST(SineTable) { static float t[1024]; int n = 1 << (Next() % 11); InitSineTable(t, n); W(t[Next() % n]); }
TEST(Power2_) { int n = 1 + Next() % 5000; W(Power2(n)); W(Power2Shift(1 << (Next() % 12))); }
TEST(IntSqrt_) { W(IntSqrt(Next() >> (1 + Next() % 30))); }
TEST(Factorial_) { W(Factorial(Next() % 13)); }
TEST(BezierPoint) { Vector p[8], r; int n = 2 + Next() % 5; for (int i = 0; i < 8; i++) p[i] = V(); GetBezierPoint(p, n, Unit(), r); W(r); }
TEST(DisplacementRatio) { float a = F(), b = F(), x, y; a = Positive(a); b = Positive(b); CalculateDisplacementRatio(a, b, x, y); W(x); W(y); }
TEST(DisplacementAmount) { W(ComputeDisplacementAmount(F())); }

/* The game keeps some of these as double; the FPU then has 64 bits, so only the float is compared. */
static float Angle() { return kind == 2 && (Next() & 1) ? (int)(Next() % 65 - 32) * 0.78539816339744830962f : F(); }
TEST(Sin_) { W((float)Sin(Angle())); }
TEST(Cos_) { W((float)Cos(Angle())); }
TEST(Tan_) { W((float)Tan(Angle())); }
TEST(Atan_) { W((float)Atan(F())); }
/* For y = -0 the library of Visual C++ 6 gives 0 instead of -0. The game subtracts from every result, so the sign is dropped. */
TEST(Atan2_) { float y = F(), x = F(); W((float)Atan2(y, x) + 0.0f); }
TEST(Acos_) { float x = Unit(); if (Next() & 1) x = -x; W((float)Acos(x)); }

#define T(name) { #name, name }
static const struct { const char *name; void (*test)(); } tests[] = {
    T(Vector_LinearInterpolation), T(Vector_Normalise),
    T(Vector_mulMatrix), T(Vector_TransposedMatMul), T(Quaternion_Normalise), T(Quaternion_mul), T(Quaternion_mulUnit),
    T(Quaternion_LinearInterpolatation), T(Quaternion_fromMatrix), T(Quaternion_fromAnyMatrix),
    T(Quaternion_CreateReorientationQuat), T(Quaternion_CreateLineOfSightOri), 
    T(CompressedQuat), T(Matrix_fromQuaternion), T(Matrix_GetMatMul), T(Matrix_GetMatMulTransposedFirst),
    T(Matrix_TransposedDiagMatMul), T(Matrix_Transpose), T(Matrix_RotAnglesToMatrix), T(Matrix_Invert),
    T(Matrix_CreateSkewSymTransSquared), T(Matrix_add), T(Matrix_Determinant), T(Matrix_CreateReorientationMatrix),
    T(RotVector), T(RotVectorUnit), T(SineTable), T(Power2_), T(IntSqrt_), T(Factorial_), T(BezierPoint),
    T(DisplacementRatio), T(DisplacementAmount), T(Sin_), T(Cos_), T(Tan_), T(Atan_), T(Atan2_), T(Acos_)
};

/* mathtest FILE COUNT: COUNT calls of each function for each kind of value. */
int main(int argc, char **argv)
{
    int count = atoi(argv[2]);
    out = fopen(argv[1], "wb");
#if _MSC_VER < 1300   /* the port computes with SSE; the mode would only spoil its runtime library */
    _controlfp(_PC_24, _MCW_PC);   /* as FPUSetLowPrecisionMode does before every frame */
#endif
    for (int t = 0; t < (int)(sizeof(tests) / sizeof(tests[0])); t++) {
        for (kind = 0; kind < 4; kind++) {
            char name[48];
            memset(name, 0, sizeof(name));
            sprintf(name, "%s", tests[t].name);
            int block[2];
            long start = ftell(out);
            block[0] = kind;
            block[1] = 0;
            W(name, 48);
            W(block, 8);
            seed = 0x9e3779b9u + t * 7919 + kind * 104729;
            for (int i = 0; i < count; i++)
                tests[t].test();
            long end = ftell(out);
            block[1] = end - start - 56;
            fseek(out, start, SEEK_SET);
            W(name, 48);
            W(block, 8);
            fseek(out, end, SEEK_SET);
        }
    }
    fclose(out);
    return 0;
}
