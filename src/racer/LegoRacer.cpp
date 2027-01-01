// Lego Racer.cpp — cLegoRacer (the player/AI racer game object; cLegoCar subclass). PS2 twin: Lego Racer.cpp /
// cLegoRacer (LR2.MAP). PC cluster ~0x44a400-0x44ad40. Accessors below are map-named by exact behavioral
// fingerprint against the PS2 cLegoRacer inventory (per-method HIGH); the two SetForced* setters have no PS2
// symbol (inlined on PS2) but write the exact fields their ResetForced* counterparts clear — [inferred].
//
// Fields: control mode @+0x68; control-data blocks @+0xb0/+0xc4, edge-control blocks @+0xb4/+0xc8;
// forced-texture @+0x1c4/+0x1c8, forced-material @+0x1cc.

// cLegoRacer (flat) + cLegoRacerVT (primary-vtable placeholder view) — the spine types.
#include "FloatBits.h"
#include "LegoRacer.h"
#include "FMemcpy.h"   // fmemcpy (GhostLapChecker copies the whole record buffer)
#include "CollisionSystem.h"
#include "GameControl.h"    // g_controlInterface @0x0054a330 + cGameManager::UnassignController
#include "ControlGeneric.h"  // cController::GetRealDevice (0x004b7dd0)
#include "WeaponsManager.h"   // cWeaponsManager::DoesRacerHaveAWeapon (0x490130) + g_weaponsManager @0x5544a4
#include "SoundInterface.h"   // cSoundInterface::GetSoundSystem + StopSound (slot 15) — RemoveSounds
#include "LegoWeapon.h"       // cLegoWeapon::m_kind (+0x180) -- GetCinematicInterestRating / IsStealthy
#include "SoundEffect.h"      // cSoundEffect::StartSound (PlaySound)
#include "InitSoundEffect.h"
#include "RaceData.h"
#include "MathsConstants.h"
#include "RaceStartConstants.h"
#include "MiniFigConstants.h"

// The AI supervisor (declared-only): reachable via cLegoRacer+0x88.
#include "AISystem.h"   // cAISupervisor spine (SetAIObjectSleeping/ChangeRegisteredObject)
#include "CarAI.h"      // cLegoAIObject fields copied by UpdateObject
#include "GenMobile.h"  // cMobilePhysics secondary-base accessors
#include "ControlInterface.h" // ReadController on the race input path
// The checkpoint supervisor (declared-only) — held at +0x64 of g_raceMgr @0x00554474, NOT of the 0x00554478 slot (that is the cBattleManager singleton).
#include "CheckPoint.h"   // cCheckPointSupervisor spine (ChangeRegisteredObject)
#include "RaceControl.h"   // g_raceMgr @0x00554474
#include "Textures.h"        // cMaterialProps
#include "MobilePhysics.h"   // cAtomPhysics::PhysicsDeltaTime @0x005790d0 (the physics tick length)
#include <iterator>      // std::size

float cLegoRacer::m_CDMutedForFanfare;   // 0x0056ec44
float cLegoRacer::m_CDOrigVolBeforeMute;   // 0x0056ec48
const cLegoRacer *cLegoRacer::m_CDMuteLastRacer;   // 0x0056ec4c


// cLegoRacer::BeginCutScene() — OG 0x44a4c0. Save the control mode@+0xdc into +0xe0, then force mode 5 (cutscene).
void cLegoRacer::BeginCutScene()
{
    int old = m_cameraMode;
    m_cameraMode = 5;
    m_savedCameraMode = old;
}

// cLegoRacer::EndCutScene() — OG 0x44a4e0. Restore the saved control mode from +0xe0.
void cLegoRacer::EndCutScene() { m_cameraMode = m_savedCameraMode; }

// cLegoRacer::cLegoRacer(sInitLegoRacer *)  (OG 0x004484b0, 0x293 bytes; PS2 0x002887e0) -- the real AI object's name
// replaces "cINVALIDAIObject" when the race registers one.
cLegoRacer::cLegoRacer(sInitLegoRacer *init)
    : cObject(9, init, 0), m_playerSlot(init->playerIndex), m_networkPlayerId(init->unk38), m_i64(init->racerKind),
      m_racerControl(init->control), m_raceResult(init->control), m_f70(0.0f), m_f74(init->upgrades[0]),
      m_f78(init->upgrades[1]), m_cornerSpeedBias(init->upgrades[2]), m_i80(1), m_fadeCamera(0), m_aiSupervisor(0),
      m_obj8c(0), m_camera(init->camera), m_camOneShot(0), m_flags(0), m_gripLoss(0.0f), m_checkPointInfo(0),
      m_startLinePower(0.0f), m_driveAndBrakeScale(1.0f), m_seatOffset(0.0f, 0.0f, 0.0f),
      m_seatOrient(Vector(0.0f, 0.0f, 0.0f), 1.0f), m_position(0.0f, 0.0f, 0.0f),
      m_orientation(Vector(0.0f, 0.0f, 0.0f), 1.0f), m_rage(0.0f), m_rageStrength(0.0f), m_rageRequest(0.0f),
      m_shieldTexture(-1), m_cutCamState(1), m_cutCamCounter(0), m_forcedTexture(-1, -1, 0x0f, 3)
{
    m_seatOrient.Normalise();
    m_i60 = (m_playerSlot + 8) << 7;
    {
        static char defaultAIName[] = "cINVALIDAIObject";   // LR2.MAP, a function static
        String24 aiName(defaultAIName);
        m_aiName = aiName;
    }
    for (int i = 0; i < 6; i++)
        m_sounds[i] = 0;
}

// cControlData::SetAxis(int, float)  (OG 0x00448750, 0x4a; PS2 0x002091b0): header inline in ControlData.h; the constructor
// above calls it, so this file keeps the copy.

// cLegoRacer::GetControlData(int) — OG 0x44a4f0. Pick the primary control block: +0xb0 unless (edge==0 and
// the control mode@+0x68 is neither 1 nor 3), in which case +0xc4.
cControlData *cLegoRacer::GetControlData(int edge)
{
    if (edge == 0) {
        int mode = m_racerControl;
        if (mode != 1 && mode != 3)
            return &m_aiControl;
    }
    return &m_playerControl;
}

// cLegoRacer::GetEdgeControlData(int) — OG 0x44a520. Same selection, edge blocks @+0xb4 / +0xc8.
sEdgeControlData *cLegoRacer::GetEdgeControlData(int edge)
{
    if (edge == 0) {
        int mode = m_racerControl;
        if (mode != 1 && mode != 3)
            return &m_aiEdge;
    }
    return &m_playerEdge;
}

// cLegoRacer::FreezePlayer(int) — OG 0x4496a0. Freeze (or unfreeze) the racer's physics via three of its own
// virtuals: only when freezing, call +0x78; then always +0x7c(freeze) and +0x74(freeze).
void cLegoRacer::FreezePlayer(int freeze)
{
    if (freeze) KillPlayerMotion();
    SetIgnorePlayerInputs(freeze);
    StopPlayerMoving(freeze);
}

// cLegoRacer::ChangeCurrentMobile(from,to) — OG 0x4496d0. Outside game mode 3, re-register the racer's mobile
// with the AI supervisor (@+0x88), and in mode 4 with the checkpoint supervisor; then point +0x1e8 at `to`.
//
// PS2 0x289fd0 shape: one shared m_mobile store after the mode-gated re-registrations (the old early-return
// copy was the "register-coloring floor"); the checkpoint supervisor is cRaceManager::m_checkPoints.
void cLegoRacer::ChangeCurrentMobile(cGeneralMobile *from, cGeneralMobile *to)
{
    if (gTheGameManager.m_gameMode != 3) {
        m_aiSupervisor->ChangeRegisteredObject(from, to);
        if (gTheGameManager.m_gameMode == 4)
            gTheGameManager.m_raceMgr->m_checkPoints->ChangeRegisteredObject(from, to);
    }
    m_mobile = to;
}

// cLegoRacer::SetIgnoreControllerInputs(int) — OG 0x44a550. Set/clear flag-bit0 @+0xd8; unless the game mode
// (@0x554450) is 3, sleep/wake this racer's AI object via the AI supervisor@+0x88 on the mobile@+0x1e8.
void cLegoRacer::SetIgnoreControllerInputs(int ignore)
{
    if (ignore) m_flags |= 1; else m_flags &= ~1u;
    if (gTheGameManager.m_gameMode != 3) {
        cAISupervisor *ai = m_aiSupervisor;
        ai->SetAIObjectSleeping(m_mobile, ignore);
    }
}

#include "CarAI.h"   // cLegoAIObject: SwitchingToAIControl (slot 22) / StartSequenceInitiated (slot 23)

// cLegoRacer::SetRacerControl(int)  (OG 0x449640, 0x52; PS2 SetRacerControl__10cLegoRacerFi 0x289ed0) -- on
// the transition INTO AI control (mode +0x68 becomes 2), hand the racer's mobile (+0x1e8) to the AI supervisor
// (+0x88) and kick its AI object (slot 22). Store the new mode, then unless the game mode (@0x554450) is 3,
// wake the AI object (SetAIObjectSleeping 0).
void cLegoRacer::SetRacerControl(int mode)
{
    if (m_racerControl != 2 && mode == 2) {
        cAISupervisor *ai = m_aiSupervisor;
        cLegoAIObject *obj = (cLegoAIObject *)ai->GetAIObject(m_mobile);
        obj->SwitchingToAIControl();
    }
    m_racerControl = mode;
    if (gTheGameManager.m_gameMode != 3) {
        cAISupervisor *ai = m_aiSupervisor;
        ai->SetAIObjectSleeping(m_mobile, 0);
    }
}

