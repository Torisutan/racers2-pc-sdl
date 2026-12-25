// Secondary Effects Manager.cpp
#include "SecondaryEffectsManager.h"
#include "ScreenFades.h"
#include "MathsConstants.h"

// 0x00478f30, PAL 0x0035d990
cSecondaryEffectsManager::cSecondaryEffectsManager(sInitSecondaryEffectsManager *init)
    : cObject(9, init, 0)
{
}

// 0x00478f80, PAL 0x0035da10. MSVC emits the deleting destructor at 0x00478f60.
cSecondaryEffectsManager::~cSecondaryEffectsManager()
{
}

// 0x00478f90, PAL 0x0035da70
void cSecondaryEffectsManager::InitialiseObject()
{
    cObject::InitialiseObject();
    m_effect = new cEffectScreenFades;
    m_effect->Initialise();
}

// 0x00478fe0, PAL 0x0035dac0
void cSecondaryEffectsManager::ShutDownObject()
{
    m_effect->Shutdown();
    if (m_effect != 0)
        delete m_effect;
    cObject::ShutDownObject();
}

// 0x00479010, PAL 0x0035db10
int cSecondaryEffectsManager::UpdateObject(float dt)
{
    m_effect->Update(dt);
    return 1;
}

// Render, PAL 0x0035db30. The PC shares the empty body at 0x00479030.
void cSecondaryEffectsManager::Render()
{
}
