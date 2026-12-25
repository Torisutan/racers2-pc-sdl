// Shooting Stars.cpp — cShootingStars sky effect. PS2 twin Shooting Stars.cpp. Backend base.

#include "ShootingStars.h"
#include "PortableMaths.h"
#include "Camera.h"
#include "MathsConstants.h"

extern void operator delete(void *p);   // 0x004a41b0

// The render group (+0x94) is torn down through its shared teardown helper (0x004a7cc0) before being freed.
#include "RenderGroup.h"   // cRenderGroup spine -- ~cRenderGroup() 0x004a7cc0 (shared prim teardown)
#include "Renderer.h"

// cShootingStars::cShootingStars(sInitShootingStars*)  (OG 0x00479060, 0x92; PS2 0x36cfe0) -- keep a copy of
// the descriptor; the render group and the star array are made by InitialiseObject.
cShootingStars::cShootingStars(sInitShootingStars *initData)
    : cObject(9, initData, 0)
{
    init = *initData;
    renderGroup = 0;
    buffer = 0;
}

// cShootingStars::ShutDownObject()  (OG 0x004794d0, 0x61; PS2 ShutDownObject__14cShootingStarsFv 0x36cff0,
// vtable slot 7) -- tear down + free the render group (+0x94), free the star material (+0xa8), free the owned
// buffer (+0x98), then run the cObject base teardown.
void cShootingStars::ShutDownObject()
{
    void *rg = renderGroup;
    if (rg != 0) {
        ((cRenderGroup *)rg)->~cRenderGroup();
        operator delete(rg);
        renderGroup = 0;
    }
    gpRenderer->UnloadMaterial(material);
    void *buf = buffer;
    if (buf != 0) {
        operator delete(buf);
        buffer = 0;
    }
    cObject::ShutDownObject();            // cObject::ShutDownObject 0x004a2fe0 (real base teardown)
}

// cShootingStars::Render()  (OG 0x00479a90, 0x29 bytes) -- queue the stars with the last depth of the sorted cache.
void cShootingStars::Render()
{
    gpRenderer->AddSorted(5, 0, this, (gpRenderer->device->field1c - 1) << gpRenderer->device->field14);
}

// The registry entry of this file, constructed at start-up by 0x00479b50.
#include "ClassRegistration.h"

struct cRegisterShootingStars : cClassRegistration {
    cRegisterShootingStars() : cClassRegistration("cShootingStars") {}
    void *MakeGameObj(int version, void *initData);   // slot 1, 0x00479b70, 0x25
};

cRegisterShootingStars gRegisterShootingStars;    // 0x00572710
cClassRegistration *pRegisterShootingStars = &gRegisterShootingStars;   // 0x005478f8

// cRegisterShootingStars::MakeGameObj(int, void *)  (OG 0x00479b70, 0x25 bytes; the `ret 8` of the NULL
// tail is at 0x00479b92, then ELEVEN `90` -- READ FROM THE BYTES.)
//
// The seventeen-times-matched ALLOCATING form, and the twin is exact this time: cRegisterClouds::MakeGameObj
// (0x0046b2c0) is also 0x25 and has the same twelve instructions. Both exit tails are separate
// (`ret 8` after the ctor call, then a standalone `xor eax,eax` / `ret 8`), which is MSVC duplicating the
// epilogue rather than tail-merging -- so `return 0;` costs nothing here (37b).
//
// **0xb4 IS THE ALLOCATION SIZE, AND IT IS SHARED WITH cThePits, SO IT IDENTIFIES NOTHING ON ITS OWN
// (37k)** -- the identification rests on the oracle TU and on this factory sitting at initialiser+0x20.
//
// **THE CTOR TAKES A POINTER, NOT A REFERENCE.** LR2.MAP 13393 spells it
// `__ct__14cShootingStarsFP18sInitShootingStars` = cShootingStars::cShootingStars(sInitShootingStars *).
// The two spellings are codegen-identical here (both push the address), so the match cannot tell them
// apart; the ORACLE decides, and the pointer form is what is written.
//
extern void *operator new(unsigned int size);                  // engine op-new wrapper (OG 0x004a4190)
inline void *operator new(unsigned int, void *p) { return p; } // placement new

