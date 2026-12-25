// AVI video textures of the PC renderer (file name [inferred]). Its .obj is 0x004ea420..0x004ea522: opened by its
// start-up code after the last function of VertexBuffers.cpp, closed by the next start-up code at 0x004ea530.
#include <string.h>
#include "Textures.h"
#include "PS2Renderer.h"
#include "MathsConstants.h"

int cAVIVideoFile::Initialise(const char *name)
{
    strcpy(m_name, name);
    field4 = (short)gpRenderer->LoadTexture("", 0, 0, 0, 0);
    return 1;
}

int cAVIVideoFile::Load()
{
    return 1;
}

void cAVIVideoFile::Update()
{
}

// OG 0x004ea440
void cAVIVideoFile::Remove()
{
    gpRenderer->UnloadTexture(field4, 0);
}

int cAVIVideoFile::IsAnimated()
{
    return 1;
}

// OG 0x004ea460: like cRenderer::CreateMultiFrameTexture
cAVIVideoFile *cPS2Renderer::CreateAVIVideoFile(char *name, int load)
{
    for (int i = 0; i < 4; i++)
        if (videoFiles[i].IsInUse() && strcmp(name, videoFiles[i].m_name) == 0)
            return videoFiles + i;
    for (int j = 0; j < 4; j++) {
        if (!videoFiles[j].IsInUse()) {
            cAVIVideoFile *file = &videoFiles[j];
            file->m_inUse = 1;
            file->m_delayedLoad = 1;
            file->Initialise(name);
            if (load)
                file->Load();
            return file;
        }
    }
    return 0;
}
