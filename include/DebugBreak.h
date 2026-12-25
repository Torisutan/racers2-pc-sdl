#ifndef LR2_DEBUGBREAK_H
#define LR2_DEBUGBREAK_H

// Stops in the debugger after a failed check. Retail has the bare instruction, no call. [inferred name]
// Owner-approved inline asm (tools/user_rulings.py, int3-break-helper) for five functions only:
// 0x004f2110, 0x004f2270, 0x004f2450, 0x004f2740, 0x004f2ec0.
inline void DebugBreakpoint()
{
    __asm
    {
        int   3
    }
}

#endif // LR2_DEBUGBREAK_H