void *cRegisterShootingStars::MakeGameObj(int version, void *initData)
{
    return new cShootingStars((sInitShootingStars *)initData);
}

#include "Textures.h"
#include "VisualizationObjectsInternal.h"
#include "MobilePhysics.h"
#include "MemorySystem.h"
#include "FMemcpy.h"   // fmemcpy -- the OG copies with the jecxz-guarded rep movsd/movsb helper
#include <string.h>

// PC 0x00479100 / PAL 0x0036cc50. The star constructor and render-group
// constructors are real C++ members; the compiler owns the array loop.
void cShootingStars::InitialiseObject()
{
    cMaterialProps props;
    cObject::InitialiseObject();
    buffer = new cShootingStar[init.numStars];
    props.props.m_colour0 = sColour(0, 0, 0, 0);
    props.props.m_colour10 = sColour(0, 0, 0, 0);
    props.props.m_colour20 = sColour(0, 0, 0, 0);
    props.props.m_lightColour = sColour(0, 0, 0, 0);
    props.props.m_unknown40 = 0;
    props.props.m_blendMode = 1;
    material = gpRenderer->LoadMaterial(&props, 1);
    renderGroup = new cRenderGroup;
    int numIndices = init.numStars * 6;
    int numVertices = init.numStars * 4;
    renderGroup->SetMaterial(material);
    renderGroup->SetNumPrimitives(0);
    renderGroup->SetNumVertices(0);
    renderGroup->SetVertexBuffer(gpRenderer->CreateVertexBuffer(0xd, numVertices, 1, 1));
    renderGroup->SetPrimitiveBuffer(gpRenderer->CreatePrimitiveBuffer(PRIMITIVE_TYPE_0, numIndices));
    renderGroup->m_textureBlends.Clear();
    renderGroup->m_textureBlends.AddBlend(0, -1, 0, 0);
    renderGroup->SetFlag5(1);
    renderGroup->SetFlag6(1);
    cPrimitiveBuffer *primitives = renderGroup->GetPrimitiveBuffer();
    if (primitives->Open(0, numIndices, 1) == 1) {
        unsigned short *indices = (unsigned short *)cMemorySystem::GetMemorySys()->GetMemory(numIndices * 2, "Temp indices");
        unsigned short *p = indices;
        int base = 0;
        for (int i = 0; i < init.numStars; i++) {
            *p++ = base;
            *p++ = base + 1;
            *p++ = base + 2;
            *p++ = base + 1;
            *p++ = base + 3;
            *p++ = base + 2;
            base += 4;
        }
        primitives->AddIndices(indices, numIndices);
        cMemorySystem::GetMemorySys()->FreeMemory(indices);
        primitives->Close(1, 1);
    }
    colour = cBGRA(0, 0xb0, 0xff, 0);
    direction = Vector(1, 0, 0);
    spawnThreshold = 1.0f - init.rate / ((float)cAtomPhysics::PhysicsFPS * 0.25f);
    gpRenderer->FinaliseRenderGroup(*renderGroup);
}

#include "Random.h"
#include "FloatToInt.h"

// How far a star's height falls with the square of its distance [inferred].
const float StarDrop = -1.0f / 122880.0f;   // 0x005330d8

// [inferred] 0 up to `scale` through cRandqfloat::rand, the same helper as in Clouds.cpp: retail stores the
// scale after GetRandomWrapper (0x004799f7), so the stream is the last argument.
static inline float NonCriticalRand(float scale, cRandomWrapper *random)
{
    float value = scale * random->a1.rand();
    return value;
}