// cLegoRacer::SetForcedTexture(...) [inferred] — OG 0x44ace0. Copy a 2-int texture override to +0x1c4/+0x1c8.
void cLegoRacer::SetForcedTexture(const cTextureBlend &texture)
{
    m_forcedTexture.m_mapType = texture.m_mapType;
    m_forcedTexture.m_state = texture.m_state;
}

// cLegoRacer::SetForcedMaterial(int) [inferred] — OG 0x44ad00. Store the material override @+0x1cc.
void cLegoRacer::SetForcedMaterial(int material) { m_forcedMaterial = material; }

// cLegoRacer::ResetForcedTexture() — OG 0x44ad10. Clear the forced texture (@+0x1c4 int, @+0x1c8 word) to -1.
void cLegoRacer::ResetForcedTexture()
{
    m_forcedTexture.m_mapType = -1;
    m_forcedTexture.m_state.m_texture = -1;
}

// cLegoRacer::ResetForcedMaterial() — OG 0x44ad30. Clear the forced material @+0x1cc to -1.
void cLegoRacer::ResetForcedMaterial() { m_forcedMaterial = -1; }


#include <string.h>

// Pack a direction vector (4 floats @src) into a 10:10:10:2 uint @dst -- the ghost record's normal slot.
// FP helper (float*round+bit-pack), declared-only cross-call. OG 0x004a5380, __thiscall(uint* this, float*).

// cRacerGhostCar (the per-racer ghost-recording helper, same Lego Racer.cpp TU) is modelled in
// include/LegoRacer.h since 30.11.2026.

// cRacerGhostCar::cRacerGhostCar(unsigned)  (OG 0x0044a590, 0x2f bytes, ends 0x0044a5bf then ONE `90`;
// PS2 __ct__14cRacerGhostCarFUi 0x0028b2d0) -- unpack the ghost handle and clear the record header.
//
// ORACLE-ATTESTED and bracketed on both sides by rowed functions (SetIgnoreControllerInputs 0x0044a550
// before, ResetGhostCar 0x0044a5c0 after). `mov eax,ecx` at entry with every store going through eax is
// the ctor shape -- a ctor returns `this` in eax.
//
// THE HANDLE IS UNSIGNED: `shr esi,3` (not `sar`) is the byte-visible tell. Bits 3..4 are the ghost MODE
// @+0x46530 and bits 0..1 the race-data index @+0x46534, which is exactly how CreateARacer below reads the
// same handle back (`(ghost & 0x18) == 0x10` and `(ghost & 3) * 4`).
//
// STORE ORDER IS THE OG'S, written literally, the same convention ResetGhostCar already byte-matches with:
// +0, then the two unpacked fields, then +8/+0xc/+4. One zeroed register feeds all four header stores.
cRacerGhostCar::cRacerGhostCar(unsigned handle)
{
    m_state = 0;
    m_mode = (int)((handle >> 3) & 3);
    m_raceIndex = (int)(handle & 3);
    m_frameCount = 0;
    m_writeIndex = 0;
    m_numRecords = 0;
}

// cRacerGhostCar::ResetGhostCar(cLegoRacer*) — OG 0x44a5c0. Clear the ghost record header (@+0/+8/+0xc/+4);
// when the ghost mode flag @+0x46530 is 2, mark the racer (arg@+0x70 = 1.0f).
void cRacerGhostCar::ResetGhostCar(cLegoRacer *racer)
{
    m_state = 0;
    m_frameCount = 0;
    m_writeIndex = 0;
    m_numRecords = 0;
    if (m_mode == 2)
        racer->m_f70 = 1.0f;
}

// cRacerGhostCar::GhostLapChecker(int store)  (OG 0x0044a780, 0xe9 bytes) — when recording is live (@+0x46530==1):
// advance the lap slot (@+0x10 = laps@+8 % 3, mapped 0->3), then append the current sample to the inline record
// array (@+0x14, stride 0x10, up to 18000 recs) at index @+0xc: xyz from @+0x46514/8/c + a packed normal from
// @+0x46520. If store==1, copy the whole 18000-record buffer to the ghost slot (@[obj+0x11c], via the session
// table @0x53e3c0 indexed by @+0x46534) and stamp its count/lap. Finally arm the ghost slot header and reset the
// per-frame counters (@+4/+8/+0xc). NOTE: the FUN_004a5380 call args are resolved against the OG skeleton.
void cRacerGhostCar::GhostLapChecker(int store)
{
    if (m_mode == 1) {
        m_lap = (int)(m_frameCount % 3);
        if (m_lap == 0)
            m_lap = 3;
        cRacerGhostCar *ghost = gpRaceData->m_racers[m_raceIndex]->m_ghostCar;
        if (m_writeIndex < 18000) {
            m_numRecords = (int)m_writeIndex;
            m_records[m_writeIndex].pos = m_samplePos;
            m_records[m_writeIndex].dir = m_sampleDir;
            if (store == 1) {
                fmemcpy(ghost->m_records, m_records, sizeof(m_records));
                ghost->m_numRecords = m_numRecords;
                ghost->m_lap = m_lap;
            }
        }
        ghost->m_state = 1;
        ghost->m_frameCount = 0;
        ghost->m_writeIndex = 0;
        m_numRecords = 0;
        m_frameCount = 0;
        m_writeIndex = 0;
    }
}

// cLegoRacer::GetCinematicInterestRating()  (OG 0x0044a870, 0xad bytes; PS2 0x0028b7d0) — score how
// interesting this racer is for the cinematic camera. 0 if it already holds a live weapon (state @+0x180==7);
// else a fixed priority: 10/9 for the two positive rating timers (@+0x19c/+0x1a0), 6 if the mid timer
// (@+0x198) is non-zero, 5 for the last timer (@+0x1a4); otherwise 3 if in mode 2 (@+0xdc), else 7 when the
// current mobile's flag (@+0x3c off +0x120) is 1, else 4.
int cLegoRacer::GetCinematicInterestRating()
{
    cLegoWeapon *w = gTheGameManager.m_weaponsMgr->DoesRacerHaveAWeapon((cLegoRacer *)this);
    if (w != 0 && w->m_kind == 7)
        return 0;
    if (m_rating19c > 0.0f) return 10;
    if (m_rating1a0 > 0.0f) return 9;
    if (m_rageRequest != 0.0f) return 6;
    if (m_rating1a4 > 0.0f) return 5;
    if (m_cameraMode != 2)
        return m_checkPointInfo->m_i3c != 1 ? 4 : 7;
    return 3;
}

// cLegoRacer::UpdateShield()  (OG 0x0044aec0, 0xe1; PS2 UpdateShield__10cLegoRacerFv 0x28c080) -- body-
// confirmed. While a shield is fitted (+0x1b4 != -1) and time remains (+0x1a8 > 0), recompute the shield
// overlay strength (+0x1b0): in the last 0.2s of the shield's life it ramps DOWN as 1 - (total-left)*5;
// otherwise it ramps UP as (total-2-left)/(total-2), clamped to 0 before the 2s mark. Push the strength
// into the global shield-animator table, then bleed the timer by one physics tick and, when it runs out,
// clear it and drop the forced texture/material overrides.
// NOTE the PC OUTLINES what the PS2 inlines: PS2 writes +0x1c4/+0x1c8/+0x1cc as three literal -1 stores,
// while the PC calls the existing ResetForcedTexture (0x44ad10) + ResetForcedMaterial (0x44ad30) pair.
void cLegoRacer::UpdateShield()
{
    if (m_shieldTexture != -1 && m_shieldTimeLeft > 0.0f) {
        if (m_shieldDuration - 0.2f < m_shieldTimeLeft) {
            m_shieldStrength =
                1.0f - (m_shieldDuration - m_shieldTimeLeft) * 5.0f;
        } else {
            float span = m_shieldDuration - 2.0f;
            if (span < m_shieldTimeLeft)
                m_shieldStrength = 0.0f;
            else
                m_shieldStrength = (span - m_shieldTimeLeft) / span;
        }
        gTheGameManager.SetShieldAnimator(((cObject *)this)->m_renderObject, m_shieldStrength);
        float left = m_shieldTimeLeft - cAtomPhysics::PhysicsDeltaTime;
        m_shieldTimeLeft = left;
        if (left < 0.0f) {
            m_shieldTimeLeft = 0.0f;
            ResetForcedTexture();
            ResetForcedMaterial();
        }
    }
}

