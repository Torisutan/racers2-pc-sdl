#ifndef LR2_PRINTF_FORMAT_H
#define LR2_PRINTF_FORMAT_H

// Behind a function that formats like printf: GCC and Clang compare the arguments with the format. The numbers of the format and of
// the first argument for it, counted from 1, in methods from 2.
#if defined(__GNUC__) || defined(__clang__)
#define LR2_PRINTF(text, first) __attribute__((format(printf, text, first)))
#else
#define LR2_PRINTF(text, first)
#endif

#endif // LR2_PRINTF_FORMAT_H
