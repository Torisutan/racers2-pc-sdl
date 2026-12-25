#ifndef LR2_SHOOTINGSTARS_H
#define LR2_SHOOTINGSTARS_H
#include "LayoutCheck.h"

#include "Object.h"   // cObject spine -- the real base teardown (cObject::ShutDownObject 0x004a2fe0)

// Shooting Stars.cpp — cShootingStars, a cObject-derived sky effect. PS2 twin Shooting Stars.cpp /
// cShootingStars. Only ShutDownObject reconstructed so far; fields addressed by raw offset.
#include "Renderer.h"   // cRenderer::UnloadMaterial (0x4c1050)
#include "RenderGroup.h"
#include "Maths.h"
#include "VisualizationObjects.h"

// ORACLE-ATTESTED init-block type: LR2.MAP 13393 carries
// `.mwcats___ct__14cShootingStarsFP18sInitShootingStars`, i.e. cShootingStars::cShootingStars takes a
// **POINTER** to sInitShootingStars, not a reference. Forward-declared only; NO LAYOUT IS CLAIMED.
struct sInitShootingStars : sInitCObject {
    int numStars; // +34, ctor copy and InitialiseObject allocation [inferred]
    float rate;   // +38, InitialiseObject spawn threshold [inferred]

    sInitShootingStars() : sInitCObject(0, String24("NoName"), String24("")) {}
};

// PAL 0x36cfe0 constructor; UpdateObject at 0x36d060 supplies the field roles.
struct cShootingStar {
    Vector start;
    float speed;
    Vector end;
    float age;
    cShootingStar() : age(-1.0f) {}
    // [inferred] name; cShootingStars::UpdateObject compares the answer with 1 (the PS2 build keeps it in a register).
    int IsBurntOut() const { return age >= 1250.0f; }
};

struct cShootingStars : cObject {
    sInitShootingStars init;     // +0x58, descriptor copied by PC/PAL constructor
    cRenderGroup *renderGroup;   // +0x94
    cShootingStar *buffer;       // +0x98, owned star array
    Vector direction;           // +0x9c
    int   material;              // +0xa8  material handle (UnloadMaterial)
    cBGRA colour;               // +0xac, handed to cVertexBuffer::SetColour (0x00479782); alpha at +0xaf
    float spawnThreshold;       // +0xb0 [inferred]
    // 0x00479060 (PS2 0x36cfe0); the signature is the oracle's.
    cShootingStars(sInitShootingStars *init);
    void InitialiseObject();    // PC 0x00479100, PAL 0x0036cc50
    int  UpdateObject(float dt); // 0x00479540 (PS2 0x0036d060)
    void ShutDownObject();       // 0x004794d0
    virtual int ReInitialisable() { return 0; }   // slot 5, 0x00403910 (folded)
    void Render();               // 0x00479a90 -- enqueue the star batch on the render context
    void RenderDirectly(void *ctx);   // 0x00479ac0 (PS2 0x0036d8c0)
};
LR2_CHECK(sizeof(cShootingStar) == 0x20);
LR2_CHECK(sizeof(cShootingStars) == 0xb4);

// Registration pointer(s) the engine/game link pass calls GetVersionNum (vtable slot 2) through.
// NAMES ATTESTED: LR2.MAP .sdata pRegisterX; PC slot value read from the image = &gRegisterX.
struct cClassRegistration;
extern cClassRegistration *pRegisterShootingStars;   // 0x005478f8  (Shooting Stars.cpp)

// Compiler-emitted vtable(s): address claims only (reloc_target_check).
extern int cRegisterShootingStars_vt;      // 0x005330e4 -- slots NOT read

#endif // LR2_SHOOTINGSTARS_H