// cLegoRacer::InitialiseShield()  (OG 0x0044ad40, 0x140 bytes; PS2 0x0028bf30) -- load the shield's material and
// texture, if this racer can carry one. The material is the one of cLegoMiniFig::InitialiseShield 0x004512a0 with a
// yellow light colour.
void cLegoRacer::InitialiseShield()
{
    if (CanHaveShield() == 1) {
        cMaterialProps props;
        props.props.m_colour0     = sColour(0.0f, 0.0f, 0.0f, 0.0f);
        props.props.m_colour10    = sColour(0.0f, 0.0f, 0.0f, 0.0f);
        props.props.m_colour20    = sColour(0.0f, 0.0f, 0.0f, 0.0f);
        props.props.m_lightColour = sColour(2.0f, 2.0f, 0.0f, 1.0f);
        props.props.m_unknown40   = 0.0f;
        props.props.m_unknown44   = 0.5f;
        props.props.m_blendMode   = 1;
        props.SetAnimName("MSHIELD");

        m_shieldMaterial = gpRenderer->LoadMaterial(&props, 1);
        m_shieldTexture = gpRenderer->LoadTexture("game data\\common\\textures\\shield\\shield.tga", 1, -1, 1, 1);
        m_shieldTimeLeft = 0.0f;
        m_shieldDuration = 0.0f;
        m_shieldStrength = 1.0f;
    } else {
        m_shieldTexture = -1;
    }
}

// cLegoRacer::ShutdownShield()  (OG 0x0044ae80, 0x34 bytes; PS2 0x0028c030) — if this racer can carry a shield,
// release the two shield render resources it holds: unload the shield texture (@+0x1b4) and material (@+0x1b8)
// via the renderer. Body-confirmed == PS2 ShutdownShield (CanHaveShield()==1 guard, same two unload calls).
void cLegoRacer::ShutdownShield()
{
    if (CanHaveShield() == 1) {
        gpRenderer->UnloadTexture(m_shieldTexture, 1);
        gpRenderer->UnloadMaterial(m_shieldMaterial);
    }
}

// cLegoRacer::CanHaveShield()  (OG 0x0044b060, 0x31 bytes; PS2 0x0028c2a0) — a racer can carry a shield when
// the story session is live (@0x53e3c0 ->+4 non-null) AND either it is in control-mode 2 (@+0x64) or its shield
// timer (@+0x78) is still positive. Body-confirmed == PS2 CanHaveShield (session guard, ==2 shortcut, f78>0 x87
// compare vs the pooled 0.0f @0x52f2f0).
int cLegoRacer::CanHaveShield()
{
    if (RaceData()->m_storyActive == 0)
        return 0;
    if (m_i64 == 2)
        return 1;
    if (m_f78 > 0.0f)
        return 1;
    return 0;
}

// cLegoRacer::IsStealthy()  (OG 0x0044b0a0, 0x30 bytes; PS2 0x0028c360) — the racer is stealthy when it holds an
// active weapon (via the weapons manager) whose type @+0x180 is 7 (stealth) and whose state @+0x184 is 5 (live).
// Body-confirmed == PS2 IsStealthy (weapon lookup, ==7 gate, ==5 state test).
int cLegoRacer::IsStealthy()
{
    cWeaponsManager *weapons = gTheGameManager.m_weaponsMgr;
    cLegoWeapon *w = weapons->DoesRacerHaveAWeapon(this);
    if (w == 0)
        return 0;
    if (w->m_kind != 7)
        return 0;
    return w->state == 5;
}

// cLegoRacer::StartSequenceInitiated()  (OG 0x00449730, 0x18 bytes; PS2 0x0028a050) — fetch this racer's AI
// object from the AI supervisor (@+0x88) for its current mobile (@+0x1e8), then tail-call the AI object's
// "sequence initiated" virtual (slot 23 / vtable +0x5c). Body-confirmed == PS2 StartSequenceInitiated.
void cLegoRacer::StartSequenceInitiated()
{
    cLegoAIObject *obj = (cLegoAIObject *)m_aiSupervisor->GetAIObject(m_mobile);
    obj->StartSequenceInitiated();
}

const char *RacerSoundFiles[6] = {
    "Game Data\\sounds\\common\\Checkpt.vag",
    "Game Data\\sounds\\fanfare\\ff_flap.vag",
    "Game Data\\sounds\\fanfare\\ff_win.vag",
    "Game Data\\sounds\\fanfare\\ff_lose.vag",
    "Game Data\\sounds\\fanfare\\ff_gold.vag",
    "Game Data\\sounds\\fanfare\\ff_carbo.vag"
};

// cLegoRacer::LoadSounds()  (OG 0x0044a920, 0x261; PS2 0x0028b8d0) -- load the racer's own sounds. A racer whose
// +0x6c is not 1 has none, and the golden brick sound is only needed in the adventure.
void cLegoRacer::LoadSounds()
{
    static String24 RacerSoundNames[6] = {
        "RacerSoundCheckPoint", "RacerSoundFinalLap", "RacerSoundWin",
        "RacerSoundLose", "RacerSoundGoldenBrick", "RacerSoundCarBonus"
    };   // 0x0056ebb0

    cSoundInterface *sfx = cSoundInterface::GetSoundSystem(1);
    for (int i = 0; i < 6; i++) {
        int load = 1;
        if (m_raceResult != 1)
            load = 0;
        else if (i == RacerSoundGoldenBrick && gpRaceData->m_storyActive == 0)
            load = 0;
        if (!load) {
            m_sounds[i] = 0;
        } else {
            sInitSoundEffect init(RacerSoundNames[i], RacerSoundFiles[i], m_objName, 1);
            sfx->SfxAddSound(&init, this, 0);
            m_sounds[i] = sfx->SfxGetSound(this, &RacerSoundNames[i]);
            float volume = 0.75f;
            if (i != 0)
                volume = 1.0f;
            m_sounds[i]->SetPriority(6);
            m_sounds[i]->SetVol(volume, volume);
            m_sounds[i]->SetFlags(0x100);
        }
    }
}

// cLegoRacer::RemoveSounds()  (OG 0x0044ab90, 0x3a bytes; PS2 0x0028bd00) — walk this racer's 6 sound handles
// from @+0x1e4 down to @+0x1d0 and, for each live one, ask the sound system to stop it (StopSound, slot 15) and
// null the slot. Body-confirmed == PS2 RemoveSounds (GetSoundSystem(1), 6-count down-loop, per-handle StopSound).
void cLegoRacer::RemoveSounds()
{
    cSoundInterface *ss = cSoundInterface::GetSoundSystem(1);
    for (int i = 5; i >= 0; i--) {
        cSoundEffect *h = m_sounds[i];
        if (h != 0) {
            ss->SfxRemoveSound(h);
            m_sounds[i] = 0;
        }
    }
}

// cLegoRacer::PlaySound(eRacerSounds) const  (OG 0x0044abd0, 0xf1 bytes; PS2 0x0028bd80) -- start the sound and
// turn the music down for as long as it lasts
void cLegoRacer::PlaySound(eRacerSounds snd) const
{
    if (m_sounds[snd] != 0)
        m_sounds[snd]->StartSound();

    float length;
    switch (snd) {
    case RacerSoundWin:         length = 3.9f;  break;
    case RacerSoundLose:        length = 3.6f;  break;
    case RacerSoundFinalLap:    length = 1.4f;  break;
    case RacerSoundGoldenBrick: length = 5.0f;  break;
    case RacerSoundCarBonus:    length = 2.55f; break;
    default:
        return;
    }
    if (m_CDMutedForFanfare == 0.0f) {
        m_CDMutedForFanfare = length;
        cSoundInterface *ss = cSoundInterface::GetSoundSystem(1);
        float volume;
        ss->CdGetVol(volume, volume);
        m_CDOrigVolBeforeMute = volume;
        float quiet = 0.11f;
        if (volume < 0.11f)
            quiet = volume;
        m_CDMuteLastRacer = this;
        ss->CdSetVol(quiet, quiet);
    } else if (length > m_CDMutedForFanfare) {
        m_CDMutedForFanfare = length;
        m_CDMuteLastRacer = this;
    }
}

// --- cLegoRacer::CreateARacer callees / tables (declared-only; every name from the PS2 twin) ---
#include <stdio.h>
#include "RaceData.h"   // sRaceData *gpRaceData @0x0053e3c0 (canonical, PS2-attested layout)
// 0x005544dc is the array include/CinematicGameInterface.h owns; this TU spelled it
// `g_racerViewportCameras`, minting a second symbol (link-closure alias collapse, 2026-07-30). Same name
// AND type there, so repeating the extern here costs no symbol and avoids adding a header dependency.
// g_viewportCameras: storage is a cGameManager member -- reached as gTheGameManager.<member> (split-variable fix 2026-12-04)
// g_racerInitBlocks: storage is a cGameManager member -- reached as gTheGameManager.<member> (split-variable fix 2026-12-04)
#include "LegoNormalRacer.h"   // the three concrete subclasses CreateARacer constructs (PS2 __ct__16cLegoNormalRacer..)
#include "LegoMechRacer.h"
#include "LegoBergRacer.h"

