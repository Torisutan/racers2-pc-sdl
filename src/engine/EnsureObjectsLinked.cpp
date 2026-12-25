// EnsureObjectsLinked.cpp -- ForceGameObjectLinking(). PS2 twin: Ensure Objects Linked.cpp (LR2.MAP, 0x00269e40).
// Node from the AppMainLoop frame-refresh init-walk: FUN_004a3580 calls ForceGameObjectLinking (FUN_0049a490)
// right after ForceEngineObjectLinking. Same shape as its engine sibling: anchor one persistent object via
// DontUnlinkMe (ICF-folded to the shared empty stub 0x479030 on PC), then make one virtual call (cClassRegistration slot 2,
// byte 8) through each LR2.MAP-named registration pointer (pRegisterX / pXAIObj) in the OG call order.

#include "ClassRegistration.h"
#include "BergAI.h"
#include "BonusAIObject.h"
#include "CarAI.h"
#include "MechAI.h"
#include "CinematicCamera.h"
#include "ScriptTrigger.h"
#include "HudMap.h"
#include "AwardDisplay.h"
#include "GoldenBrick.h"
#include "Sunshine.h"
#include "Rain.h"
#include "Snow.h"
#include "Clouds.h"
#include "LegoTerrain.h"
#include "StomperMech.h"
#include "BonusPickups.h"
#include "ThePits.h"
#include "CDFMiniFigs.h"
#include "Geyser.h"
#include "FireWorks.h"
#include "ThrusterMobile.h"
#include "cFlare.h"
#include "Laser.h"
#include "ReverbArea.h"
#include "BonusVortex.h"
#include "BoulderSpitter.h"
#include "ShootingStars.h"
#include "Object.h"                // cObject spine base (DontUnlinkMe = FUN_00479030, ICF-folded stub)
#include "MathsConstants.h"
// The anchored object at 0x005543f8 IS the game-manager singleton (GameControl.h). This TU used to
// declare its own `cObject gGameLinkAnchor` for the same address -- different name AND type, so a second
// symbol for one object. Collapsed 2026-07-30. The cast keeps the emitted shape: `mov ecx, offset <it>`.
#include "GameControl.h"   // cGameManager + gTheGameManager @0x005543f8 (OBJECT, not a pointer)


// ForceGameObjectLinking()  (OG FUN_0049a490, PS2 0x00269e40) -- relink all game-side objects.
void ForceGameObjectLinking()
{
    ((cObject *)&gTheGameManager)->DontUnlinkMe();
    pCarAIObj->GetVersionNum();
    pBonusAIObj->GetVersionNum();
    pRegisterMapMarker->GetVersionNum();
    pRegisterCamera->GetVersionNum();
    pRegisterCameraTarget->GetVersionNum();
    pRegisterAwardDisplay->GetVersionNum();
    pRegisterGoldenBrick->GetVersionNum();
    pRegisterScriptTrigger->GetVersionNum();
    pRegisterSunFlare->GetVersionNum();
    pRegisterWorldRain->GetVersionNum();
    pRegisterWorldSnow->GetVersionNum();
    pRegisterClouds->GetVersionNum();
    pRegisterLegoTerrain->GetVersionNum();
    pRegisterLegoStomperMech->GetVersionNum();
    pRegisterBonusPickup->GetVersionNum();
    pRegisterThePits->GetVersionNum();
    pRegisterMiniFig->GetVersionNum();
    pMechAIObj->GetVersionNum();
    pBergAIObj->GetVersionNum();
    pRegisterGeyser->GetVersionNum();
    pRegisterFireWork->GetVersionNum();
    pRegisterThrusterMobile->GetVersionNum();
    pRegisterReverbArea->GetVersionNum();
    pRegisterReverbGateway->GetVersionNum();
    pRegisterFlare->GetVersionNum();
    pRegisterFlareCircle->GetVersionNum();
    pRegisterLaser->GetVersionNum();
    pRegisterReverbInit->GetVersionNum();
    pRegisterBonusVortex->GetVersionNum();
    pRegisterBoulderSpitter->GetVersionNum();
    pRegisterShootingStars->GetVersionNum();
}