// cShootingStars::UpdateObject(float)  (OG 0x00479540, 0x54f; PS2 0x0036d060) -- move every live star on, lay its trail
// as a strip of four vertices bent down with the distance, and now and then send a free star off.
int cShootingStars::UpdateObject(float dt)
{
    int numVertices = 0;
    cShootingStar *freeStar = 0;
    cVertexBuffer *vertices = renderGroup->GetVertexBuffer();
    cTextureUV uv(0.0f, 0.0f);
    Vector vertex, side;

    vertices->SetDirectAccess(1);
    if (vertices->Open(0, 0, 1, 0) == 1) {
        vertices->SetVertex(0);
        int i;
        cShootingStar *star;
        for (i = 0, star = buffer; i < init.numStars; i++, star++) {
            if (~*(unsigned int *)&star->age & 0x80000000) {   // the sign bit clear: on its way
                Vector velocity = direction;
                star->age += cAtomPhysics::PhysicsDeltaMS;
                if (star->age < 250.0f) {
                    star->end.x += velocity.x * star->speed;
                    star->end.y += velocity.y * star->speed;
                    star->end.z += velocity.z * star->speed;
                }
                if (star->IsBurntOut() == 1) {
                    star->age = -1.0f;
                } else {
                    float fade;
                    if (star->age < 250.0f)
                        fade = 0.5f;
                    else
                        fade = (1250.0f - star->age) * 0.0005f;
                    colour.a = FloatToInt(fade * 255.0f);

                    // Half the trail's width, across the line of sight.
                    Vector toEye = star->start;
                    toEye *= -1.0f;
                    vertex = star->end;
                    vertex -= star->start;
                    side.CrossProduct(vertex, toEye);
                    side.Normalise();
                    side *= 5.0f;
                    float drop;

                    vertex = star->start;
                    drop = StarDrop * (vertex.z * vertex.z);
                    drop += StarDrop * (vertex.x * vertex.x);
                    vertex.y += drop;
                    vertex -= side;
                    vertices->SetVector(vertex);
                    vertices->SetColour(colour);
                    vertices->SetTextureCoord(0, uv);
                    vertices->SetNextVertex();

                    vertex = star->start;
                    drop = StarDrop * (vertex.z * vertex.z);
                    drop += StarDrop * (vertex.x * vertex.x);
                    vertex.y += drop;
                    vertex += side;
                    vertices->SetVector(vertex);
                    vertices->SetColour(colour);
                    vertices->SetTextureCoord(0, uv);
                    vertices->SetNextVertex();

                    vertex = star->end;
                    drop = StarDrop * (vertex.z * vertex.z);
                    drop += StarDrop * (vertex.x * vertex.x);
                    vertex.y += drop;
                    vertex -= side;
                    vertices->SetVector(vertex);
                    vertices->SetColour(colour);
                    vertices->SetTextureCoord(0, uv);
                    vertices->SetNextVertex();

                    vertex = star->end;
                    drop = StarDrop * (vertex.z * vertex.z);
                    drop += StarDrop * (vertex.x * vertex.x);
                    vertex.y += drop;
                    vertex += side;
                    vertices->SetVector(vertex);
                    vertices->SetColour(colour);
                    vertices->SetTextureCoord(0, uv);
                    vertices->SetNextVertex();
                    numVertices += 4;
                }
            } else {
                freeStar = star;
            }
        }
        vertices->Close(1);
    }
    vertices->SetDirectAccess(0);

    if (cRandomWrapper::GetRandomWrapper()->GetNonCriticalRandFloat() > spawnThreshold && freeStar != 0) {
        float speed = (1.0f / cAtomPhysics::PhysicsFPS * 1536.0f) * 4.0f;
        freeStar->age = 0.0f;
        freeStar->speed = cRandomWrapper::GetRandomWrapper()->GetNonCriticalRandFloat(speed * 0.75f, speed);
        float angle = NonCriticalRand(PI + PI, gRandom());
        float distance = cRandomWrapper::GetRandomWrapper()->GetNonCriticalRandFloat(1536.0f) + 3072.0f;
        freeStar->start.x = (float)Sin(angle) * distance;
        freeStar->start.z = (float)Cos(angle) * distance;
        freeStar->start.y = 1536.0f;
        freeStar->end = freeStar->start;
    }
    renderGroup->SetNumVertices(numVertices);
    renderGroup->SetNumPrimitives(numVertices >> 1);
    return 0;
}

// PC 0x00479ac0, PAL 0x0036d8c0. The sky stays centred on the camera.
void cShootingStars::RenderDirectly(void *)
{
    if (renderGroup->f0 > 0) {
        Quaternion identity(Vector(0.0f, 0.0f, 0.0f), 1.0f);
        gpRenderer->SetWorldMatrix(&identity, &gCurrentCamera->m_eyePos);
        gpRenderer->ProcessAndRenderGeometry(*renderGroup);
    }
}