// cLegoRacer::CreateARacer(int)  (OG 0x004487b0, 0x1ae bytes; PS2 CreateARacer__10cLegoRacerFi 0x00288c20)
// -- build the racer for session slot `idx`. Fill the per-type init block from the session record (name
// formatted "Player %d", plus the viewport camera and ten copied fields), then allocate and construct the
// subclass the vehicle type selects, attach a ghost-car replay when the record carries one, and run the
// new racer's vtable slot 4 (Initialise).
// TWO OG BEHAVIOURS THAT MUST BE REPRODUCED, NOT "FIXED":
//  * `racer->+0x11c = 0` runs even when the allocation FAILED and racer is NULL. The PS2 twin has that
//    store twice (once inside the 1/3/5/6 arm, once after the switch) and MSVC merged them into one site.
//  * The camera value is assigned to the INCOMING PARAMETER, whose home slot MSVC reuses once `idx` is
//    dead. A separate local would allocate a new slot, grow the frame and shift every [esp+disp].
cLegoRacer *cLegoRacer::CreateARacer(int idx)
{
    sRacePlayerRecord *rec = &gpRaceData->m_players[idx];
    char buf[24];
    snprintf(buf, std::size(buf), "Player %d", idx);

    cCamera *camera = 0;
    if (rec->m_viewport != -1)
        camera = gTheGameManager.m_cameras[rec->m_viewport];

    sInitLegoRacer *init = gTheGameManager.m_playerRecords[rec->m_playerIndex];

    String24 name(buf);
    init->name = name;                          // 24-byte struct assign -> rep movsd

    init->camera = camera;
    init->control = rec->m_control;
    init->racerKind = rec->m_racerKind;
    init->playerIndex = rec->m_playerIndex;
    init->unk38 = rec->m_unk04;
    init->ghostHandle = (unsigned int)rec->m_unk18;
    init->playerFlag = rec->m_playerFlag;
    init->upgrades[0] = rec->m_upgrades[0];
    init->upgrades[1] = rec->m_upgrades[1];
    init->upgrades[2] = rec->m_upgrades[2];

    cLegoRacer *racer;
    switch (init->racerKind) {
    case 1:
    case 3:
    case 5:
    case 6:
        {
            racer = new cLegoNormalRacer(init);
        }
        break;
    case 2:
        {
            racer = new cLegoMechRacer(init);
        }
        break;
    case 4:
        {
            racer = new cLegoBergRacer(init);
        }
        break;
    default:
        racer = 0;
        break;
    }

    racer->m_ghostCar = 0;

    if (init->ghostHandle != 0) {
        racer->m_ghostCar = new cRacerGhostCar(init->ghostHandle);
        if (racer->m_ghostCar != 0) {
            racer->m_ghostRaceIndex = racer->m_ghostCar->m_raceIndex;
            racer->m_ghostMode = racer->m_ghostCar->m_mode;
            if (((init->ghostHandle >> 3) & 3) == 2) {
                racer->m_i60 = gpRaceData->m_racers[init->ghostHandle & 3]->m_i60;
                racer->m_f70 = 1.0f;
            }
        }
    }

    racer->InitialiseObject();
    return racer;
}

// The game-manager singleton OBJECT at 0x005543f8 (NOT a pointer). TUs used to declare per-TU views of
// it under distinct invented names; the alias-closure phase collapsed them onto the one canonical
// `gTheGameManager` in GameControl.h (oracle-attested, LR2.MAP .bss 0x9BC8, Game Control.cpp).



#include "Camera.h"          // cCamera::m_target
#include "CmdLine.h"
#include "Foyer.h"           // cDirectionalObj -- the start positions
#include "NetworkControl.h"
#include "UniqueBlocks.h"    // cLegoUniqueBlocks::FindSeatPosition

// Port: a track has 8 starting places, in two rows. More racers stand behind them, in the direction from the first to the last of their row.
static const int PLACES_OF_TRACK = 8;

// The height of the ground at a point, looked for from a little above it. The cars are no ground, after a restart they stand anywhere.
static bool FindGround(const Vector &point, float &height)
{
    Vector from = point, to = point;
    from.y += 3.0f;
    to.y -= 10.0f;
    for (int i = 0; i < 16; i++) {
        cCollisionInfo info;
        info.bodyA = 0;
        if (!pCollisionSystem->RayIntersect(from, to, info))
            return false;
        height = info.hitPoint.y;
        if (info.bodyA == 0 || !info.bodyA->IsMobile(0))
            return true;
        from.y = height - 0.01f;
    }
    return false;
}

static void GetPlaceBehind(int number, Vector &position, Quaternion &orientation)
{
    const float distance = 5.0f;        // between two rows, the shortest one of the original tracks (world 2, track 4)
    const int side = (number - 1) % 2;
    const cDirectionalObj *ends[2];
    for (int i = 0; i < 2; i++) {
        char name[24];
        snprintf(name, sizeof(name), "Track %d Pos %d", gpRaceData->m_track, (i == 0 ? 1 : PLACES_OF_TRACK - 1) + side);
        ends[i] = (cDirectionalObj *)cObject::GetcObject(String24(name), 1, 0);
    }
    position = ends[1]->m_position;
    orientation = ends[1]->m_orientation;
    Vector back = position;
    back -= ends[0]->m_position;
    back.y = 0.0f;
    back.Normalise();

    float ground = position.y;
    FindGround(position, ground);
    const float above = position.y - ground;
    for (int row = (number - 1 - PLACES_OF_TRACK) / 2; row >= 0; row--) {
        position.AddScaled(distance, back);
        // Below the middle and both ends of the car: on a slope the highest one counts.
        float highest = 0.0f;
        bool isFound = false;
        for (int i = -1; i <= 1; i++) {
            Vector point = position;
            point.AddScaled(2.0f * (float)i, back);
            if (FindGround(point, ground) && (!isFound || ground > highest)) {
                highest = ground;
                isFound = true;
            }
        }
        if (isFound)
            position.y = highest + above;
    }
}

// cLegoRacer::InitialiseObject()  (OG 0x00448980, 0x5b7 bytes; PS2 0x00288e80) -- the first time only: find the AI
// supervisor of the game mode, claim the controller and register the AI object. Every time: reset the racer's state and
// put it on its start position.
void cLegoRacer::InitialiseObject()
{
    if (!m_State.flag23) {
        m_aiSupervisor = 0;
        if (gTheGameManager.m_gameMode == 4) {
            m_aiSupervisor = (cAISupervisor *)gTheGameManager.m_raceMgr->m_aiSupervisor;
        } else if (gTheGameManager.m_gameMode == 5) {
            m_aiSupervisor = (cAISupervisor *)cObject::GetcObject(String24("AI Supervisor Battle"), 1, 0);
        } else if (gTheGameManager.m_gameMode == 6) {
            m_aiSupervisor = (cAISupervisor *)cObject::GetcObject(String24("AI Supervisor Bonus"), 1, 0);
        } else if (gTheGameManager.m_gameMode == 3) {
            m_aiSupervisor = (cAISupervisor *)cObject::GetcObject(String24("AI Supervisor Explore"), 0, 0);
            if (m_aiSupervisor == 0)
                m_aiSupervisor = (cAISupervisor *)cObject::GetcObject(String24("AI Supervisor Foyer"), 1, 0);
        }
        gTheGameManager.AssignController(this);

        cInputDevice *device = 0;
        cController *controller = g_controlInterface->GetController(this, 0, 0, 1);
        if (controller != 0)
            device = controller->GetRealDevice();
        if (device != 0)
            device->SwitchForceFeedBack(1);

        if (gTheGameManager.m_networkControl->m_netMode != 3)
            gpNetworkManager->RegisterController(m_networkPlayerId, g_controlInterface->GetController(this, 0, 0, 1));
        if (m_aiSupervisor != 0) {
            m_obj8c = (cObject *)m_aiSupervisor->RegisterObject(GetMobile(), m_aiName, 1);
        }
        LoadSounds();
        InitialiseShield();
    }
    cObject::InitialiseObject();

    m_shieldTimeLeft = 0.0f;
    m_shieldDuration = 0.0f;
    m_shieldStrength = 1.0f;
    ResetForcedTexture();
    ResetForcedMaterial();
    if (m_aiSupervisor != 0) {
        m_obj8c->InitialiseObject();
        m_obj8c->m_State.SetFlag22(1);
        m_aiSupervisor->SetAIObjectSleeping(m_mobile, 1);
    }
    if (m_camera != 0)
        m_camera->m_target = m_mobile;

    int player = m_playerSlot;
    m_flags = 0;
    m_camFov = 90.0f;
    m_startLinePower = 0.0f;
    sRacePlayerRecord *record = &gpRaceData->m_players[player];
    m_i64 = record->m_racerKind;
    SetRacerControl(record->m_control);

    m_raceResult = record->m_control;
    m_surfaceFX.m_f00 = 1.0f;
    m_surfaceFX.m_f04 = 0.0f;
    m_surfaceFX.m_magnitude = 0.0f;
    unsigned char colour = (unsigned char)FloatToInt(0.0f);
    m_surfaceFX.m_colour.r = colour;
    m_surfaceFX.m_colour.g = colour;
    m_surfaceFX.m_colour.b = colour;
    m_surfaceFX.m_colour.a = colour;
    m_surfaceFX.m_surfaceId = 0;
    m_gripLoss = 0.0f;
    m_magnaTrack.Reset();
    m_magnaTrack.m_target = this;

    m_rage = 0.0f;
    m_driveAndBrakeScale = 1.0f;
    m_rageStrength = 0.0f;
    m_rageRequest = 0.0f;
    m_rating19c = 0.0f;
    m_rating1a0 = 0.0f;
    m_rating1a4 = 0.0f;
    if (m_racerControl != 4)
        m_f70 = 0.0f;
    m_i80 = 1;
    m_playerControl = cControlData();
    m_aiControl = cControlData();
    m_playerEdge.Clear();
    m_aiEdge.Clear();
    m_seatOffset = Vector(0.0f, 0.0f, 0.0f);
    m_seatOrient = Quaternion(Vector(0.0f, 0.0f, 0.0f), 1.0f);

    int gameMode = gTheGameManager.m_gameMode;
    if (gameMode == 4)
        FreezePlayer(1);
    if (gameMode != 3) {
        char name[24];
        if (gTheGameManager.m_gameMode == 4)
            snprintf(name, std::size(name), "Track %d Pos %d", gpRaceData->m_track, record->m_racerNumber);
        else if (gTheGameManager.m_gameMode == 5)
            snprintf(name, std::size(name), "Battle Pos %d", record->m_racerNumber);
        else if (m_playerSlot == 0)
            snprintf(name, std::size(name), "Bonus Start");
        else
            snprintf(name, std::size(name), "Guard Pos %i", m_playerSlot);
        if (CmdLine_HasArg("/startpos"))
            CmdLine_GetArgValue("/startpos", name, 23);

        Vector position;
        Quaternion orientation;
        if (gTheGameManager.m_gameMode == 4 && record->m_racerNumber > PLACES_OF_TRACK && !CmdLine_HasArg("/startpos")) {
            GetPlaceBehind(record->m_racerNumber, position, orientation);
        } else {
            cDirectionalObj *start = (cDirectionalObj *)cObject::GetcObject(String24(name), 1, 0);
            position = start->m_position;
            orientation = start->m_orientation;
        }
        if (m_i64 == 2)
            position.y += 10.0f;
        SetPosition(position, 1);
        SetOrientation(orientation, 1);
        if (gameMode == 4) {
            m_checkPointInfo = gTheGameManager.m_raceMgr->m_checkPoints->RegisterObject(GetMobile(), 1);
        }
    } else if (gameMode == 3) {
        SetRacerControl(1);
        if (m_camera != 0)
            m_camOneShot = 1;
        FreezePlayer(0);
    }

    sBrickCreationBrick &chassis = record->m_carData.m_bricks[record->m_carData.m_lead - 1];
    int block = chassis.uniqueId;
    int rotation = chassis.rotation;
    gTheGameManager.m_uniqueBlocks->FindSeatPosition(block, rotation, record->m_seat, 0);
    m_camPos = Vector(0.0f, 200.0f, 0.0f);
    m_cutCamState = 1;
    m_cutCamCounter = 0;
    m_CDMutedForFanfare = 0.0f;
    m_CDOrigVolBeforeMute = 0.0f;
    m_CDMuteLastRacer = 0;
    if (m_ghostCar != 0)
        m_ghostCar->ResetGhostCar(this);
    m_feedback.SetDevice(GetForceFeedbackDevice());
}

