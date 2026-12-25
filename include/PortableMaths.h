#ifndef LR2_PORTABLEMATHS_H
#define LR2_PORTABLEMATHS_H

// Port. The original has the FPU calculate these. C libraries differ in the last bits from system to system, so the game uses
// its own, made of additions, multiplications, divisions and square roots only: the same result everywhere, and the FPU's once
// rounded to float. fabs, floor, fmod and sqrt are exact in every library.
// 32-bit Windows returns numbers in the FPU, and the compiler goes on calculating there, rounded to 24 bits at every step in the game
// (FPUSetLowPrecisionMode). With LR2_SSE a function returns them where all other calculations take place.
#if defined(_MSC_VER) && defined(_M_IX86)
#define LR2_SSE __vectorcall
#else
#define LR2_SSE
#endif

double LR2_SSE Sin(double x);
double LR2_SSE Cos(double x);
double LR2_SSE Tan(double x);
double LR2_SSE Atan(double x);
double LR2_SSE Atan2(double y, double x);
float  LR2_SSE Acos(float x);       // rounds in between, as Visual C++ 6 does with the FPU at 24 bits
double LR2_SSE Log10(double x);     // for normal numbers above 0
double LR2_SSE Exp10(double x);     // 10 to the power of x, for -300 to 300

// For a float, which every double holds exactly.
inline double LR2_SSE Sin(float x) { return Sin(static_cast<double>(x)); }
inline double LR2_SSE Cos(float x) { return Cos(static_cast<double>(x)); }
inline double LR2_SSE Tan(float x) { return Tan(static_cast<double>(x)); }
inline double LR2_SSE Atan(float x) { return Atan(static_cast<double>(x)); }
inline double LR2_SSE Atan2(float y, float x) { return Atan2(static_cast<double>(y), static_cast<double>(x)); }

// rand() of Visual C++, which the original uses for things that do not matter to a race: 0 to 32767. Only for the main thread.
int CRand();

#endif // LR2_PORTABLEMATHS_H
