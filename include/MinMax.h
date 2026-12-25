#ifndef LR2_MIN_MAX_H
#define LR2_MIN_MAX_H

// In place of the macros __min and __max of Visual C++. With numbers that are equal or not comparable (NaN) the result is `b`, as
// there; std::min and std::max would give `a`.
template <class T> constexpr T Smaller(T a, T b) { return a < b ? a : b; }
template <class T> constexpr T Larger(T a, T b) { return a > b ? a : b; }

#endif // LR2_MIN_MAX_H
