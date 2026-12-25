#ifndef LR2_PORTABLEMATHS_H
#define LR2_PORTABLEMATHS_H

// Port. The original has the FPU calculate these. C libraries differ in the last bits from system to system, so the game uses
// its own, made of additions, multiplications, divisions and square roots only: the same result everywhere, and the FPU's once
// rounded to float. fabs, floor, fmod and sqrt are exact in every library.
double Sin(double x);
double Cos(double x);
double Tan(double x);
double Atan(double x);
double Atan2(double y, double x);
float  Acos(float x);       // rounds in between, as Visual C++ 6 does with the FPU at 24 bits
double Log10(double x);     // for normal numbers above 0
double Exp10(double x);     // 10 to the power of x, for -300 to 300

// For a float, which every double holds exactly.
inline double Sin(float x) { return Sin(static_cast<double>(x)); }
inline double Cos(float x) { return Cos(static_cast<double>(x)); }
inline double Tan(float x) { return Tan(static_cast<double>(x)); }
inline double Atan(float x) { return Atan(static_cast<double>(x)); }
inline double Atan2(float y, float x) { return Atan2(static_cast<double>(y), static_cast<double>(x)); }

// rand() of Visual C++, which the original uses for things that do not matter to a race: 0 to 32767. Only for the main thread.
int CRand();

#endif // LR2_PORTABLEMATHS_H
