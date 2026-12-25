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

#endif // LR2_PORTABLEMATHS_H
