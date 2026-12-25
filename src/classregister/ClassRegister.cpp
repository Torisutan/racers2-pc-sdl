// ClassRegister.cpp -- cClassRegistration, the common base ctor of every cRegisterX factory object.
// PS2 oracle owner ClassRegister.cpp (LR2.MAP). Backend base. Fresh TU opened 2026-09-02.
//
// WHY THIS WAS UNROWED FOR SO LONG, because the mechanism generalises: the address 0x004bd200 is named
// in include/ClassRegistration.h and mentioned in SIXTY-SEVEN ledger notes -- and had no row. A header
// naming an address makes it look handled while remaining invisible to worklist.py, to coverage counts
// and to every audit that joins on ps2_name. See docs/ai/kickoff-header-declared-unrowed.md, which lists
// 199 more of these.

#include "ClassRegistration.h"   // cClassRegistration (m_vt @+0, m_name @+4)
#include "String24.h"            // String24 + its two ctors (0x004a2170 / 0x004a2130, both rowed)
#include "LoadWorld.h"           // cClassRegister + g_classRegister @0x0067a1cc
#include "MathsConstants.h"
#include <string.h>              // _stricmp

inline void *operator new(unsigned int, void *p) { return p; }   // placement new

cClassRegister g_classRegister;   // 0x0067a1cc

cClassRegistration *cClassRegister::pClassRegs[80];
unsigned int cClassRegister::NumClasses;

// cClassRegister::Register(cClassRegistration *)  (OG 0x004bd0d0, 0x72 bytes) -- insert in name order.
void cClassRegister::Register(cClassRegistration *reg)
{
    unsigned int i;
    for (i = 0; i < NumClasses; i++) {
        if (_stricmp(reg->GetName(), pClassRegs[i]->GetName()) < 0)
            break;
    }
    for (unsigned int j = NumClasses; j > i; j--)
        pClassRegs[j] = pClassRegs[j - 1];
    pClassRegs[i] = reg;
    NumClasses++;
}

// cClassRegister::GetClassRegistration(const String24 &)  (OG 0x004bd150, 0x55 bytes) -- binary search by name.
cClassRegistration *cClassRegister::GetClassRegistration(const String24 &name)
{
    unsigned int low = 0;
    unsigned int high = NumClasses - 1;
    do {
        unsigned int middle = (low + high) / 2;
        int order = _stricmp(name.d, pClassRegs[middle]->GetName());
        if (order < 0)
            high = middle - 1;
        else if (order != 0)
            low = middle + 1;
        else
            return pClassRegs[middle];
    } while (low <= high);
    return 0;
}

// The base vtable this ctor installs; every derived cRegisterX ctor overwrites it immediately after.