// cLegoRacer::ShutDownObject()  (OG 0x00448f40, 0x79 bytes; PS2 0x00289520, 240B) -- cObject vtable slot 7.
// Tear the racer down: shut the owned object (m_obj8c, +0x8c) down through its slot 7, drop the shield and the six
// sounds, run the cObject base teardown, then release this racer's controller -- look it up through the
// control interface and, if it has a real device, release and stop it -- hand the controller slot back to
// the game manager, and finally delete the minifig via its scalar deleting dtor. Body-confirmed 1:1
// against the twin, which names every callee. m_obj8c (+0x8c) is re-read at both uses (the OG
// reloads `[esi+0x8c]` for the final null-check rather than caching it).
void cLegoRacer::ShutDownObject()
{
    if (m_obj8c != 0)
        m_obj8c->ShutDownObject();                         // cObject slot 7 = ShutDownObject (virtual)
    ShutdownShield();
    cObject::ShutDownObject();            // cObject::ShutDownObject 0x004a2fe0 (real base teardown)
    RemoveSounds();
    cController *c = g_controlInterface->GetController(this, 0, 0, 1);
    if (c != 0) {
        cInputDevice *dev = c->GetRealDevice();
        if (dev != 0) {
            dev->RemoveAllForces();
            dev->SwitchForceFeedBack(0);
        }
    }
    gTheGameManager.UnassignController(this);
    if (m_obj8c != 0)
        delete m_obj8c;                              // PS2: the `p && p` test of a guarded delete
}

// Port: a car that is out or has finished belongs to the computer, but its player stays in step with the others as long as anybody
// drives: it takes each step when it has come, and sends inputs without anything in them.
bool cLegoRacer::IsAnybodyDriving()
{
    for (int i = 0; i < gpRaceData->m_numRacers; i++) {
        if (gpRaceData->m_racers[i] != 0 && (gpRaceData->m_racers[i]->m_racerControl == 1 || gpRaceData->m_racers[i]->m_racerControl == 3))
            return true;
    }
    return false;
}

void cLegoRacer::KeepInStep() const
{
    if (!gpNetworkManager->AreWeBroadcastingControlData() || gpRaceData->m_mode != 2 || m_playerSlot >= MOST_RACERS || m_networkPlayerId == -1)
        return;         // the last: no player has ever driven it
    if (!IsAnybodyDriving())
        return;
    if (m_networkPlayerId == gpNetworkManager->GetLocalPlayerGameID())
        gpNetworkManager->SetDriving(false);
    gpNetworkManager->KeepInStep(g_controlInterface->GetStepFrame());
}

// cLegoRacer::UpdateObject(float) (PC 0x00448fc0, 0x678 bytes; PS2
// UpdateObject__10cLegoRacerFf at 0x00289610). The PS2 body establishes the source ordering: poll and
// decode player controls (or clear them), clear the alternate bank, update ghost data or AI controls,
// then advance shield/magna/rage/timers and update the checkpoint AI's pose. PC omits the PS2 sound
// cues and uses a different checkpoint-facing branch, retained here from the PC body.
int cLegoRacer::UpdateObject(float dt)
{
    if (m_racerControl == 1 || m_racerControl == 3) {
        cControlData raw;
        g_controlInterface->ReadController(this, &raw, 0, 0);
        // Port: while nothing comes from its player, the computer drives. The player can come back, so it is still the player's car, also at the finish.
        if (gpRaceData->m_mode == 2 && gpNetworkManager->IsAbsent(m_networkPlayerId, g_controlInterface->GetStepFrame())) {
            cLegoAIObject *ai = (cLegoAIObject *)m_aiSupervisor->GetAIObject(GetMobile());
            if ((m_flags & RACER_ABSENT) == 0) {
                ai->SwitchingToAIControl();
                MyPrintf("Network: nothing from player %d, the computer drives from step %u, checkpoint %d\n", m_networkPlayerId, g_controlInterface->GetStepFrame(),
                         m_checkPointInfo != 0 ? m_checkPointInfo->m_nextCheckPoint : 0);
            }
            m_flags |= RACER_ABSENT;
            raw = ai->m_control;
        } else if ((m_flags & RACER_ABSENT) != 0) {
            m_flags &= ~RACER_ABSENT;
            MyPrintf("Network: player %d drives again from step %u, checkpoint %d\n", m_networkPlayerId, g_controlInterface->GetStepFrame(),
                     m_checkPointInfo != 0 ? m_checkPointInfo->m_nextCheckPoint : 0);
        }
        m_playerEdge.CalculateEdgeValues(raw);
        m_playerControl = raw;
    } else if (m_raceResult == 1) {
        cControlData raw;
        g_controlInterface->ReadController(this, &raw, 0, 1);
        m_playerEdge.CalculateEdgeValues(raw);
        m_playerControl = raw;
    } else {
        m_playerEdge.Clear();
        m_playerControl = cControlData();
    }
    if (m_racerControl == 2)
        KeepInStep();

    if (m_racerControl == 1 || m_racerControl == 3 || m_racerControl == 4) {
        m_aiEdge.Clear();
        m_aiControl = cControlData();
        if (m_ghostCar != 0) {
            if (m_ghostCar->m_mode == 2) {
                if (m_ghostCar->m_state == 1) {
                    m_ghostCar->OverlayGhostDataForFrame(this);
                    SetPosition(m_ghostCar->m_samplePos, 1);
                    SetOrientation(m_ghostCar->m_sampleDir, 1);
                }
            } else {
                m_ghostCar->m_samplePos = *GetPosition();
                m_ghostCar->m_sampleDir = *GetOrientation();
                m_ghostCar->GenerateGhostDataForFrame();
                if (m_checkPointInfo->HasCrossedLine())
                    m_ghostCar->GhostLapChecker(m_checkPointInfo->HasCountedLap());
            }
        }
    } else {
        cControlData raw;
        cAIObject *ai = (cAIObject *)m_aiSupervisor->GetAIObject(GetMobile());
        raw = ai->m_control;
        m_aiEdge.CalculateEdgeValues(raw);
        m_aiControl = raw;
    }

    UpdateShield();
    m_magnaTrack.Update();
    CheckRage(dt);

    if (m_rating19c > 0.0f) {
        m_rating19c -= dt;
        if (m_rating19c < 0.0f) {
            m_flags &= ~2u;
            m_rating19c = 0.0f;
        }
    }
    if (m_rating1a0 > 0.0f) {
        m_rating1a0 -= dt;
        if (m_rating1a0 < 0.0f) m_rating1a0 = 0.0f;
    }
    if (m_rating1a4 > 0.0f) {
        m_rating1a4 -= dt;
        if (m_rating1a4 < 0.0f) m_rating1a4 = 0.0f;
    }
    if (m_gripLoss > 0.0f) {
        m_gripLoss -= dt * 0.4f;
        if (m_gripLoss < 0.0f) m_gripLoss = 0.0f;
    }

    if (m_racerControl == 1 && GetControlData(0)->GetDrivingButton(6))
        m_flags |= 0x100;
    else
        m_flags &= ~0x100u;

    if (m_CDMutedForFanfare > 0.0f && this == m_CDMuteLastRacer) {
        m_CDMutedForFanfare -= dt;
        if (m_CDMutedForFanfare <= 0.0f) {
            m_CDMutedForFanfare = 0.0f;
            const float volume = gpGameData->m_soundSetting98;  // port: retail has m_CDOrigVolBeforeMute, but it can have been changed meanwhile
            cSoundInterface::GetSoundSystem(1)->CdSetVol(volume, volume);
            m_CDOrigVolBeforeMute = 0.0f;
            m_CDMuteLastRacer = 0;
        }
    }

    if (m_checkPointInfo != 0 && m_checkPointInfo->HasReachedCheckPoint()) {
        int sound = -1;
        int crossed = m_checkPointInfo->HasCrossedLine();
        cLegoAIObject *ai = (cLegoAIObject *)m_aiSupervisor->GetAIObject(GetMobile());
        ai->SetRacerPose(*GetMobile()->GetPosition(), *GetMobile()->GetQuaternion());
        if (ai->m_section != 0) {
            ai->m_prevSection = ai->m_section;
            ai->m_prevSectionNode = ai->m_sectionNode;
            ai->m_supervisor->FindWhereIAm(&ai->m_section, &ai->m_sectionNode, *ai->m_mobile->GetPosition());
            Vector forward;
            ai->m_mobile->GetRotationMat()->GetColumn(2, forward);
            if (forward.Dot(ai->m_section->m_nodes[ai->m_sectionNode].dir) < 0.9f) {
                ai->m_racerPosition = ai->m_section->m_nodes[ai->m_sectionNode].pos;
                ai->m_racerPosition.y += 0.5f;
                ai->m_racerOrientation.CreateLineOfSightOri(ai->m_section->m_nodes[ai->m_sectionNode].dir,
                                                            Vector(0.0f, 0.0f, 0.0f), Vector(0.0f, 1.0f, 0.0f), 0);
            }
        }
        ai->m_i218 = 1;
        ai->m_i238 = 0;
        if (m_racerControl != 1) {
            if (m_raceResult == 1 && m_checkPointInfo->HasFinished() && crossed) {
                if (m_checkPointInfo->m_i3c == 1)
                    sound = RacerSoundWin;
                else
                    sound = RacerSoundLose;
            }
        } else if (crossed && m_checkPointInfo->IsOnLastLap()) {
            sound = RacerSoundFinalLap;
        } else if (crossed && m_checkPointInfo->HasFinished()) {
            if (m_checkPointInfo->m_i3c == 1)
                sound = RacerSoundWin;
            else
                sound = RacerSoundLose;
        } else if (m_checkPointInfo->IsFirstLine()) {
            sound = -1;
        } else {
            sound = RacerSoundLap;
        }
        if (sound != -1)
            PlaySound((eRacerSounds)sound);
    }
    return 1;
}

