// Skybox.cpp
#include "Skybox.h"
#include "Renderer.h"
#include "RenderObject.h"
#include "ClassRegistration.h"
#include "MathsConstants.h"
#include "Models.h"
#include "RenderGroup.h"
#include "VertexBuffer.h"
#include "Textures.h"
#include <string.h>

void *operator new(unsigned int size);   // 0x004a4190

// 0x004e8ea0, PAL __ct__7cSkyBoxFP11sInitSkyBox (inlined there into the factory).
cSkyBox::cSkyBox(sInitSkyBox *init)
    : cObject(2, init, 0), m_texture(-1)
{
    if (m_State.GetEditorSleepAll() == 0)
        gpRenderer->SetSkyBoxClearsZBuffer(1);
    CreateRenderObject(init->modelFile, &Vector(0.0f, 0.0f, 0.0f), &Quaternion(Vector(0.0f, 0.0f, 0.0f), 1.0f), 1);
}

// 0x004e8f80, PAL 0x003027f0. Slot 41 controls whether the sky clears depth.
cSkyBox::~cSkyBox()
{
    if (m_State.GetEditorSleepAll() == 0)
        gpRenderer->SetSkyBoxClearsZBuffer(0);
    DeleteRenderObject();
}

#define MAX(a, b) ((a) > (b) ? (a) : (b))   // [inferred] the larger value is worked out twice at 0x004e90eb

// 0x004e8fc0, PAL 0x00302890. Scale the sky to the far plane and find the image its environment map comes from.
void cSkyBox::InitialiseObject()
{
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    int i;
    m_renderObject->Initialise();
    cObject::InitialiseObject();
    cModel *model = m_renderObject->m_model;
    cVertexBuffer *vertices = model->GetRenderGroups(1)->fc;
    int numGroups = model->GetNumRenderGroups(1);
    if (vertices->Open(0, 0, 0, 0) == 1) {
        vertices->SetVertex(0);
        for (i = 0; i < vertices->GetNumVertices(); i++) {
            Vector *vertex = vertices->GetVector();
            if (x < vertex->x)
                x = vertex->x;
            if (y < vertex->y)
                y = vertex->y;
            if (z < vertex->z)
                z = vertex->z;
            vertices->SetNextVertex();
        }
        vertices->Close(0);
    }
    float scale = 3932.16f / MAX(MAX(x, y), z);
    for (int group = 0; group < numGroups; group++) {
        vertices = model->GetRenderGroups(1)[group].fc;
        if (vertices->Open(0, 0, 0, 0) == 1) {
            vertices->SetVertex(0);
            for (i = 0; i < vertices->GetNumVertices(); i++) {
                *vertices->GetVector() *= scale;
                vertices->SetNextVertex();
            }
            vertices->Close(1);
        }
    }
    for (int texture = 0; texture < model->m_resources.m_numTextures; texture++) {
        static char *pSuffixes[6] = { "_RT.TGA", "_LF.TGA", "_DN.TGA", "_UP.TGA", "_BK.TGA", "_FR.TGA" };   // 0x0054afdc
        cTexture *tex = gpRenderer->GetTexture(model->m_resources.GetTexture(texture));
        if (tex != 0) {
            char *name = tex->m_name;
            int len = strlen(name);
            name += len;
            if (len > 7) {
                int side;
                for (side = 0; side < 6; side++) {
                    if (strcmp(name - 7, pSuffixes[side]) == 0) {
                        char fileName[128];
                        strcpy(fileName, name - len);
                        strcpy(&fileName[len - 7], ".TGA");
                        m_texture = gpRenderer->LoadTexture(fileName, 0, -1, 1, 1);
                        break;
                    }
                }
                if (side < 6)
                    break;
            }
        }
    }
    gpRenderer->SetDefaultEnvironmentMap(model->m_resources, m_texture);
}

// 0x004e9360, PAL 0x00302da0, cSkyBox::ShutDownObject.
void cSkyBox::ShutDownObject()
{
    gpRenderer->UnloadTexture(m_texture, 1);
    cObject::ShutDownObject();
    m_renderObject->ShutDown();
}

// 0x004e9390, PAL 0x00302de0.
void cSkyBox::SetPosition(const Vector &pos)
{
    m_renderObject->SetPosition(pos);
}

struct cRegisterSkyBox : cClassRegistration {
    cRegisterSkyBox() : cClassRegistration("cSkyBox") {}
    virtual void *MakeGameObj(int version, void *initData);
};

// 0x004e93b0, PAL __sinit_Skybox.cpp 0x00396080.
cRegisterSkyBox gRegisterSkyBox;   // 0x006844e0
cClassRegistration *pRegisterSkyBox = &gRegisterSkyBox;   // 0x0054aff4

// 0x004e93d0, PAL 0x00302e00. The PAL compiler inlines the cSkyBox constructor here.
void *cRegisterSkyBox::MakeGameObj(int version, void *initData)
{
    return new cSkyBox((sInitSkyBox *)initData);
}
