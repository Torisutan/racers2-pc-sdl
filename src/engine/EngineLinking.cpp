// EngineLinking.cpp -- ForceEngineObjectLinking(). PS2 twin: Engine Linking.cpp (LR2.MAP, 0x00265d90).
// Node from the AppMainLoop frame-refresh init-walk: FUN_004a3580 calls ForceEngineObjectLinking (FUN_004e7080)
// after the per-object refresh. The function anchors one global object (DontUnlinkMe, which is ICF-folded to
// the shared empty stub 0x479030 on PC) then makes one virtual call (cClassRegistration slot 2, byte 8) through each
// LR2.MAP-named pRegisterX registration pointer in the OG call order, which forces every registration
// object to be linked in. Each pointer is declared in its own compiland's header.
#include "ClassRegistration.h"
#include "cSound.h"
#include "LoadWorld.h"
#include "Spinner.h"
#include "Splines.h"
#include "SplineLinker.h"
#include "SpotLightLinker.h"
#include "SplineSkeleton.h"
#include "Water.h"
#include "Waterfalls.h"
#include "WaterCourses.h"
#include "SurfaceManager.h"
#include "Lighting.h"
#include "GenMobile.h"
#include "GenStatic.h"
#include "Skybox.h"
#include "Skeleton.h"
#include "CheckPoint.h"
#include "Wheel.h"
#include "Sea.h"
#include "Lightning.h"
#include "MathsConstants.h"

// cObject::DontUnlinkMe() -- non-virtual, empty on PC (ICF-folded to the shared stub FUN_00479030). Called on
// the engine's persistent anchor object so the relink pass does not tear it down. cObject is the spine base.
#include "Object.h"
// The anchored object at 0x0067a318 IS the particle-manager singleton -- ORACLE-ATTESTED: LR2.MAP has
// `gParticleManager (object,global) found in Particles.cpp`, and our name already matches the oracle's
// exactly. This TU used to declare its own `cObject gEngineLinkAnchor` for the same address, which -- a
// different name AND a different type -- made it a second symbol for one object. Collapsed 2026-07-30.
// The cast keeps the emitted shape identical: `mov ecx, offset gParticleManager` either way.
#include "Particles.h"   // cParticleManager + gParticleManager @0x0067a318 (OBJECT, not a pointer)


// ForceEngineObjectLinking()  (OG FUN_004e7080, PS2 0x00265d90) -- relink all engine-side objects.
void ForceEngineObjectLinking()
{
    ((cObject *)&gParticleManager)->DontUnlinkMe();
    pRegisterLayerManager->GetVersionNum();
    pRegisterSpinner->GetVersionNum();
    pRegisterSpline->GetVersionNum();
    pRegisterSplineLinker->GetVersionNum();
    pRegisterSpotLightLinker->GetVersionNum();
    pRegisterSplineSkeleton->GetVersionNum();
    pRegisterWaterSheet->GetVersionNum();
    pRegisterWaterFall->GetVersionNum();
    pRegisterWaterCourse->GetVersionNum();
    pRegisterSurfaceManager->GetVersionNum();
    pRegisterLightDir->GetVersionNum();
    pRegisterLightSpot->GetVersionNum();
    pRegisterLightPoint->GetVersionNum();
    pRegisterModelAndSpotLight->GetVersionNum();
    pRegisterSound->GetVersionNum();
    pRegisterGenMobile->GetVersionNum();
    pRegisterGenStatic->GetVersionNum();
    pRegisterMergedGenStatic->GetVersionNum();
    pRegisterSkyBox->GetVersionNum();
    pRegisterSkeleton->GetVersionNum();
    pRegisterCheckPoint->GetVersionNum();
    pRegisterCheckPointSupervisor->GetVersionNum();
    pRegisterWheel->GetVersionNum();
    pRegisterSea->GetVersionNum();
    pRegisterLightning->GetVersionNum();
}
