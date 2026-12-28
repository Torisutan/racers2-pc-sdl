#ifndef LR2_SELECTRACER_H
#define LR2_SELECTRACER_H
#include "LayoutCheck.h"

// Select Racer.cpp — cMiniFigSelect (the front-end character/minifig-select menu item). PS2 oracle:
// Select Racer.cpp / cMiniFigSelect (LR2.MAP). PC cluster anchored 2026-07-19 via the distinctive
// `mov eax,[ecx+0xec]` count access -> AddMiniFig FUN_0042c670 (body-confirmed vs PS2 0x0031edb0).
// Layout (from the PS2 bodies): sCharacterInfo array @+0x4c (stride 0x10), count @+0xec, current index
// @+0xf0, the live cLegoMiniFig* @+0xfc. cMiniFigSelect is a cMenuItem-family selector (Begin/Update/
// End/SetClipWindow), reconstructed leaf-first with this-offset casts (the object is large; no full layout).

#include "CharacterInfo.h"   // sCharacterInfo spine (canonical home; the 16-byte part-selection record)
#include "MenuItems.h"       // canonical cMenuItem base (ctor 0x004196f0)

// (vtable retail 0x00530670 -- compiler-stored by the ctor since cMenuItem became polymorphic, 2026-12-04)

struct cCamera;
struct cLegoMiniFig;
struct cAmbientLight;
struct cDirectionalLight;

struct cMiniFigSelect : cMenuItem {
    // ---- own fields (03.12.2026 raw cleanup), offsets from the PC bodies + the ctor's init list. The
    // camera/minifig/lights are BORROWED from cSecondaryManager and handed back by ShutDown/End/
    // RemoveLights through Return*(T *&, slot), which is why each pointer is paired with its slot id
    // (-1 = nothing borrowed). Names [inferred] except the roles the Return* callees attest.
    int                m_isSubItem;          // +0x48  != 0: no arrow overlays, Update ignores input
#ifdef LR2_LAYOUT_CHECKS
    enum { MOST_FIGURES = 10 };
#else
    enum { MOST_FIGURES = 80 };     // the port: with the people of docs/RESTORED.md
#endif
    sCharacterInfo     m_miniFigs[MOST_FIGURES];   // +0x4c  the selectable characters (AddMiniFig appends)
    int                m_numMiniFigs;        // +0xec
    int                m_curr;               // +0xf0  current selection (SetCurrMiniFig / Update)
    cCamera           *m_camera;             // +0xf4
    int                m_cameraSlot;         // +0xf8
    cLegoMiniFig      *m_miniFig;            // +0xfc  the live preview minifig PickMiniFigParts dresses
    int                m_miniFigSlot;        // +0x100
    cAmbientLight     *m_ambientLight;       // +0x104
    int                m_ambientSlot;        // +0x108
    cDirectionalLight *m_dirLights[2];       // +0x10c
    int                m_dirLightSlots[2];   // +0x114
    sPoint             m_viewPortSize;     // +0x11c size of the picture, as a fraction of the screen [inferred]
    sPoint             m_viewPortPos;      // +0x124 its centre [inferred]

    cMiniFigSelect();                              // 0x0042c410  (PS2 0x0031ea70)
    int  Update(int &out, const sEdgeControlData &ec);  // 0x0042c6d0  (PS2 0x0031ee00)
    void Initialise(cFont *f);                              // folded onto 0x00416b80 (PS2 0x0031eb30)
    void Begin(int item, const sPoint &position, float scale, int isSubItem, int lit, int wrap);   // 0x0042c510 (PS2 0x0031ebc0)
    void SetClipWindow(const sPoint &mn, const sPoint &mx);          // 0x0042c880
    void FindMenuItemBounds();                                       // 0x0042c910
    void SetUpLights();                                              // 0x0042ca50
    void SetUpViewPort(const sPoint &position, const sPoint &size);  // 0x0042cca0
    void AddMiniFig(const sCharacterInfo &info);   // 0x0042c670  append info to array@+0x4c, then count++@+0xec
    int  GetMiniFigInfo(sCharacterInfo &out);      // 0x0042ca10  copy out sCharacterInfo[curr@+0xf0], return curr
    void SetCurrMiniFig(int index);                // 0x0042c6b0  store curr@+0xf0, then apply that record's parts
    void ShutDown();                               // 0x0042c4b0  return the borrowed camera(+0xf4)/minifig(+0xfc) + RemoveLights
    void End();                                    // 0x0042c7a0 (PS2 0x0031ef50) drop the arrow overlays when not a
                                                   //   sub-item (+0x48==0), run the cMenuItem base End, then the same
                                                   //   camera/minifig/lights release ShutDown performs
    void RemoveLights();                           // 0x0042cc40  return the borrowed ambient(+0x104) + 2 directional lights(+0x10c)
    void PickMiniFigParts(int index);              // 0x0042c810 (PS2 0x0031efe0)  apply sCharacterInfo[index]'s
                                                   //   4 part indices (@+0x4c/+0x50/+0x54/+0x58) to the live
                                                   //   cLegoMiniFig @+0xfc via its Pick* methods. REAL PS2 name
                                                   //   (was mis-inferred as ApplyMiniFigParts). Body NOT yet
                                                   //   reconstructed (Pick* head/face attribution unresolved).
};

LR2_CHECK((unsigned)&((cMiniFigSelect *)0)->m_numMiniFigs == 0xec);
LR2_CHECK((unsigned)&((cMiniFigSelect *)0)->m_dirLightSlots == 0x114);

#endif // LR2_SELECTRACER_H
