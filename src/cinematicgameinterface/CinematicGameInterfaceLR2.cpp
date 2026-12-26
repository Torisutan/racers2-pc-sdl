// CinematicGameInterfaceLR2.cpp — cCinematicGameInterfaceLR2, the LR2 game-side hooks the cinematic director calls to
// query the current viewport layout. Backend base. See the header.
//
// t1294: renamed from CinematicGameInterface.cpp [renamed-from]. This file IS the oracle compiland, so the old
// "PS2 twin CinematicGameInterfaceLR2.cpp" note is not a twin reference any more — it was this
// file's own name all along, recorded as if it named a different TU. The LR2 suffix is the only
// one in the 465-compiland set: it marks the single game-specific adapter in a cinematic family
// that is otherwise generic (CinematicCamera/Director/Operator/Spline), so it is load-bearing and
// must not be normalised away. The compiland's spelling is confirmed by a SYMBOL, not only by the
// map's `found in` column — `__sinit_CinematicGameInterfaceLR2.cpp` (tools/oracle_sinit_check.py).

#include "CinematicGameInterface.h"
#include "GameControl.h"   // gTheGameManager -- owns the sub-manager pointers (split-variable fix)
#include "MathsConstants.h"
#include "RaceStartConstants.h"
#include "MiniFigConstants.h"

// cCinematicGameInterfaceLR2::GetNumViewports()  (OG 0x0045c360, 0x10 bytes; PS2 0x279dc0) — 2 viewports in
// split-screen (race state table flag @*((int *)gpRaceData) == 1), otherwise 1. The OG compiles the ternary to
// the branchless dec/neg/sbb/add idiom.
int cCinematicGameInterfaceLR2::GetNumViewports()
{
    return (gpRaceData->m_mode == 1) ? 2 : 1;
}

// cCinematicGameInterfaceLR2::GetViewportCamera(int)  (OG 0x0045c370, 0x0b bytes; PS2 0x279de0) — the camera id
// bound to viewport `viewport`, read from the global per-viewport array.
cCamera *cCinematicGameInterfaceLR2::GetViewportCamera(int viewport)
{
    return gTheGameManager.m_cameras[viewport];
}

// cCinematicGameInterfaceLR2::cCinematicGameInterfaceLR2()  (OG 0x0045c330, 9 bytes; PS2 0x279d80) -- install the LR2
// vptr (the base ctor's store is dead). Defining it here also emits the vtable 0x00532488 and the compiler-generated
// ??_G 0x0045c340 (inline virtual dtor -> base dtor -> conditional delete) in this TU.
cCinematicGameInterfaceLR2::cCinematicGameInterfaceLR2()
{
}

#include "CinematicOperator.h"   // sCinematicShot + cCinematicOperator::m_ClearShot
#include "Random.h"              // cRandomWrapper::GetNonCriticalRandFloat (header inline)
#include "LegoRacer.h"           // cLegoRacer::GetCinematicInterestRating / m_playerSlot / m_mobile
#include "GenMobile.h"           // cGeneralMobile : cObject, cMobilePhysics -- the +0x58 base the target takes

// cCinematicGameInterfaceLR2::BuildShotList(int,int,sCinematicShot*)  (OG 0x0045c380, 0x10d; PS2 0x00279e00) --
// one candidate shot per racer, reset from the clear shot: its interest rating (the viewport's own racer is
// raised to at least 8), the racer's body as the target, a 7.5s end time and a 1.5s first band -- randomised
// by up to 3s unless the rating is 9. Returns the racer count; `max` is not consulted.
int cCinematicGameInterfaceLR2::BuildShotList(int viewport, int /*max*/, sCinematicShot *shots)
{
    float rnd = cRandomWrapper::GetRandomWrapper()->GetNonCriticalRandFloat() * 3.0f;
    for (int i = 0; i < gpRaceData->m_numRacers; i++) {
        cLegoRacer *racer = gpRaceData->m_racers[i];
        shots[i] = cCinematicOperator::m_ClearShot;
        int rating = racer->GetCinematicInterestRating();
        // Port: in a network race the car of the viewport is not the one with its number.
        const int own = gpRaceData->m_mode == 2 ? gpRaceData->m_players[racer->m_playerSlot].m_viewport : racer->m_playerSlot;
        if (viewport == own && rating < 8)
            rating = 8;
        // upcast to the vehicle's cMobilePhysics base (+0x58, null-checked); the outer cast stands in for the
        // not-yet-modelled `cMobilePhysics : cAtomPhysics` base (MobilePhysics.h:124).
        shots[i].target = (cAtomPhysics *)(cMobilePhysics *)racer->m_mobile;
        shots[i]._unk04 = rating;
        shots[i].endTime = 7.5f;
        if (rating == 9)
            shots[i].length = 1.5f;
        else
            shots[i].length = rnd + 1.5f;
    }
    return gpRaceData->m_numRacers;
}
