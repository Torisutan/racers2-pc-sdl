#ifndef LR2_LAYOUTCHECK_H
#define LR2_LAYOUTCHECK_H

// Compile-time size and offset checks of this reconstruction (not in the original source). VC6 orders some equal-cost loads by
// a running symbol number, and any declaration of ours moves it. So the checks are empty in the builds compared with retail;
// tools/header_checks.py compiles every file once more with LR2_LAYOUT_CHECKS, as a step of the gate.
#ifdef LR2_LAYOUT_CHECKS
#include <stddef.h>   // offsetof
#define LR2_CHECK(cond) extern char lr2_check[(cond) ? 1 : -1]
#else
#define LR2_CHECK(cond)
#endif

#endif // LR2_LAYOUTCHECK_H
