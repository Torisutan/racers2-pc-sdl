// cSound.cpp -- globals of this compiland.

#ifndef LR2_CSOUND_H
#define LR2_CSOUND_H

// Registration pointer(s) the link pass calls GetVersionNum (vtable slot 2) through. NAMES ATTESTED:
// LR2.MAP .sdata of this compiland; the PC slot holds the registration object whose ctor registers
// the class named in the comment.
struct cClassRegistration;
extern cClassRegistration *pRegisterSound;   // 0x0054b9cc  (cSound.cpp, "Sound")

#endif // LR2_CSOUND_H
