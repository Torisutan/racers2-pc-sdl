#ifndef LR2_LIGHTNING_H
#define LR2_LIGHTNING_H
#include "LayoutCheck.h"

#include "Maths.h"
#include "Object.h"
#include "ClassRegistration.h"

struct cParticle;
struct cRenderGroup;

// Field names are inferred from the lightning thread and its two endpoint particles.
struct sInitLightning : sInitCObject {
    Vector start;
    Vector end;
    int threadCount;
    int pointCount;
    float width;
    float waveRadius;
    float spread;
    float interpolationTime;
    float jitter;
    float toggleChance;
    float particleSize;

    sInitLightning() : sInitCObject(0, String24("NoName"), String24("")) {}
};

struct cLightningThread {
    Vector bezier[2][32];
    Vector interpolated[32];
    Vector delta[32];
    int framesLeft;
    int interpolationFrames;
    unsigned int curveIndex;
    sInitLightning *init;
    Vector points[32];
    Vector offsetA;
    Vector offsetB;
    Vector centre;
    float radius;
    float phase;
    float phaseSpeed;
    float phaseStep;
    int verticesUpdated;
    cRenderGroup *renderGroup;
    int triangleCount;
    int vertexCount;
    Matrix orientation;

    // PAL 0x00372170. All four point arrays construct their Vector elements.
    cLightningThread() : renderGroup(0) {}
    void Initialise(sInitLightning &init, int material, int texture);
    void UpdateBezier(int rebuild);
    int Update();                     // 0x004fce60, PAL 0x00370f40 returns 1
    void UpdateVertexBuffer();
    void Render();                    // 0x004fd580, inlined in PAL RenderDirectly
    void Shutdown();                  // 0x004fd600, inlined in PAL ShutDownObject
};

struct cLightning : cObject {
    cLightningThread threads[4];
    sInitLightning descriptor;
    int material;
    int texture;
    int particleTexture;
    int visible;
    cParticle *particles[2];

    cLightning(sInitLightning *init);        // 0x004fd630
    void InitialiseObject();                 // 0x004fd730
    int UpdateObject(float dt);              // 0x004fda30
    void Render();                           // 0x004fdb20
    void RenderDirectly(void *context);      // 0x004fdbd0
    void ShutDownObject();                   // 0x004fdc10
    virtual int ReInitialisable() { return 0; }   // slot 5, 0x00403910 (folded)
};

LR2_CHECK(sizeof(sInitLightning) == 0x70);
LR2_CHECK(sizeof(cLightningThread) == 0x7f8);
LR2_CHECK(sizeof(cLightning) == 0x20c0);

struct cRegisterLightning : cClassRegistration {
    cRegisterLightning();
    void *MakeGameObj(int version, void *initData);
};

// Registration pointer(s) the engine/game link pass calls GetVersionNum (vtable slot 2) through.
// NAMES ATTESTED: LR2.MAP .sdata pRegisterX; PC slot value read from the image = &gRegisterX.
extern cClassRegistration *pRegisterLightning;   // 0x0054b974  (Lightning.cpp)

#endif
