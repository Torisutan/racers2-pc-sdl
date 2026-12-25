#ifndef LR2_CIRCULARTHING_H
#define LR2_CIRCULARTHING_H
#include "LayoutCheck.h"

// Circular Thing.cpp — cCircularThing, the radial (circular) icon selector used by the front-end menus.
// PS2 oracle: Circular Thing.cpp / cCircularThing (LR2.MAP; the TU also owns the file-scope tables
// CircularThingPos / CircularThingSize / CircularThingIconSize / CircularThingCentreOffset /
// CircularThingXAxis / CircularThingYAxis / CircularThingShadowOffsetMult).
// PC cluster 0x004122d0-0x00413xxx (fresh TU opened 2026-07-21). Backend base.
//
// Layout (PS2-confirmed by the ctor's two zeroing loops; PC offsets identical):
//   +0x00  cOverlay *a[7]    cleared with b[] in one 7-iteration loop
//   +0x1c  cOverlay *b[7]
//   +0x38  cOverlay *c[6]    cleared with d[] in one 6-iteration loop
//   +0x50  cOverlay *d[6]
// (ReturnOverlays Free()s the elements, which is what identifies all four as cOverlay* arrays; the
// per-array roles — icon / shadow / text backing — are not established, so they stay a/b/c/d.)
//   +0x68  float e[6]        Initialise sets every element to -1.0f
//   +0x80  int   state fields set by Initialise: +0x80..+0x94 = 0, +0x98/+0x9c = -1, +0xa0/+0xa4 = 0
// Scalar names are [inferred] from use; see the member list on the struct.
// A FLAT object (no vtable: the ctor stores 0 to +0, not a vptr).

// The overlay-texture manager singleton (@0x00554488); ShutDown asks it to drop this widget's textures.
#include "OverlayTextures.h"   // cOverlayTextureManager + g_overlayTexMgr (0x00554488)

// The seven layout points (CircularThingPos and the others) are constants of Circular Thing.cpp itself: LR2.MAP lists all
// seven as local objects in .rodata. They are defined at the top of that file with their PC addresses.
// 0x0055e638 is an unnamed pair; its .y (0x0055e63c) is the phase offset CalcIconPos adds to the angle before every sin.
#include "Point.h"   // sPoint

extern float g_ctPhase55e63c;                 // 0x0055e63c


struct cOverlay;   // Overlay.h -- only held by pointer here
struct cCircularThing {
    // --- data (0xac: cSecondaryManager::InitialiseObject news 0xac). Array roles not established (a/b/c/d,
    // see above); scalar names [inferred] from Initialise/SwitchOnOff/Update/Begin/End. ---
    cOverlay *a[7];             // +0x00
    cOverlay *b[7];             // +0x1c
    cOverlay *c[6];             // +0x38
    cOverlay *d[6];             // +0x50
    float     e[6];             // +0x68  per-icon ring angle (-1.0f = unused; Update)
    int       m_texturesLoaded; // +0x80  Begin sets / End,ShutDown clear (secondary textures owned)
    int       m_on;             // +0x84  SwitchOnOff
    int       m_iconCount;      // +0x88  SetUpIconsForMenu result
    int       m_prevIconCount;  // +0x8c  previous menu's icon count (cross-fade)
    float     m_angle;          // +0x90  current ring angle
    float     m_targetAngle;    // +0x94  target ring angle
    int       m_menu;           // +0x98  current menu type (-1 = none)
    int       m_highlight;      // +0x9c  highlighted icon (-1 = none)
    float     m_pulseTimer;     // +0xa0  highlight pulse timer
    int       m_fading;         // +0xa4  cross-fade running
    float     m_fadeTimer;      // +0xa8  cross-fade time left

    cCircularThing();               // 0x004122d0  zero the four index arrays
    void Initialise();              // 0x00412300  reset the state fields; e[] = -1.0f
    void Begin();                   // 0x00412390  first-time: set the @+0x80 flag + load the secondary textures
    void End();                     // 0x004123b0  return the overlays, clear the flag, drop the secondary textures
    ~cCircularThing() {}   // inline and empty [inferred]: cSecondaryManager::ShutDownObject tests the pointer before each delete
    void ShutDown();                // 0x00412360  return the overlays, then drop the secondary textures (@+0x80)
    void SwitchOnOff(int on);       // 0x00412f20  store the on/off flag @+0x84; when off, return the overlays
    void ReturnOverlays(int a, int b, int c);   // 0x004126e0  Free() the overlay arrays, per-flag
    void GrabOverlays(int a);       // 0x004123e0 (PS2 GrabOverlays__14cCircularThingFi)
    // 0x00412f70 (PS2 SetUpIconsForMenu__14cCircularThingF9eMenuType) -- pick + evenly space the icons
    // for a menu; returns the slot count used for the spacing.
    int  SetUpIconsForMenu(int menu);
    void SetUpFadeIcons(int menu);  // 0x00412dd0 (PS2 SetUpFadeIcons__14cCircularThingF9eMenuType)
    // 0x00412ca0 (PS2 CalcIconPos__14cCircularThingFfR6sPointRf) -- map an angle around the ring to a
    // screen position and a scale. The PC body never touches `this`.
    void CalcIconPos(float angle, sPoint &outPos, float &outScale);
    void Update(float dt);          // 0x00412770 (PS2 Update__14cCircularThingFf)
};
LR2_CHECK(sizeof(cCircularThing) == 0xac);
LR2_CHECK((unsigned)&((cCircularThing *)0)->m_texturesLoaded == 0x80);

// The round-to-nearest bias the colour conversion adds/subtracts (this compiland's .rdata).

#endif // LR2_CIRCULARTHING_H
