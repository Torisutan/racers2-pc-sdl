// Layers.cpp -- cLayerManager and its entry in the class registry. PS2 twin Layers.cpp.
// cRegisterLayerManager::MakeGameObj 0x004e6510 is a shared inline (LR2.MAP: multidef) and stands in LoadWorld.cpp.
#include "LoadWorld.h"   // cLayerManager, cLayerMask, String24
#include "MathsConstants.h"   // its 2*PI is set up at 0x004e64d0
#include <string.h>
#pragma intrinsic(strcmp, memcpy)

// cRegisterLayerManager::cRegisterLayerManager()  (OG 0x004e64f0) -- puts the class in the registry.
inline cRegisterLayerManager::cRegisterLayerManager()
    : cClassRegistration((char *)"cLayerManager")
{
}

static cRegisterLayerManager gRegisterLayerManager;   // 0x0067dd20  LR2.MAP name (owner ruling 21.12)
cClassRegistration *pRegisterLayerManager = &gRegisterLayerManager;   // 0x0054af24

// cLayerManager::cLayerManager(sInitLayerManager*)  (OG 0x004e6540, 0xbb bytes; PS2 0x002ca260)
cLayerManager::cLayerManager(sInitLayerManager *init)
    : cObject(9, init, 0)
{
    for (int i = 0; i < 10; i++) {
        m_layerMasks[i] = init->layerMasks[i];
        m_layerNames[i] = init->layerNames[i];
    }
}

// cLayerManager::GetLayerMask(const String24&, cLayerMask&)  (OG 0x004e6610, 0x7c bytes) — linear-scan the 10
// named layer records (name @+0x198, stride 0x18) for a name match (inline strcmp); on a hit, copy that layer's
// 0x20-byte mask (@+0x58 + i*0x20) into `out` and return 1; else return 0.
int cLayerManager::GetLayerMask(const String24 &name, cLayerMask &out)
{
    for (int i = 0; i < 10; i++) {
        if (strcmp(m_layerNames[i].d, name.d) == 0) {
            out = m_layerMasks[i];
            return 1;
        }
    }
    return 0;
}