// THE INSERT CALLEE IS ORACLE-NAMED, AND I NEARLY INVENTED A NAME FOR IT. 0x004bd0d0 was first
// written as `Fn4bd0d0`, justified by "LR2.MAP gives cClassRegister only ObjectFactory, so PS2 must
// have inlined the insert". A bank-script assertion checking that claim returned THREE methods --
// Register, GetClassRegistration and ObjectFactory -- and
// Register__14cClassRegisterFP18cClassRegistration takes exactly this callee's parameter type. It
// has no address because it sits in the map's ADDRESS-LESS symbol list, the entry class that names
// PC functions the PS2 inlined; grepping the addressed table alone finds nothing and reads like
// proof of absence. Write the search as an assertion and run it.
//
// cClassRegistration::cClassRegistration(char*)  (OG 0x004bd200, 0x45; PS2 __ct__18cClassRegistrationFPc
// 0x00230FF0, 0x148) -- default-construct the name buffer, install the base vtable, copy the registered
// class name in, and sorted-insert this object into the global class register.
//
// THE 0.21 SIZE RATIO IS EXPLAINED, NOT WAVED THROUGH: 0x45 against PS2's 0x148 is far outside the usual
// band, and the reason is visible in the call graph -- the PS2 build INLINED the register insert, while
// the PC build calls it out of line at 0x004bd0d0. Once that callee's body is counted the two sides
// agree in substance.
//
// THE MEMBER IS NOT RETYPED, DELIBERATELY. The OG's first act is a String24 default-ctor call on
// this+4, which is what a String24-typed member would emit for free. But include/ClassRegistration.h
// declares that member as `char m_name[0x18]`, and retyping it would make cClassRegistration NON-POD --
// a change that reaches 41 TU dirs (measured, not estimated) and could perturb the ~33 already
// byte-matched cRegisterX ctors that derive from it. Calling the ctor through a cast buys the same
// instruction with a blast radius of one file. The only header edit is a declared-only, non-virtual
// method added to cClassRegister in LoadWorld.h, whose closure is 5 dirs.
//
// AND THE WAY THE CTOR IS CALLED IS THE WHOLE MATCH. `new (n) String24()` costs 94.1 percent, not 100:
// placement new may return null, so VC6 guards the construction with `test edi,edi / jz`, and the OG has
// no such test. Dropping the parentheses changes nothing. The explicit-ctor-call form
// `n->String24::String24()` is a direct call with nothing to guard, and it byte-matches. Worth
// remembering as a general lever: **when a construction must be unconditional, an explicit ctor call
// beats placement new, which always carries a null test.**
// 30.11.2026: m_name is now a real String24 member and the class is polymorphic, so the compiler emits the
// member default ctor, then the vptr store, then this body -- the OG's order, with no hand-written store.
cClassRegistration::cClassRegistration(char *name)
{
    m_name = String24(name);

    g_classRegister.Register(this);
}

// Slot-1 view of a cClassRegistration for ObjectFactory's dispatch. The canonical type
// (include/ClassRegistration.h) models the vtable as an explicit `int m_vt` member rather than a vptr,
// so the virtual call is reached HERE by cast. NOT named cClassRegistration -- that would shadow the
// canonical type. SLOT INDEX IS READ FROM THE BYTES: `mov edx,[eax]` / `call [edx+4]` is slot 1, so
// slot 0 is something else and is left unnamed rather than guessed.
// NB include/Snow.h models cRegisterWorldSnow::MakeGameObj as its FIRST virtual (slot 0). That view is
// declaration-only and nothing dispatches through it, so it is not a live defect -- but the two models
// disagree, and THIS one is the one the bytes pin. Flagged, not "fixed".
struct cClassRegistrationSlot1 {
    virtual void v0();
    virtual void *MakeGameObj(int type, void *data);   // slot 1 (vtable +0x04)
};

extern void Fatal(const char *fmt, ...);   // 0x004ab2a0 (Debug Handling.cpp; byte-DONE)

// cClassRegister::ObjectFactory(const String24&, int, void*, int)  (OG 0x004bd1b0, 0x45 bytes; PS2
// ObjectFactory__14cClassRegisterFRC8String24iPvi 0x00230ec0) -- look the class name up in the global
// register and, if it is known, build the object through the registration's slot-1 factory. An unknown
// name is fatal only when the caller asks for it (`flag`), otherwise the miss returns 0 quietly.
//
// The lookup runs on the GLOBAL, not on `this`: the OG loads `mov ecx,0x67A1CC` outright, so this is a
// dead-this member. `name` is held in esi across both uses (the lookup argument and the Fatal argument).
// The literal at 0x0054a444 READS "Unknown object class name '%s'" (Ghidra, 2026-09-03).
void *cClassRegister::ObjectFactory(const String24 &name, int type, void *data, int flag)
{
    cClassRegistration *reg = g_classRegister.GetClassRegistration(name);
    if (reg != 0)
        return ((cClassRegistrationSlot1 *)reg)->MakeGameObj(type, data);
    if (flag != 0)
        Fatal("Unknown object class name '%s'", &name);
    return 0;
}