// ---------------------------------------------------------------------------------------------------
// cLegoRacer::ProcessNormalRacerCamera(cCamera*,int&,float,float)  (OG 0x00449750, 0xa09 = 2569 B,
// 689 insns, ends `c2 10 00` at 0x0044a156; PS2 ProcessNormalRacerCamera__10cLegoRacerFP7cCameraRiff
// 0x0028a080, 0xb3c -- LR2.MAP:16367, `Lego Racer.cpp`) -- the per-frame chase camera.
//
// TWO BODIES IN ONE, chosen by bit 0x400 of the secondary-manager flag word: the REVERB-GATED CUT camera
// (bits 0x400 set AND the +0x1bc state nonzero) aims from a position offset out of the vehicle along the
// reverb/road axis, and the NORMAL chase camera aims from a smoothed look-ahead point. The cut body still
// reaches the shared tail, so both bodies end with the same `+0x168 = aim - pos` and the same `*mode = 1`.
//
// THE FRAME IS sub esp,0x58 + push ebx/esi/edi with `this` in ESI for the whole body, and the local area
// is EXACTLY six Vectors (0x10..0x54) plus one 12-byte compiler temp at 0x58 -- declaring a seventh Vector
// or a named float blows the frame. THE TWO FLOAT ARGUMENTS ARE MUTATED IN PLACE IN THEIR OWN ARG SLOTS
// ([esp+0x70] pitch, [esp+0x74] speed): in the cut body the incoming pitch is dead and the slot becomes a
// temp, which is only legal because the two bodies' live ranges are disjoint. MSVC6 tiles temporaries into
// dead argument slots; naming a local for them instead moves it into the sub-esp area and fails.
//
// ONLY arg1 IS BY REFERENCE. It is read exactly once, at 0x0044a141, and written through at 0x0044a148 --
// AFTER the three pops and BEFORE add esp,0x58 -- so MSVC keeps no live copy of it anywhere.
//
// THE SAME FLAG FIELD IS READ AT TWO WIDTHS: `mov al,[esi+0xd8]; test al,4` (a BYTE read, 0x00449b6e) and
// `mov eax,[esi+0xd8]; test ah,1` (the DWORD, bit 0x100, 0x00449982 / 0x00449fb4). Both widths are in the
// source below because both are in the OG.
//
// |fabs(x)| HERE IS AN INTEGER SIGN-BIT CLEAR THROUGH A STACK SLOT (`mov ecx,[t]; and ecx,7FFFFFFFh;
// mov [t],ecx; fld [t]`), three times, all in ONE slot -- so it is one inlined helper whose float
// parameter is that slot, not three variables and not the x87 `fabs` (which would emit one instruction).
//
// [inferred] field names: +0xac one-shot flag, +0xd8 flags, +0xfc blend weight, +0x12c smoothed FOV,
// +0x168 aim delta, +0x174 saved up-vector, +0x180 smoothed camera position, +0x1bc/+0x1c0 the cut
// state/counter pair, +0x1e8 the vehicle object (its own physics sub-object at +0x58, a Vector at +0x118).
// The return type is read off the bytes (0 at E1, 1 at E2); the PS2 twin declares void.

// |x| the way the OG spells it: clear bit 31 of the float's own slot. `fabs()` would emit the single x87
// instruction instead, which is NOT what the bytes do.
__inline float CamAbs(float v)
{
    int bits = FloatBits(v) & 0x7fffffff;
    return BitsToFloat(bits);
}


#include <math.h>

// Pool constants this body needs that include/PoolConstants.h does not declare.

#include "Camera.h"          // cCamera + PointAtThereFromHere 0x004bb120
#include "ReverbArea.h"      // g_reverbState @0x005544bc + cReverbAreaManager::GetReverbArea 0x0043dc40
#include "Secondaries.h"     // cSecondaryManager::m_cheatDetector (+0x17c)
#include "LegoCheats.h"      // cLegoCheatDetector::activeCheats (+0x178)
#include "RaceControl.h"     // cRaceManager::m_state (+0x58)
#include "BattleManager.h"   // g_battleMgr @0x00554478

// FUN_00449750  --  definition-site address marker for the body below (OG 0x00449750,
// 0xa09 = 2569 B, 689 insns; PS2 ProcessNormalRacerCamera__10cLegoRacerFP7cCameraRiff
// 0x0028a080). The row's evidence banner is the section header at the top of this block;
// this marker exists so the shared harvester resolves the marker subject to THIS body
// instead of to the sRacerCamOwner view-struct declaration above it.
static inline int IsSameVector(const Vector &a, const Vector &b)
{
    return CamAbs(a.x - b.x) <= 0.0001f && CamAbs(a.y - b.y) <= 0.0001f &&
           CamAbs(a.z - b.z) <= 0.0001f;
}

