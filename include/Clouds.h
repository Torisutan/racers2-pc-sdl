#ifndef LR2_CLOUDS_H
#define LR2_CLOUDS_H
#include "LayoutCheck.h"

#include "Object.h"   // cObject spine -- the real base teardown (cObject::ShutDownObject 0x004a2fe0)

// Clouds.cpp — cClouds object-registry factory (PS2 twin Clouds.cpp / cRegisterClouds). cRegisterClouds::MakeGameObj
// correlated to the PS2 factory by unique object size 0x1e8. Backend base.
#include "Renderer.h"   // cRenderer::UnloadTexture (0x4c0ee0)
#include "Maths.h"      // Vector

#include "PolygonVertex.h"

#include "InitCObject.h"
#include "ObjectControlWord.h"   // cObjectControl
#include "FileName.h"

// The clouds of a world, in three layers. Field names [inferred] from cClouds::InitialiseObject 0x0046aab0, which
// reads every one of them except m_unk64.
struct sInitClouds : sInitCObject {
    int       m_layerClouds[3];    // +0x034  clouds in each layer
    float     m_layerSpeed[3];     // +0x040  speed along the wind, plus up to a quarter
    float     m_layerHeight[3];    // +0x04c
    float     m_maxWidth;          // +0x058
    float     m_maxHeight;         // +0x05c
    float     m_halfWidth;         // +0x060  clouds wrap within [-m_halfWidth, +m_halfWidth] on x/z
    int       m_unk64[3];          // +0x064  not read
    sFileName m_textures[2];       // +0x070  0x004a2360 constructs both
    int       m_additive;          // +0x170
    float     m_layerOpacity[3];   // +0x174

    sInitClouds() : sInitCObject(cObjectControl(0, 0, 0, 0, 0, 0, 0, 0, 0, 0), String24("NoName"), String24("")) {}
};
LR2_CHECK(sizeof(sInitClouds) == 0x180);
// [inferred] quad member of cCloud. PC InitialiseObject 0x0046aba2
// calls its ctor on cloud+0x24, advancing each cloud by 0x94.
// PAL cCloud ctor 0x002f5930 inlines this member's construction.
struct sCloudQuad {
    sCloudQuad();              // 0x0046ae60
    int m_kind;               // +0x00, constructed as 2
    int m_mode;               // +0x04
    unsigned short m_flags;   // +0x08, constructed as 0
    unsigned short m_unk0a;   // +0x0a
    int m_texture;            // +0x0c
    cPolygonVertex m_vertices[4]; // +0x10
    // [inferred names] The same stores as sRenderQuad's; the PS2 hands the colour on by value and builds a texture rectangle.
    void SetTexture(const cTextureRect &rect)
    {
        m_texture = rect.m_handle;
        m_vertices[0].m_uv[0].u = rect.m_uv[0].u;
        m_vertices[1].m_uv[0].u = rect.m_uv[1].u;
        m_vertices[2].m_uv[0].u = rect.m_uv[0].u;
        m_vertices[3].m_uv[0].u = rect.m_uv[1].u;
        m_vertices[0].m_uv[0].v = rect.m_uv[0].v;
        m_vertices[1].m_uv[0].v = rect.m_uv[0].v;
        m_vertices[2].m_uv[0].v = rect.m_uv[1].v;
        m_vertices[3].m_uv[0].v = rect.m_uv[1].v;
    }
    void SetColour(cBGRA colour)
    {
        m_vertices[0].m_colour = colour;
        m_vertices[1].m_colour = colour;
        m_vertices[2].m_colour = colour;
        m_vertices[3].m_colour = colour;
    }
};
LR2_CHECK(sizeof(sCloudQuad) == 0x70);

// PAL cCloud; field names [inferred] from PC/PAL InitialiseObject/UpdateObject.
struct cCloud {
    float m_width;             // +0x00
    float m_height;            // +0x04
    float m_layer;             // +0x08
    Vector m_pos;              // +0x0c
    Vector m_vel;              // +0x18
    sCloudQuad m_quad;         // +0x24
};

struct cClouds : cObject {
    sInitClouds m_init;           // +0x58  copied by the constructor 0x0046a940
    cCloud *m_clouds;             // +0x1d8  cloud record array (freed on shutdown)
    int     m_numClouds;          // +0x1dc
    int     tex1e0;               // +0x1e0  texture handle
    int     tex1e4;               // +0x1e4  texture handle
    cClouds(sInitClouds &init);   // 0x0046a940
    // 0x0046af00 (slot 6; PS2 UpdateObject__7cCloudsFf 0x2f59f0) -- drift every cloud record by its velocity
    // and wrap x/z back into [-halfWidth, +halfWidth]. Always returns 0.
    int  UpdateObject(float dt);  // 0x0046af00
    void InitialiseObject();      // 0x0046aab0 (PS2 0x2f5470)
    void ShutDownObject();        // 0x46aea0
    virtual int ReInitialisable() { return 0; }   // slot 5, 0x00403910 (folded)
    void Render();                // 0x0046afd0 (PS2 0x2f5ae0)
    virtual ~cClouds();           // 0x46aaa0 (+ compiler-generated ??_G 0x46aa80; vtable 0x005329ac)
};
LR2_CHECK((unsigned)&((cClouds *)0)->m_init.m_halfWidth == 0xb8);
LR2_CHECK(sizeof(cClouds) == 0x1e8);
LR2_CHECK(sizeof(cCloud) == 0x94);
#include "ClassRegistration.h"   // cClassRegistration base + its ctor 0x004bd200 (declared-only)

// cRegisterClouds derives from cClassRegistration: its file-scope initializer 0x0046b2a0 runs the base
// ctor with the name "cClouds" (@0x00546fbc) and then overwrites the base vtable with its own
// (0x00532a08). The registry object itself is gRegisterClouds @0x00571640.
struct cRegisterClouds : cClassRegistration {
    cRegisterClouds();                                // 0x0046b2a0  the file-scope initializer
    void *MakeGameObj(int version, void *initData);   // 0x46b2c0  new(0x1e8) + cClouds ctor
};

// The registry's compiler-emitted vtable: an address claim only (reloc_target_check); no slots read.
extern int cRegisterClouds_vt;   // 0x00532a08

// Registration pointer(s) the engine/game link pass calls GetVersionNum (vtable slot 2) through.
// NAMES ATTESTED: LR2.MAP .sdata pRegisterX; PC slot value read from the image = &gRegisterX.
extern cClassRegistration *pRegisterClouds;   // 0x00546fb8  (Clouds.cpp)

#endif // LR2_CLOUDS_H
