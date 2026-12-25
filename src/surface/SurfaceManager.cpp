// Physical Surface Properties.cpp
#include "SurfaceManager.h"
#include "MathsConstants.h"

cSurfaceManagerBase *cSurfaceManagerBase::pSurfaceManager; // 0x006843dc

// 0x004e7de0, PAL 0x0032efb0
sPhysicalSurfaceProps *cSurfaceManager::GetpSurface(int index)
{
    return &m_data.surfaces[index];
}

// 0x004e7e80, PAL 0x0032f0a0
int cSurfaceManager::GetObjectSize()
{
    return sizeof(*this);
}

// 0x004e7ec0, PAL 0x0032efd0. Both builds retain the same two single-precision coefficients.
void cSurfaceManager::CheatMode_RallySurfaces()
{
    for (int i = 0; i < sSurfaceManagerData::SurfaceCount; ++i) {
        float grip = m_data.surfaces[i].m_f00;
        m_data.surfaces[i].m_f00 = grip * (3.1250002f * grip - 2.1250002f);
    }
}

// The registry initializer at 0x004e7e00 calls cClassRegistration with this object.
cRegisterSurfaceManager RegisterSurfaceManager;   // 0x006843c0
cClassRegistration *pRegisterSurfaceManager = &RegisterSurfaceManager;   // 0x0054af40

// 0x004e7e20, PAL 0x0032f120
void *cRegisterSurfaceManager::MakeGameObj(int, void *initData)
{
    return new cSurfaceManager((sInitSurfaceManager *)initData);
}
