#ifndef LR2_HUDMAP_H
#define LR2_HUDMAP_H
#include "LayoutCheck.h"

// HUD Map.cpp — cMapMarker: the in-race HUD mini-map marker object. PS2 twin HUD Map.cpp / cMapMarker.
// PC anchor: the "cMapMarker" name string @0x0053fb94 is loaded by the marker-positioning method at
// 0x0042d270, which sits directly BELOW cMapMarker::GetObjectSize @0x0042d260 in the HUD Map.cpp .obj
// cluster — that adjacency is how the ICF-folded GetObjectSize body is attributed here (cFoyerHotSpot,
// Hotspots.cpp, emits the identical `mov eax,0x6c;ret` and folds onto the same PC address; alias).
//
// cMapMarker : cPositionalObj (2026-12-17, discovery docs/ai/discovery/HudMap.md; was `: cObject` + _unk58).
// Both ctors store two vptrs in order: 0x0052f848 = cPositionalObj::__vt (sib #4174), then 0x005306c4 =
// cMapMarker::__vt (sib #4308); the PS2 dtor unwinds cMapMarker -> cPositionalObj -> cObject. PS2 vtable
// 0x0039fcb0 = cObject's 20 slots + GetObjectSize. No __ct__10cMapMarker exists anywhere: the ctor is a
// header inline; MakeGameObj / GetObjectSize are LR2.MAP multidef = in-class inlines.
#include "Foyer.h"              // cPositionalObj / sInitPositionalObj (foyer.cpp)
#include "ClassRegistration.h"  // cClassRegistration base of cRegisterMapMarker

struct sInitMapMarker : sInitPositionalObj {   // >= 0x48 (last read +0x44; total size unattested)
    int track;      // +0x40 [inferred name]
    int corner;     // +0x44 [inferred name] 1..4
};

struct cMapMarker : cPositionalObj {           // 0x6c
    int m_track;    // +0x64 [inferred] compared with gpRaceData->m_track
    int m_corner;   // +0x68 [inferred] 1-based map corner index (read by CalcMapParameters)

    cMapMarker(sInitMapMarker *init) : cPositionalObj(init), m_track(init->track), m_corner(init->corner) {}
    virtual int GetObjectSize() { return 0x6c; }   // slot 20  0x0042d260 (PS2 0x003378b0)
};
LR2_CHECK(sizeof(cMapMarker) == 0x6c);

// cRegisterMapMarker -- the object-registry factory (PS2 __vt__18cRegisterMapMarker; PC vtable 0x005306b4).
// File-scope instance RegisterMapMarker 0x0056bb08 (HudMap.cpp). Load-time initializer 0x0042d1c0 (jmp thunk
// 0x0042d1b0) = the inline ctor. MakeGameObj: same byte-identical shape as RaceStart.cpp's factories.
struct cRegisterMapMarker : cClassRegistration {
    cRegisterMapMarker() : cClassRegistration((char *)"cMapMarker") {}
    void *MakeGameObj(int version, void *initData)   // 0x0042d1e0 (PS2 0x00337750, multidef)
    {
        sInitMapMarker *init = (sInitMapMarker *)initData;
        if ((init->ctl & 4) != 4)
            init->ctl |= 4;
        return new cMapMarker(init);
    }
};

// Registration pointer(s) the engine/game link pass calls GetVersionNum (vtable slot 2) through.
// NAMES ATTESTED: LR2.MAP .sdata pRegisterX; PC slot value read from the image = &gRegisterX.
struct cClassRegistration;
extern cClassRegistration *pRegisterMapMarker;   // 0x0053fb90  (HUD Map.cpp)

#endif // LR2_HUDMAP_H
