#ifndef LR2_SECONDARYEFFECTSMANAGER_H
#define LR2_SECONDARYEFFECTSMANAGER_H
#include "LayoutCheck.h"

#include "Object.h"

struct cEffectScreenFades;

// PAL cGameManager::InitialiseObject copies the control word and both String24s.
struct sInitSecondaryEffectsManager : sInitCObject {
    sInitSecondaryEffectsManager(const sInitCObject &base) : sInitCObject(base) {}
};

class cSecondaryEffectsManager : public cObject {
public:
    cSecondaryEffectsManager(sInitSecondaryEffectsManager *init);
    virtual ~cSecondaryEffectsManager();

    // PC vtable 0x00533024, PAL 0x003a09b0.
    virtual void InitialiseObject();             // InitialiseObject
    virtual int ReInitialisable() { return 0; } // ReInitialisable
    virtual int UpdateObject(float dt);      // UpdateObject
    virtual void ShutDownObject();             // ShutDownObject
    virtual void Render();            // Render

    cEffectScreenFades *m_effect;        // +0x58 [inferred member name]
};

LR2_CHECK(sizeof(cSecondaryEffectsManager) == 0x5c);

#endif // LR2_SECONDARYEFFECTSMANAGER_H
