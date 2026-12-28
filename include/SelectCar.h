#ifndef LR2_SELECTCAR_H
#define LR2_SELECTCAR_H
#include "LayoutCheck.h"

// Select Car.cpp — cCarSelect (the front-end car-select menu item; twin of cMiniFigSelect in
// Select Racer.cpp). PS2 oracle: Select Car.cpp / cCarSelect (LR2.MAP). PC cluster anchored 2026-07-20
// via the distinctive count access `mov eax,[ecx+0x18c]` -> AddCar FUN_0042b900 (body-confirmed vs PS2
// 0x0031e030). The cluster sits at 0x42b6xx-0x42bfxx, directly below cMiniFigSelect (0x42cxxx).
//
// Layout (from the PS2 bodies): sBrickCreationWrapper* array @+0x4c (stride 4), count @+0x18c, current
// index @+0x190, cCarDisplay* @+0x19c, borrowed camera/light slots @+0x194/+0x198/+0x1a0/+0x1a4/+0x1a8/
// +0x1b0. cCarSelect is a cMenuItem-family selector (Begin/Update/End/SetClipWindow), reconstructed
// leaf-first with this-offset casts (the object is large; no full layout).

#include "MenuItems.h"   // canonical cMenuItem base (ctor 0x004196f0 + RemoveArrowOverlays/End for End())

struct sBrickCreationWrapper;   // opaque; the array stores pointers to these car-build descriptors
// The borrowed 3D-car display (@+0x19c) is cCarDisplay — its canonical cross-TU view lives in
// BuilderCommon.h (SelectCar.cpp includes it). Not referenced by any cCarSelect signature here.

// cMenuItem (MenuItems.h) is polymorphic since 2026-12-04: cCarSelect's ctor gets its vtable store (retail
// 0x00530640) from the compiler. MSVC emits it AFTER the member initializers and BEFORE the ctor body, which
// is the OG's "late" placement (scalars, vptr, light loop) -- no manual store, no `vt_cCarSelect` symbol.

struct cCamera;
struct cAmbientLight;
struct cDirectionalLight;
struct cCarDisplay;

struct cCarSelect : cMenuItem {
    // ---- own fields (03.12.2026 raw cleanup); the exact twin of cMiniFigSelect's tail, with an 80-entry
    // car-pointer array instead of 10 sCharacterInfo records. Names [inferred].
    int                    m_isSubItem;        // +0x48  != 0: no arrow overlays
#ifdef LR2_LAYOUT_CHECKS
    enum { MOST_CARS = 80 };
#else
    enum { MOST_CARS = 96 };        // the port: with the cars of docs/RESTORED.md there are 86
#endif
    sBrickCreationWrapper *m_cars[MOST_CARS];  // +0x4c  AddCar appends
    int                    m_numCars;          // +0x18c
    int                    m_curr;             // +0x190
    cCamera               *m_camera;           // +0x194 borrowed from cSecondaryManager
    int                    m_cameraSlot;       // +0x198 -1 = none
    cCarDisplay           *m_display;          // +0x19c owned (Initialise news it, ShutDown deletes it)
    cAmbientLight         *m_ambientLight;     // +0x1a0
    int                    m_ambientSlot;      // +0x1a4
    cDirectionalLight     *m_dirLights[2];     // +0x1a8
    int                    m_dirLightSlots[2]; // +0x1b0
    sPoint                 m_viewPortSize;     // +0x1b8 size of the picture, as a fraction of the screen [inferred]
    sPoint                 m_viewPortPos;      // +0x1c0 its centre [inferred]

    cCarSelect();                                 // 0x0042b690  base(-1) + zero-init fields + 2-light loop
    void Initialise(cFont *font);                 // 0x0042b710  store font@+0x18, then new cCarDisplay(0xa0)
                                                  //   seeded from g_secondaryManager+0x74 into display@+0x19c
    void Begin(int item, const sPoint &position, float scale, int isSubItem, int lit, int wrap);   // 0x0042b7c0 (PS2 0x0031de60)
    void SetClipWindow(const sPoint &mn, const sPoint &mx);          // 0x0042bb00 (PS2 0x0031e280)
    void FindMenuItemBounds();                                       // 0x0042bb90 (PS2 0x0031e340)
    void SetUpLights();                                              // 0x0042bcb0 (PS2 0x0031e470)
    void SetUpViewPort(const sPoint &position, const sPoint &size);  // 0x0042bf00 (PS2 0x0031e790)
    void AddCar(sBrickCreationWrapper *car);      // 0x0042b900  array[count@+0x18c]=car; count++
    void SetCurrCar(int index);                   // 0x0042b920  curr@+0x190=index; display->SetNewCar(...)
    int  Update(int &result, const sEdgeControlData &ec);   // 0x0042b990 (PS2 0x0031e0b0) slot 4
    int  GetCCData(sBrickCreationWrapper *&out);  // 0x0042bc90  out=array[curr@+0x190]; return curr
    void ShutDown();                              // 0x0042b770  return borrowed camera(+0x194)/lights + delete display
    void End();                                   // 0x0042baa0  base End + return camera/lights + DestroyCar (keeps display)
    void RemoveLights();                          // 0x0042bea0  return borrowed ambient(+0x1a0)+2 directional lights
};

LR2_CHECK((unsigned)&((cCarSelect *)0)->m_numCars == 0x18c);
LR2_CHECK((unsigned)&((cCarSelect *)0)->m_dirLightSlots == 0x1b0);

#endif // LR2_SELECTCAR_H