int cLegoRacer::ProcessNormalRacerCamera(cCamera *cam, int &mode, float distance, float pitch)
{
    // Port: in a network race our own car can be any of the eight, and its viewport is still 0. Retail takes the number of the car for it.
    const int viewport = gpRaceData->m_mode == 2 ? gpRaceData->m_players[m_playerSlot].m_viewport : m_playerSlot;
    if (cCinematicDirector::Instance()->GetViewportState(viewport) == 1)
        return 0;

    if (gTheGameManager.m_secondaryMgr->m_cheatDetector->IsCheatActive(eCheatTopDown)) {
        // The camera high above the car. It is left for the chase camera inside a tunnel or on a magna track, after
        // five frames that agree.
        Vector position = *m_mobile->GetPosition();
        cReverbAreaManager *areas = (cReverbAreaManager *)gTheGameManager.m_reverbAreaMgr;
        int outside = areas->GetReverbArea(position) == 0 && false == (m_flags & 4);   // spelling known only from the bytes
        if (outside != m_cutCamState) {
            m_cutCamCounter++;
            if (m_cutCamCounter >= 5) {
                m_cutCamCounter = 0;
                m_cutCamState = m_cutCamState == 0;
                m_camOneShot = 1;
            }
        } else if (m_cutCamCounter > 0) {
            m_cutCamCounter--;
        }

        if (m_cutCamState != 0) {
            Vector up(-1.0f, 0.0f, 0.0f);
            if (gpRaceData->m_gameMode != 4 && gpRaceData->m_gameMode != 3) {
                if (gpRaceData->m_world == 3) {
                    up.x = 1.0f;
                } else if (gpRaceData->m_world == 1 || gpRaceData->m_world == 2 || gpRaceData->m_world == 4) {
                    up.x = 0.0f;
                    up.z = 1.0f;
                }
            }
            Vector eye = position;
            float speed = m_mobile->GetVel().GetLength() * MPS_TO_MPH;
            distance = speed * 0.4f + 24.0f;
            if (gpRaceData->m_world == 2 && distance > 32.0f)
                distance = 32.0f;
            eye.y += distance;
            cam->PointAtThereFromHere(eye, position, up);

            Vector right;
            m_mobile->GetRotationMat()->GetColumn(0, right);
            right.z = right.z * distance * 0.5f;
            right.x = right.x * distance * 0.66666f;
            if (gpRaceData->m_mode == 1) {
                right.z *= 0.5f;
                right.x *= 0.5f;
            }
            if (!(m_flags & 0x100)) {
                eye.x -= right.z;
                eye.z += right.x;
            } else {
                eye.x += right.z;
                eye.z -= right.x;
            }
            if (m_camOneShot) {
                m_camOneShot = 0;
            } else {
                eye *= 0.1f;
                m_camPos *= 0.9f;
                eye += m_camPos;
            }
            cam->SetPosition(eye);
            m_camPos = eye;
            const Vector *placed = cam->GetPosition();   // local known only from the bytes (owner OK 24.12.2026)
            m_camPos = *placed;
            m_camAim = eye;
            m_camAim -= position;
            mode = 1;
            return 1;
        }
    }

    if (gpRaceData->m_mode == 1)
        pitch *= 0.7f;
    switch (gTheGameManager.m_gameMode) {
    case 5:
        if (gTheGameManager.m_battleMgr->m_state < 3) {
            distance *= 1.5f;
            pitch = 0.0f;
        }
        break;
    case 4:
        if (gTheGameManager.m_raceMgr->m_state < 2) {
            distance *= 1.5f;
            pitch = 0.0f;
        }
        break;
    }

    Vector target = *m_mobile->GetPosition();
    const Matrix *rotation = m_mobile->GetRotationMat();
    Vector forward;
    rotation->GetColumn(2, forward);
    Vector carUp;
    rotation->GetColumn(1, carUp);
    Vector up(0.0f, 1.0f, 0.0f);
    if (m_flags & 4) {
        float strength = m_magnaTrack.m_strength;
        if (strength == 1.0f) {
            up = carUp;
        } else {
            up *= 1.0f - strength;
            up.AddScaled(strength, carUp);
            up.Normalise();
        }
    }
    if (IsSameVector(up, forward))
        forward = Vector(0.0f, 0.0f, -1.0f);
    else
        m_camUp = forward;

    target.AddScaled(3.0f, up);
    Vector eye = m_camPos;
    float lift = distance * pitch * 0.5f;
    Vector offset;
    offset.SetScaled(forward, -distance);
    offset.AddScaled(lift, carUp);
    offset += target;
    Vector move = offset;
    if (m_camOneShot) {
        m_camOneShot = 0;
        eye = move;
    } else {
        // Move part of the way, faster when the car drives backwards, and stay within one and a half times the distance.
        move -= eye;
        float rate = 0.04f;
        float speed = forward.Dot(m_mobile->GetVel());
        if (speed < 0.0f) {
            float extra = speed * -0.01f;
            if (extra > 0.4f)
                extra = 0.4f;
            rate += extra;
        }
        move *= rate;
        eye += move;
        Vector arm = eye;
        arm -= target;
        float length = arm.GetLength();
        float limit = distance * 1.5f;
        if (length > limit)
            arm *= limit / length;
        eye = target;
        eye += arm;
    }
    offset = eye;
    cam->PointAtThereFromHere(offset, target, up);
    m_camPos = *cam->GetPosition();

    if (m_flags & 0x100) {
        // Look back.
        offset = target;
        target = offset;
        offset.AddScaled(3.0f, up);
        target.AddScaled(-10.0f, forward);
        cam->PointAtThereFromHere(offset, target, up);
    }

    if (gTheGameManager.m_secondaryMgr->m_cheatDetector->IsCheatActive(eCheatWideAngleCam) &&
        !gTheGameManager.m_secondaryMgr->m_cheatDetector->IsCheatActive(eCheatTopDown)) {
        float fast = m_mobile->GetVel().GetLength() * MPS_TO_MPH / 130.0f;
        if (1.0f < fast)
            fast = 1.0f;
        m_camFov = (fast * 50.0f + 90.0f) * 0.25f + m_camFov * 0.75f;
        cam->m_fov = m_camFov;
    } else {
        cam->m_fov = 90.0f;
    }
    m_camAim = offset;
    m_camAim -= target;
    mode = 1;
    return 1;
}

// ---------------------------------------------------------------------------------------------------
// cLegoRacer::UpdateRage(float)  (OG 0x0044a160, 0x46, ends `c2 04 00` at 0x0044a1a3 then TEN `90`;
// PS2 UpdateRage__10cLegoRacerFf 0x28ac40, 80 bytes) -- advance the rage level @+0x190 by dt and clamp
// it into [0,1]. ORACLE-ATTESTED name and signature, and the PC address is bracketed by two rowed
// cLegoRacer rows in THIS TU in the roster's own order: ProcessNormalRacerCamera 0x00449750 (0xa09,
// ending 0x0044a159) and BeginCutScene 0x0044a4c0. CheckRage 0x0044a1b0 and ProcessMessage share the
// same hole and are still unwritten.
//
// THE SUM STAYS LIVE IN st(0) ACROSS BOTH COMPARES: the OG uses `fst` (store, keep) for the member and
// compares the register, never reloading -- so the member re-read is written plainly and VC6 does the
// rest, exactly as cWeaponPickup::UpdateObject already documents for its own sum.
//
// **THE SAME LITERAL 1.0f APPEARS TWICE IN TWO DIFFERENT FORMS**: `fcom dword ptr [0x0052f2d0]` for the
// COMPARE (VC6 pools an x87 compare operand) and `mov dword ptr [ecx+0x190],0x3f800000` for the STORE
// (a plain immediate). Same for 0.0f: `fcomp [0x0052f2f0]` vs `mov ...,0`. One source literal each.
//
// The bare `fstp st0` on the clamp-to-1 arm is compiler x87 cleanup, not source.
void cLegoRacer::UpdateRage(float dt)
{
    m_rage = dt + m_rage;
    if (m_rage > 1.0f)
        m_rage = 1.0f;
    else if (m_rage < 0.0f)
        m_rage = 0.0f;
}

// ---------------------------------------------------------------------------------------------------
// cLegoRacer::CheckRage(float)  (OG 0x0044a1b0, 0xca, ends `c2 04 00` at 0x0044a277 then SIX `90`;
// PS2 CheckRage__10cLegoRacerFf 0x28ac90, 196 bytes) -- the consumer side of the three-float rage block
// UpdateRage above feeds. ORACLE-ATTESTED, and it sits between UpdateRage 0x0044a160 (now rowed) and
// ProcessMessage 0x0044a280 in exactly the roster's order, all inside this TU.
//
//   +0x190  the rage LEVEL that UpdateRage fills and this decays
//   +0x194  a derived strength, set to 0.5f at full rage and 0.25f otherwise
//   +0x198  a per-frame REQUEST flag: zero means nothing asked for rage this frame, and every exit
//           path clears it, so it is re-armed by the caller each frame.
//
// **THE 1.0f TEST IS AN INTEGER COMPARE AND THE 0.0f TESTS ARE NOT -- AND THAT IS THE COMPILER, NOT THE
// SOURCE.** `cmp dword ptr [ecx+0x190],0x3f800000` for `== 1.0f`, but `fld`/`fcomp [0x0052f2f0]` for
// every `== 0.0f`. VC6 may lower a float equality against a constant to a 32-bit integer compare only
// when that constant has a UNIQUE bit pattern; 0.0f has two (+0 and -0), so it cannot. Both are written
// as ordinary float comparisons here.
//
// The zeroing runs share one `xor eax,eax` register: VC6 materialises the zero once when two or more
// stores need it, where UpdateRage's single store used a plain immediate.
//
// *** PARKED AT 95.5% skeleton / 100.0% CONTROL FLOW / 44 insns vs 44 -- NOT byte-matched. ***
// THE RESIDUAL IS TWO INSTRUCTIONS OF BLOCK ORDER AND NOTHING ELSE: the OG lays the tail blocks out as
// [triple-zero+ret] [0x0044a25c: xor/f194/f198/ret] [0x0044a26d: f198=0/ret]; we emit the last two the
// other way round. Same instructions, same operands, same branch kinds -- the diff is literally
// `mov dword ptr [ecx+0x198],0` + `ret 4` appearing before rather than after the four-instruction block.
// THREE SPELLINGS MEASURED, DO NOT RE-TRY: (1) early `if (f198 == 0.0f) { ...; return; }` -- INVERTED
// THE FIRST BRANCH (jz for jnz), 88.6% / CF 80.0; (2) `if (f198 != 0.0f) { ...; f198 = 0; return; }`
// with the zero pair after -- 95.5%, blocks swapped; (3) the present explicit `else { ...; return; }`
// with the shared trailing store -- 95.5%, identical output to (2). Source order of the two exits does
// not steer VC6's placement here.
void cLegoRacer::CheckRage(float dt)
{
    if (m_rageRequest != 0.0f) {
        if (m_rage != 0.0f && m_rageStrength == 0.0f) {
            if (m_rage == 1.0f)
                m_rageStrength = 0.5f;
            else
                m_rageStrength = 0.25f;
        }
        if (m_rage > 0.0f) {
            m_rage -= dt * 0.2f;
            if (m_rage <= 0.0f) {
                m_rage = 0.0f;
                m_rageStrength = 0.0f;
            }
        }
    } else {
        m_rageStrength = 0.0f;
    }
    m_rageRequest = 0.0f;
}

