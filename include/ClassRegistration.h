#ifndef LR2_CLASSREGISTRATION_H
#define LR2_CLASSREGISTRATION_H
#include "LayoutCheck.h"

#include "String24.h"   // String24 -- the registered class name, a real member (its default ctor runs first)

// cClassRegistration - the common base of every cRegisterX object (LR2.MAP __ct__18cClassRegistrationFPc,
// PS2 0x00230ff0). PC ctor 0x004bd200: default-construct the String24 name, install the base vtable
// 0x00536318, copy the name in, then sorted-insert `this` into cClassRegister's table. Layout is the PC one
// (PS2 puts the vtable at +0x18 and the name at +0 instead).
//
// PROMOTED out of SplineSkeleton.h 2026-08-19 (tick 32d): the type is shared by every cRegisterX factory,
// and the second consumer (cRegisterWeaponPickup) must not re-define it.
//
// REAL VIRTUAL CLASS since 30.11.2026 (user ruling: a hand-written `m_vt = (int)&vt_X;` store is RAW). The
// former explicit `int m_vt` member is now the compiler's vptr, so the base ctor and every inline
// cRegisterX() ctor emit the vtable store themselves. VTABLE READ FROM THE IMAGE: base 0x00536318 =
// { 0x0040ec90, _purecall 0x0051a08f, 0x00403910, 0x0040eca0 }; derived tables are 0x10 apart (4 slots),
// e.g. cRegisterAISupervisor 0x00535e68 = { 0x0040ec90, MakeGameObj 0x004b6c80, 0x004ba110 (`mov eax,imm;
// ret`, ICF-shared), ConvertInitDataToNewFormat 0x004b6cb0 }. The original has no virtual dtor. Slot names from the PS2
// oracle (cClassRegistration::GetName / GetVersionNum / ConvertInitDataToNewFormat, all attested); the
// slot ORDER is the PC table's (slot 1 = MakeGameObj is what cClassRegister::ObjectFactory calls).
struct cClassRegistration {
    String24 m_name;                    // +0x04  the registered class name (vptr @+0x00)

    cClassRegistration(const char *name);     // 0x004bd200

    // Slots 0/2/3 are HEADER INLINES (18.12.2026): LR2.MAP tags GetName__18cClassRegistrationFv,
    // GetVersionNum__18cClassRegistrationFv and ConvertInitDataToNewFormat__18cClassRegistrationFPvRUiiUi
    // `(func,multidef)`; the PC COMDATs 0x0040ec90 (`lea eax,[ecx+4]; ret`) and 0x0040eca0
    // (`xor eax,eax; ret 0x10`) sit inside Race Start.cpp's range; GetVersionNum folds onto 0x00403910.
    virtual char *GetName() { return m_name.d; }              // slot 0  0x0040ec90
    virtual void *MakeGameObj(int version, void *initData) = 0;   // slot 1  (_purecall in the base)
    virtual int   GetVersionNum() { return 0; }               // slot 2  0x00403910 (ICF fold)
    virtual int   ConvertInitDataToNewFormat(void * /*data*/, unsigned int &/*size*/, int /*version*/,
                                             unsigned int /*avail*/) { return 0; }   // slot 3  0x0040eca0
    virtual ~cClassRegistration() = default;
    void InsertSpace(char *, unsigned int, char *, unsigned int &, unsigned int);  // LR2.MAP, unused; return type [inferred]
};
LR2_CHECK(sizeof(cClassRegistration) == 0x1c);

// cClassRegistration's compiler-emitted vtable: an address claim only (reloc_target_check).
extern int vt_cClassRegistration;   // 0x00536318

#endif // LR2_CLASSREGISTRATION_H
