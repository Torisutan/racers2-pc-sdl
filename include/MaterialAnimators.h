#ifndef LR2_MATERIALANIMATORS_H
#define LR2_MATERIALANIMATORS_H

// Material Animators.cpp: the per-material update callbacks cGameManager registers with the renderer.
#include "Renderer.h"   // cMaterial, cMaterialAnimator

int CrystalMaterialAnimator(cMaterial *material, int mode);      // 0x0045e090 (PS2 0x003643d0)
int CrystalMaterialAnimator1(cMaterial *material, int mode);     // 0x0045e2b0 (PS2 0x003645d0)
int CrystalMaterialAnimator2(cMaterial *material, int mode);     // 0x0045e2d0 (PS2 0x003645e0)
int ShieldMaterialAnimator(cMaterial *material, int mode);       // 0x0045e520 (PS2 0x003647f0)
int MechShieldMaterialAnimator(cMaterial *material, int mode);   // 0x0045e7a0 (PS2 0x00364b20)
int ShaftsMaterialAnimator(cMaterial *material, int mode);       // 0x0045e9e0 (PS2 0x00364da0)
int TankTrackMaterialAnimator(cMaterial *material, int mode);    // 0x0045ec40 (PS2 0x00364fe0)
int PortalMaterialAnimator(cMaterial *material, int mode);       // 0x0045ee90 (PS2 0x00365340)

// NAMES ATTESTED: LR2.MAP Material Animators.cpp .bss/.sbss ShieldLinks (1520 B = 190 x 8), NumShieldLinks, NumTankTrackLinks.
struct cRenderObject;
struct sShieldLink {
    cRenderObject *obj;
    float rate;
    sShieldLink() : obj(0), rate(0.0f) {}   // [inferred] the start-up loop 0x0045e500 clears both members of all 190
};
extern sShieldLink ShieldLinks[190];   // 0x00570490
extern int         NumShieldLinks;    // 0x00570c20
extern int            NumTankTrackLinks;   // 0x00570c2c

#endif // LR2_MATERIALANIMATORS_H