#include "String24.h"    // String24 + its INLINED operator== -- the whole of ProcessMessage below
#include "StoryControl.h"   // g_storyMgr @0x00554484 + GoldenBrickCollected / BonusVortexActivated
                            // + cCarUpgradeAwards::HasCarUpgrade (0x00410e70), used by TriggerShield

// The 8-byte forced-texture record TriggerShield builds is sRacerForcedTexture (include/LegoRacer.h).

// cLegoRacer::TriggerShield(float)  (OG 0x0044afb0, 0xa5 bytes; PS2 TriggerShield__10cLegoRacerFf) --
// start this racer's shield. The racer-side twin of cLegoMiniFig::TriggerShield (0x00451540, byte-DONE),
// which this is written from -- but the two are NOT mirrors: the minifig arms its timers with the
// ARGUMENT, and this one discards the argument and arms both with a literal 2.5f.
//
// SHAPES PINNED FROM THE LISTING:
//  (1) **THE FLOAT ARGUMENT IS ACCEPTED AND NEVER READ.** `ret 4` gives the arity, but no `[esp+..]`
//      load of it exists; the only stack traffic is the 8-byte local aggregate.
//  (2) FOUR guards, ALL jumping to the one shared epilogue: no shield fitted (+0x1b4 == -1); no session
//      (gpRaceData+4 == 0); then, **ONLY WHEN +0x64 != 2**, the story check
//      `g_storyMgr->m_carUpgradeAwards.HasCarUpgrade(1)`; and finally the timer still running.
//  (3) `fld [+0x1a8] / fcomp 0.0f / fnstsw / test ah,0x41 / jz epilogue` -- C0 and C3 both clear means
//      GREATER, so the work runs only when the remaining time is <= 0.
//  (4) The aggregate is passed BY POINTER (`lea edx,[esp+4]; push edx`), and +0x1b4 -- the same field
//      guard (2) tests as a DWORD against -1 -- is re-read here as a WORD.
//  (5) The tail materialises 2.5f ONCE in a register (`mov eax,0x40200000`) and stores it to BOTH
//      +0x1a8 and +0x1ac.
void cLegoRacer::TriggerShield(float /*duration*/)
{
    if (m_shieldTexture == -1 || !gpRaceData->m_storyActive)
        return;
    if (m_i64 != 2) {
        cStoryManager *story = gTheGameManager.m_storyMgr;
        if (!story->m_current.m_carUpgrades.HasCarUpgrade(1))
            return;
    }
    if (m_shieldTimeLeft > 0.0f)
        return;

    sRacerForcedTexture tex(1, (short)m_shieldTexture, 0, 0);
    SetForcedTexture(tex);
    SetForcedMaterial(m_shieldMaterial);
    UpdateShield();
    m_shieldTimeLeft = 2.5f;
    m_shieldDuration = 2.5f;
}

// [inferred] the 8-byte outgoing argument the "HIT A PICKUP" arm builds on the stack -- the ENTIRE
// frame (`sub esp,8`). It is the SAME struct src/weapons/WeaponsManager.cpp calls sWmMsgParam and
// reads back for PLAYER WANTS WEAPON; spelled locally rather than promoted, since neither TU owns it.

// [inferred] the object at 0x005544b4. **DELIBERATELY NOT NAMED**: three TUs already spell this global
// three different ways (g_gravitySource5544b4 in LegoCar.cpp, g_bonusOwner5544b4, g_bonusTimerObj5544b4),
// so it has no settled typed home and this TU does not invent a fourth. Address-named, cast at use.
// g_obj5544b4: storage is a cGameManager member -- reached as gTheGameManager.<member> (split-variable fix 2026-12-04)

#include "LegoObjectMessages.h"   // LRMSG_* message-name globals
#include "BonusGames.h"           // cBonusGameManager::ProcessPickup (slot 26) / DropAllPickups (slot 27)

// cLegoRacer::ProcessMessage(String24&, void*)  (OG 0x0044a280, 0x236, ends `c2 08 00` at 0x0044a4b3;
// PS2 ProcessMessage__10cLegoRacerFR8String24Pv 0x28ad20, 1204 bytes)
//
// The racer's reaction to every gameplay collision message. **NINE ARMS, AND ONLY ONE OF THEM RETURNS**
// -- every other arm falls through into the next compare, so these are nine INDEPENDENT `if`
// statements, not a chain. Written as a chain VC6 emits a `ret 8` per arm and the tail cannot match.
//
// The whole frame is `sub esp,8`: the single 8-byte struct arm 1 builds.
void cLegoRacer::ProcessMessage(String24 &msg, void *param)
{
    if (msg == LRMSG_HitPickup) {
        // SHORT-CIRCUIT `||`: the OG tests the pointer, jumps INTO the body when it is null, and only
        // then compares the far field -- so the null check cannot be a separate nested `if`.
        cRacerGhostCar *o = m_ghostCar;
        if (o == 0 || o->m_mode != 2) {
            sRacerWantsWeapon s;
            s.racer = this;
            s.pickup = (cWeaponPickup *)param;
            gTheGameManager.m_weaponsMgr->ProcessMessage(LRMSG_PlayerWantsWeapon, &s);
        }
    }

    // THE ONLY ARM THAT RETURNS, on both paths.
    if (msg == LRMSG_HitRacer) {
        if (gTheGameManager.m_gameMode == 6) {
            gTheGameManager.m_bonusGameMgr->DropAllPickups();
            return;
        }
        cLegoWeapon *w = gTheGameManager.m_weaponsMgr->DoesRacerHaveAWeapon((cLegoRacer *)this);
        if (w != 0)
            w->ProcessMessage(LRMSG_HitRacer, param);
        return;
    }

    if (msg == LRMSG_HitGoldenBrick) {
        if (m_racerControl == 1) {
            PlaySound(RacerSoundGoldenBrick);
            gTheGameManager.m_storyMgr->GoldenBrickCollected((cGoldenBrick *)param);
        }
    }

    if (msg == LRMSG_HitBonusVortex) {
        if (m_racerControl == 1)
            gTheGameManager.m_storyMgr->BonusVortexActivated((const cBonusVortex *)param);
    }

    if (msg == LRMSG_HitByCorkScrew)
        HitRacerWithWeapon(4, 255.0f, 0);

    if (msg == LRMSG_HitBySlizer) {
        HitRacerWithWeapon(5, 0.0f, 0);
        ((cLegoWeapon *)param)->DeactivateWeapon();   // param = the cWeaponSlizer (WeaponSlizer.cpp sends `this`)
    }

    if (msg == LRMSG_HitByBloodhound)
        HitRacerWithWeapon(3, 170.0f, 0);

    if (msg == LRMSG_HitIceSpike)
        HitRacerWithWeapon(9, 200.0f, 0);

    if (msg == LRMSG_HitBonusPickup) {
        if (m_racerControl == 1)
            gTheGameManager.m_bonusGameMgr->ProcessPickup(param);
    }
}

// cRacerGhostCar::OverlayGhostDataForFrame(cLegoRacer*)  (OG 0x0044a5f0, PS2 0x0028b380) -- play the ghost back:
// on every stored frame take the record as is, in between interpolate between the last two records; at the
// end of the recording stop. The final record is spaced by m_lap frames instead of 3.
void cRacerGhostCar::OverlayGhostDataForFrame(cLegoRacer *racer)
{
    if (m_writeIndex == (unsigned int)m_numRecords) {
        m_state = 0;
        racer->m_f70 = 1.0f;
    } else {
        int step = (m_writeIndex >= (unsigned int)(m_numRecords - 1)) ? m_lap : 3;
        if (m_frameCount % (unsigned int)step == 0) {
            m_samplePos = m_records[m_writeIndex].pos;
            m_sampleDir = m_records[m_writeIndex].dir;
            m_writeIndex++;
        } else {
            Quaternion to;
            to = m_records[m_writeIndex].dir;
            Quaternion from;
            from = m_records[m_writeIndex - 1].dir;
            float t = (float)(int)(m_frameCount % (unsigned int)step) / (float)step;
            m_samplePos.LinearInterpolation(m_records[m_writeIndex].pos, m_records[m_writeIndex - 1].pos, t);
            m_sampleDir.LinearInterpolatation(to, from, t);
            racer->m_f70 = 0.75f;
        }
        m_frameCount++;
    }
}

// cRacerGhostCar::GenerateGhostDataForFrame()  (OG 0x0044a710, 0x68; PS2 0x0028b540) -- keep every third frame of
// the race as a ghost record.
void cRacerGhostCar::GenerateGhostDataForFrame()
{
    if (gTheGameManager.m_raceMgr->m_state == 2 && m_writeIndex < 18000) {
        if (m_frameCount % 3 == 0) {
            m_records[m_writeIndex].pos = m_samplePos;
            m_records[m_writeIndex++].dir = m_sampleDir;
        }
        m_frameCount++;
    }
}
