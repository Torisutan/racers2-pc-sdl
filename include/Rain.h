#ifndef RAIN_H
#define RAIN_H
#include "LayoutCheck.h"

#include "Object.h"
#include "ClassRegistration.h"
#include "Maths.h"

struct cCamera;
struct cOverlay;
struct cRenderGroup;
struct cSoundEffect;
struct Vector;

struct sInitRain : sInitCObject {
    int dropCount;  // +0x34

    sInitRain() : sInitCObject(0, String24("NoName"), String24("")) {}
};

// PAL Rain.cpp names cScreenRain::Regenerate(float). Field names are [inferred]
// from the two overlay updates at PAL 0x002f2400.
struct cScreenRain {
    cOverlay *overlay1;
    cOverlay *overlay2;
    int age;
    int speed;
    int targetSpeed;
    int life;
    int visible;

    cScreenRain() : overlay1(0), overlay2(0) {}
    void Regenerate(float aspect);   // 0x0046b310 (LR2.MAP Rain.cpp)
};

// cEffectRenderer: the ONE shared abstract base (EffectRenderer.h, vtable 0x00532a3c; default RenderDirectly
// folded at 0x00403930). Unified 15.12.2026 (was a private copy here declaring `void Update()`): the PC
// cWorldRain::Update 0x0046c360 ends `mov eax,1; ret` (0x0046cabb), i.e. the base's `int Update()`.
#include "EffectRenderer.h"

struct cWorldRain : cEffectRenderer {
    enum { ScreenDropCount = 32 };

    cWorldRain(sInitRain *pInit, cCamera *cam);  // 0x0046b470
    ~cWorldRain() {}
    virtual void Initialise();                  // 0x0046b4d0
    virtual int  Update();                      // 0x0046c360 (returns 1)
    virtual void Render();                      // 0x0046cad0
    virtual void RenderDirectly(void *pView);   // 0x0046cba0
    virtual void Shutdown();                    // 0x0046d2d0
    void SetupRainDrops();                      // 0x0046d3c0

    // Field names are [inferred] from Initialise, Update, RenderDirectly and Shutdown.
    cCamera *camera;                     // +0x04
    int material;                        // +0x08
    int rainTexture;                     // +0x0c
    int dropTexture1;                    // +0x10, raindrop1.tga
    int dropTexture2;                    // +0x14, raindrop2.tga
    Vector origin;                       // +0x18
    Vector cameraPosition;               // +0x24, the camera at the last update
    Vector wind;                         // +0x30, how far every drop moves in one update
    Vector windStep;                     // +0x3c, the change of the wind in one update
    int windTimer;                       // +0x48, updates left of the change; -300 = a new one may start
    float cameraSpeed;                   // +0x4c, distance the camera moved in the last update
    cScreenRain drops[ScreenDropCount];  // +0x50
    Vector *dropPositions;               // +0x3d0
    int dropCount;                       // +0x3d4
    cOverlay *flashOverlay;              // +0x3d8
    cRenderGroup *rainGroup;             // +0x3dc, owns the shared vertex buffer
    cRenderGroup *secondaryGroup;           // +0x3e0
    int thunderTimer;                    // +0x3e4
    int flashEnabled;                    // +0x3e8
    cSoundEffect *thunder[3];            // +0x3ec, one is picked by flashEnabled; the last starts 120 updates later
    int outside;                         // +0x3f8
    int drawTips;                        // +0x3fc, [inferred] detail above 6: a small cross at the tip of every streak
    int drawStreaks;                     // +0x400, [inferred] draw the streaks; Initialise always sets it
    float intensity;                     // +0x404
    float aspect;                        // +0x408, passed to cScreenRain::Regenerate
};

struct cWorldRainManager : cObject {
    cWorldRain *children[4];             // +0x58
    int count;                           // +0x68
    sInitRain init;                      // +0x6c

    cWorldRainManager(sInitRain *pInit);  // 0x0046d540
    virtual void InitialiseObject();             // InitialiseObject, 0x0046d5d0
    virtual int ReInitialisable() { return 0; } // ReInitialisable, PAL 0x002f4000
    virtual int UpdateObject(float dt);       // UpdateObject, 0x0046d6f0
    virtual void ShutDownObject();             // ShutDownObject, 0x0046d730
    virtual void Render();            // Render, folded at 0x0046ead0
};

LR2_CHECK(sizeof(sInitRain) == 0x38);
LR2_CHECK(sizeof(cScreenRain) == 0x1c);
LR2_CHECK(sizeof(cWorldRain) == 0x40c);
LR2_CHECK(sizeof(cWorldRainManager) == 0xa4);

struct cRegisterWorldRain : cClassRegistration {
    cRegisterWorldRain();
    virtual void *MakeGameObj(int type, void *pInit);  // 0x0046d7a0
};

// Registration pointer(s) the engine/game link pass calls GetVersionNum (vtable slot 2) through.
// NAMES ATTESTED: LR2.MAP .sdata pRegisterX; PC slot value read from the image = &gRegisterX.
extern cClassRegistration *pRegisterWorldRain;   // 0x00546fc4  (Rain.cpp)

#endif // RAIN_H
