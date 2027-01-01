#ifndef LR2_LEGORACER_H
#define LR2_LEGORACER_H
#include "LayoutCheck.h"
#include "TextureBlends.h"

#include "Renderer.h"   // cRenderer spine + gpRenderer (0x00549dfc)
#include "RaceData.h"   // sRacePlayerRecord (sInitLegoRacer)

#include "Object.h"   // cObject spine -- the real base teardown (cObject::ShutDownObject 0x004a2fe0)

// cLegoRacer — the player/AI racer game object (Lego Racer.cpp; a cLegoCar subclass). Modelled FLAT
// (non-polymorphic) so the accessor bodies keep their raw-offset codegen; slot vcalls go through the
// placeholder-virtual VIEW cLegoRacerVT (the OG primary vtable @*this). Unified 2026-07-19 (was a flat
// owner model in LegoRacer.cpp + a separate polymorphic consumer view in BonusGames.h — both now use
// the flat class + the shared view; BonusGames' "SetControlLock" is FreezeC, slot 29 / +0x74).
#include "ControlData.h"
#include "MagnaTrack.h"
struct cGeneralMobile;
struct Vector;
struct Quaternion;



// The renderer as ShutdownShield uses it (declared-only view; masked reloc vcalls are direct thiscalls here).

#include "MobilePhysics.h"   // sPhysicalSurfaceProps -- embedded at cLegoRacer+0xe4
#include "EdgeControlData.h" // sEdgeControlData -- the edge half of each cLegoRacer control bank
#include "InputDevice.h"     // cInputDevice (cLegoRacerFeedback)
#include "ControlGeneric.h"  // cControlInterface, cController (GetForceFeedbackDevice)
#include "Random.h"          // cRandomWrapper (cLegoRacerFeedback::ApplyImpact)

struct cAISupervisor;
struct cCheckPointObjectInfo;
struct cRacerGhostCar;

// [inferred] the 8-byte forced-texture override (cLegoRacer +0x1c4). SetForcedTexture copies it as two
// dwords, ResetForcedTexture clears `mode` (dword) and `texture` (WORD) to -1, the ctor 0x004484b0 seeds
// b6/b7 = 0x0f / 3. Same shape as cLegoMiniFig's pair (Minifigs.cpp).
struct sRacerForcedTexture : cTextureBlend {   // map type -1 = no override, 1 = shield; texture -1 = none
    sRacerForcedTexture(int mode, short texture, unsigned char b6, unsigned char b7)
    {
        m_mapType = mode;
        m_state.m_texture = texture;
        m_state.m_b6 = b6;
        m_state.m_b7 = b7;
    }
};
LR2_CHECK(sizeof(sRacerForcedTexture) == 8);

// cLegoRacerFeedback -- the racer's rage force-feedback latch, embedded at cLegoRacer+0x1ec. Class and
// SetRagePower from LR2.MAP (SetRagePower__18cLegoRacerFeedbackFf, Minifigs.cpp, multidef = header inline);
// body shape from the PS2 copy 0x291f20. The PC inlines it into cLegoSkeleton::SetFeedback 0x00451800.
// Member names [inferred].
struct cLegoRacerFeedback {
    cLegoRacerFeedback() : m_active(0), m_device(0) {}   // [inferred] in place in the cLegoRacer ctor 0x004484b0
    int           m_active;     // +0x00  1 while the sine effect runs
    cInputDevice *m_device;     // +0x04
    void SetDevice(cInputDevice *device) { m_device = device; }   // [inferred, inlining evidence only] cLegoRacer::InitialiseObject 0x00448980
    void SetRagePower(float rage)
    {
        if (m_device != 0) {
            if (rage <= 0.0f) {
                if (m_device != 0) {
                    m_device->RemoveSinePeriodic();
                    m_active = 0;
                }
            } else if (m_active == 0) {
                m_device->ApplySinePeriodic(100.0f, 0.5f);
                m_active = 1;
            }
        }
    }
    // The three effects cLegoCar::SetFeedback 0x00445640 drives. Retail works out this object's address there for
    // each of them. Names [inferred].
    void ApplyImpact(float impact)
    {
        if (m_device != 0 && impact >= 5.0f) {
            impact = (impact - 5.0f) / 45.0f;
            if (impact > 1.0f)
                impact = 1.0f;
            if (cRandomWrapper::GetRandomWrapper()->GetNonCriticalRandFloat(1.0f) > 0.5f)
                impact *= -1.0f;
            m_device->ApplyJolt(impact);
        }
    }
    void SetFriction(float speed, float grip)
    {
        if (m_device != 0) {
            if (grip < 0.2f)
                grip = 0.2f;
            float friction = (speed / grip - 100.0f) / -99.0f;
            if (friction > 0.5f)
                friction = 0.5f;
            if (friction < 0.0f)
                friction = 0.0f;
            m_device->ApplyFriction(friction);
        }
    }
    void SetSpring(float speed, float grip)
    {
        if (m_device != 0) {
            if (grip < 0.1f)
                grip = 0.1f;
            speed *= grip;
            speed = (speed - 1.0f) / 19.0f;
            if (speed > 1.0f)
                speed = 1.0f;
            if (speed < 0.0f)
                speed = 0.0f;
            m_device->ApplySpring(speed);
        }
    }
};

#include "InitCObject.h"   // sInitCObject -- the base of the racer init descriptor
struct cCamera;
struct cController;

// sInitLegoRacer -- the racer init descriptor. PS2 attests the type through all four ctors
// (__ct__10cLegoRacerFP14sInitLegoRacer and the Normal/Mech/Berg overloads). cLegoRacer::CreateARacer
// 0x004487b0 (PS2 0x00288c20) fills one per player slot -- cGameManager::m_playerRecords[] -- from the
// race-data player record and hands it to the selected subclass ctor. Fields after the sInitCObject base
// are read off those stores; names follow their sRacePlayerRecord sources [inferred].
struct sInitLegoRacer : sInitCObject {
    int          playerIndex;   // +0x34  <- sRacePlayerRecord::m_playerIndex
    int          unk38;         // +0x38  <- m_unk04
    int          racerKind;     // +0x3c  <- m_racerKind (selects Normal 1/3/5/6, Mech 2, Berg 4)
    int          control;       // +0x40  <- m_control
    unsigned     ghostHandle;   // +0x44  <- m_unk18 (non-zero: cRacerGhostCar(handle) is attached)
    cCamera     *camera;        // +0x48  the viewport camera (gTheGameManager.m_cameras[m_viewport]) or 0
    int          playerFlag;    // +0x4c  <- m_playerFlag
    float        upgrades[3];   // +0x50  <- m_upgrades

    // Inline in cGameManager::InitialiseObject 0x00407250 (PS2 0x002b5ef0); unk38 is left alone there.
    sInitLegoRacer(const sInitCObject &base, const sRacePlayerRecord &player)
        : sInitCObject(base), playerIndex(player.m_playerIndex), racerKind(player.m_racerKind),
          control(player.m_control), ghostHandle((unsigned int)player.m_unk18), camera(0), playerFlag(player.m_playerFlag)
    {
        upgrades[0] = player.m_upgrades[0];
        upgrades[1] = player.m_upgrades[1];
        upgrades[2] = player.m_upgrades[2];
    }
};
struct cLegoRacer : cObject {
    // The CD music is turned down while a racer sound plays (LR2.MAP names; types [inferred]).
    static float m_CDMutedForFanfare;             // 0x0056ec44  time left, 0 = music at full volume
    static float m_CDOrigVolBeforeMute;           // 0x0056ec48  volume to go back to
    static const cLegoRacer *m_CDMuteLastRacer;   // 0x0056ec4c  the racer that counts the time down

    // PC vtable 0x005318b0; cObject supplies slots 0..19. These declarations recover the named racer
    // slots directly from the reviewed hierarchy and race call-site evidence.
    virtual int GetObjectSize() { return 0x1f4; }
    virtual Vector *GetPosition() { return &m_position; }            // 0x00445f10 (PS2 0x00286a00)
    virtual Quaternion *GetOrientation() { return &m_orientation; }  // 0x00445f20 (PS2 0x00286a10)
    virtual void SetPosition(const Vector &pos, int update) = 0;
    virtual void SetOrientation(const Quaternion &orientation, int update) = 0;
    virtual void RepairRacer() = 0;
    virtual void HitThePits(float dt) = 0;
    virtual void TurboBoost(float amount) = 0;             // slot 27, PC 0x00410726
    virtual void SetDefaultMode() = 0;
    void KeepInStep() const;                               // port: for a car that is out or has finished while others drive
    virtual void StopPlayerMoving(int stop) = 0;           // slot 29, PC 0x004104e8
    virtual void KillPlayerMotion() = 0;
    virtual void SetIgnorePlayerInputs(int ignore) = 0;    // slot 31, PC 0x004104df
    virtual void HitRacerWithWeapon(int weapon, float strength, void *source) = 0;
    // ADDITIVE 27.11.2026 (Game Control.cpp raw cleanup): the racer's player slot, the index into
    // cGameManager::m_controllers[8] (Set/Assign/UnassignController guard it < 8). [name inferred]
    int  m_playerSlot;                             // +0x58
    int  m_networkPlayerId;                        // +0x5c [inferred], passed to NetworkRacerFinished
    // ---- 30.11.2026 (Lego Racer.cpp raw cleanup). Offsets read off the PC bodies; roles from the PS2
    // twins (InitialiseObject 0x288e80, GetCinematicInterestRating 0x28b7d0), which use the SAME offsets
    // for this span. Names [inferred] unless noted.
    int  m_i60;                                    // +0x60  CreateARacer copies it from the ghost's source racer
    int  m_i64;                                    // +0x64  PS2 InitialiseObject: player record word; ==2 lets the
                                                   //   racer carry a shield (CanHaveShield/TriggerShield). TODO
    // +0x68 the racer control mode SetRacerControl (attested) stores: 1 = player, 2 = AI. Was m_i68.
    // cLegoCar::CollisionCallBack 0x00444a00 tests ==1 in game mode 6.
    int  m_racerControl;                           // +0x68
    int  m_raceResult;                             // +0x6c  1 = won the race (cStoryManager InformRaceResult /
                                                   //   DoINeedToPlayTheCredits test ==1) [name inferred]
    // [inferred] Fade accessors: PC car UpdateObject transfers these through x87.
    float GetFadeAmount() const { return m_f70; }
    float GetShieldStrength() const { return m_shieldStrength; }
    // [inferred] name, after cGeneralMobileFadable::ShowInCameraOnly; cWeaponStealth::UpdateObject 0x0048e120.
    void ShowInCameraOnly(struct cCamera *camera) { m_i80 = 0; m_fadeCamera = camera; }
    int GetNetworkPlayerId() const { return m_networkPlayerId; }
    static constexpr unsigned int RACER_ABSENT = 0x40000000;        // port, in m_flags: nothing comes from its player over the network
    static bool IsAnybodyDriving();     // port: a player, here or at another computer
    bool IsDrivenByComputer() const { return m_racerControl == 2 || (m_flags & RACER_ABSENT) != 0; }        // port
    // [inferred] UpdateObject keeps no copy of the mobile: 0x004493f4 and 0x00449408 read it again.
    cGeneralMobile *GetMobile() const { return m_mobile; }
    // [inferred] cLegoCar::InitialiseObject 0x00440d13 reads the whole number before it makes a digit of it.
    int GetPlayerSlot() const { return m_playerSlot; }
    // [inferred] cLegoCar::InitialiseObject 0x004423de copies these two to the car through x87.
    // [inferred, inlining evidence only] cLegoWheel::UpdatePhysics 0x0044bac5.
    float GetDriveAndBrakeScale() const { return m_driveAndBrakeScale; }
    float GetGrip() const { return m_f74; }
    float GetArmour() const { return m_f78; }
    float m_f70;                                   // +0x70  ResetGhostCar sets 1.0f for a playback ghost. TODO
    float m_f74;                                   // +0x74  cLegoCar::InitialiseObject copies it to the car (f_21c). Role TODO
    float m_f78;                                   // +0x78  >0 lets the racer carry a shield (CanHaveShield). TODO
    float m_cornerSpeedBias;                       // +0x7c  [inferred] scales AI slowdown and feeds LegoCar f_218
    // +0x80 set to 1 by cWeaponStealth::ProcessMessage 0x0048e3a0 on the racer bound to the stealth weapon
    // when it steals one (PS2 twin same offset). [role inferred] TODO
    int  m_i80;                                    // +0x80
    struct cCamera *m_fadeCamera;                  // +0x84 [inferred], propagated to car and wheels
    cAISupervisor *m_aiSupervisor;                 // +0x88  PS2 InitialiseObject: GetcObject(...) per game mode
    cObject *m_obj8c;                              // +0x8c  [inferred] owned cObject: ShutDownObject shuts it down (slot 7) then `delete`s it; PS2 reaches its vptr at +0x54 = cObject
    // ADDITIVE 04.12.2026: the racer's AI-object NAME. cLegoBergRacer::InitialiseObject 0x0043e100 (PS2
    // 0x00360210) assigns String24("cBergAIObject") into it (24-byte copy). [name inferred]
    String24 m_aiName;                             // +0x90..+0xa7
    // +0xa8 the racer's chase camera. ATTESTED by use: cLegoNormalRacer::SetModeOnFoot/SetModeDriving
    // (0x00447930/0x00447990, PS2 twins identical) store the minifig/car into [+0xa8]+0x180, which is
    // cCamera::m_target (GetTargetCameraMode 0x004ba120 vcalls through it). Name [inferred].
    struct cCamera *m_camera;                      // +0xa8
    int  m_camOneShot;                             // +0xac  chase-camera one-shot reset flag
    // Two raw frames, each with its decoded edge masks. Names [inferred]. Direct members: the ctor expands
    // cControlData::ClearData in place here, one level deeper it would only call it.
    cControlData     m_playerControl;              // +0xb0  what the controller says
    sEdgeControlData m_playerEdge;                 // +0xb4
    cControlData     m_aiControl;                  // +0xc4  what the AI object says
    sEdgeControlData m_aiEdge;                     // +0xc8
    unsigned m_flags;                              // +0xd8  bit0 ignore controller inputs, bit2/bit8 camera
    int  m_cameraMode;                             // +0xdc  5 = cut scene (BeginCutScene), 2 = rated 3
    int  m_savedCameraMode;                        // +0xe0  BeginCutScene saves, EndCutScene restores
    // +0xe4 the racer's current surface properties (an sPhysicalSurfaceProps, 0x14): cLegoWheel::
    // CollisionEffectCallBack 0x0044c630 reads its m_magnitude (+0x08) and m_colour (+0x0c) off this record.
    sPhysicalSurfaceProps m_surfaceFX;             // +0xe4..+0xf7
    cMagnaTrack m_magnaTrack;                      // +0xf8 UpdateObject calls Reset on it
    float m_gripLoss;                              // +0x110 [inferred], subtracted from 1 by GetSurfaceGrip
    int  m_ghostRaceIndex;                         // +0x114 [inferred] CreateARacer copies the ghost's m_raceIndex
    int  m_ghostMode;                              // +0x118 [inferred] CreateARacer copies the ghost's m_mode
    cRacerGhostCar *m_ghostCar;                    // +0x11c  CreateARacer attaches it (0 = none)
    // +0x120 PS2 InitialiseObject (game mode 4): cCheckPointSupervisor::RegisterObject(mobile) result.
    cCheckPointObjectInfo *m_checkPointInfo;       // +0x120
    float m_startLinePower;                       // +0x124, PC StartOfRace countdown/light power
    float m_driveAndBrakeScale;                    // +0x128 [inferred], applied to both inputs
    float m_camFov;                                // +0x12c [inferred] smoothed chase-camera FOV (ProcessNormalRacerCamera
                                                   //   blends 0.75 of it with the speed FOV and writes it back + to cCamera::m_fov)
    // ADDITIVE 02.12.2026 (Lego Normal Racer.cpp raw cleanup). cLegoNormalRacer::SetPosition 0x00447a40
    // biases m_position by this Vector; SetOrientation 0x00447ac0 post-multiplies m_orientation by the
    // Quaternion via Quaternion::operator*= 0x004a5500 (PS2 0x002e44f0). Names [inferred].
    Vector     m_seatOffset;                       // +0x130..+0x13b
    Quaternion m_seatOrient;                       // +0x13c..+0x14b
    // ADDITIVE 30.11.2026: the racer's world position / orientation -- GetPosition 0x00445f10 and
    // GetOrientation 0x00445f20 return their ADDRESSES (`lea eax,[ecx+0x14c]` / `[ecx+0x158]`).
    Vector     m_position;                         // +0x14c..+0x157
    Quaternion m_orientation;                      // +0x158..+0x167
    // +0x168..+0x18b the chase-camera state ProcessNormalRacerCamera 0x00449750 keeps between frames (both
    // the cut and the chase bodies write them; whole-Vector copies). Names [inferred].
    Vector     m_camAim;                           // +0x168  camera target minus focus point
    Vector     m_camUp;                            // +0x174  last accepted up-vector
    Vector     m_camPos;                           // +0x180  smoothed camera position (read back from the camera)
    int        m_i18c;                             // +0x18c  not touched by any modelled body. TODO
    float GetRage() const { return m_rage; }       // [inferred] (cHUD::StartHUD 0x0042f490)
    float m_rage;                                  // +0x190  rage level [0,1] (UpdateRage / CheckRage)
    float m_rageStrength;                          // +0x194  0.5 at full rage, else 0.25 (CheckRage)
    float m_rageRequest;                           // +0x198  per-frame request; cinematic rating 6
    float m_rating19c;                             // +0x19c  >0 -> cinematic rating 10. TODO
    float m_rating1a0;                             // +0x1a0  >0 -> cinematic rating 9. TODO
    float m_rating1a4;                             // +0x1a4  >0 -> cinematic rating 5. TODO
    float m_shieldTimeLeft;                        // +0x1a8  counts down by the physics tick (UpdateShield)
    float m_shieldDuration;                        // +0x1ac  armed with the time left (TriggerShield: 2.5)
    float m_shieldStrength;                        // +0x1b0  overlay strength pushed to SetShieldAnimator
    int  m_shieldTexture;                          // +0x1b4 shield texture handle, -1 = this racer has no shield
                                                   //   (ShutdownShield unloads it; CollisionCallBack tests != -1)
    int  m_shieldMaterial;                         // +0x1b8  ShutdownShield unloads it
    int  m_cutCamState;                            // +0x1bc  (ProcessNormalRacerCamera)
    int  m_cutCamCounter;                          // +0x1c0  (ProcessNormalRacerCamera)
    sRacerForcedTexture m_forcedTexture;           // +0x1c4
    int  m_forcedMaterial;                         // +0x1cc  -1 = none
    struct cSoundEffect *m_sounds[6];              // +0x1d0..+0x1e7  indexed by eRacerSounds (slot 0 unused by PlaySound)
    cGeneralMobile *m_mobile;                      // +0x1e8  the racer's current vehicle mobile
    cLegoRacerFeedback m_feedback;                 // +0x1ec  (PS2 SetRagePower(this+0x1ec))
                                                   //   (ChangeCurrentMobile; AI/checkpoint registration key)
    // ORACLE-ATTESTED pair (LR2.MAP UpdateRage__10cLegoRacerFf / CheckRage__10cLegoRacerFf), sitting
    // between ProcessNormalRacerCamera and ProcessMessage in the roster -- and on PC in exactly that
    // order, in the hole between 0x00449750 (0xa09, ends 0x0044a159) and 0x0044a4c0 BeginCutScene.
    // The rage level itself is the float @+0x190, clamped to [0,1].
    // 0x004484b0 (PS2 __ct__10cLegoRacerFP14sInitLegoRacer 0x002887e0) [declared-only]. DECLARED 02.12.2026 so
    // derived racers (cLegoBergRacer/...) chain it as a real mem-initializer: without it the implicit default
    // ctor is NON-trivial (sPhysicalSurfaceProps m_surfaceFX has a ctor) and gets inlined into theirs.
    cLegoRacer(sInitLegoRacer *init);
    virtual int UpdateObject(float dt);                // slot 6 = PS2 UpdateObject__10cLegoRacerFf, PC 0x00448fc0
    void UpdateRage(float dt);                     // 0x44a160
    void CheckRage(float dt);                      // 0x44a1b0 [declared-only so far]
    int  GetCinematicInterestRating();             // 0x44a870
    void BeginCutScene();                          // 0x44a4c0
    void EndCutScene();                            // 0x44a4e0
    cControlData *GetControlData(int edge);        // 0x44a4f0
    struct sEdgeControlData *GetEdgeControlData(int edge);    // 0x44a520
    void SetIgnoreControllerInputs(int ignore);    // 0x44a550
    void SetRacerControl(int mode);                // 0x449640
    void ChangeCurrentMobile(cGeneralMobile *from, cGeneralMobile *to);  // 0x4496d0
    void FreezePlayer(int freeze);                 // 0x4496a0
    void SetForcedTexture(const cTextureBlend &texture);     // 0x44ace0 [inferred]
    void SetForcedMaterial(int material);          // 0x44ad00 [inferred]
    void ResetForcedTexture();                     // 0x44ad10
    void ResetForcedMaterial();                    // 0x44ad30
    int  CanHaveShield();                          // 0x44b060 -- 1 if the racer can carry a shield
    void InitialiseShield();                       // 0x44ad40
    void ShutdownShield();                         // 0x44ae80 -- if(CanHaveShield()) unload shield texture@+0x1b4 + material@+0x1b8
    void UpdateShield();                           // 0x44aec0 -- fade the shield overlay + expire it
    // 0x44afb0 (PS2 TriggerShield__10cLegoRacerFf) -- start the racer's shield. THE FLOAT IS ACCEPTED
    // AND NEVER READ: the body arms both timers with a literal 2.5f, not with the argument. The one
    // known call site (cLegoCar::CollisionCallBack 0x00444a00) passes 5.0f, which is discarded.
    void TriggerShield(float duration);            // 0x44afb0
    int  IsStealthy();                             // 0x44b0a0 -- 1 if the racer holds an active stealth weapon (state 7, sub-state 5)
    void StartSequenceInitiated();                 // 0x449730 -- notify this racer's AI object a start sequence began (AI-obj vtable +0x5c)
    // 0x004487b0 (PS2 CreateARacer__10cLegoRacerFi 0x00288c20). STATIC — the PS2 twin takes no `this`
    // (its only parameter indexes the session table), so this is a static member, not a method.
    // Return type is not attested (LR2.MAP demangles parameters only); cLegoRacer* is our own spine type.
    static cLegoRacer *CreateARacer(int idx);      // 0x004487b0
    void LoadSounds();                             // 0x44a920 (PS2 0x0028b8d0)
    void RemoveSounds();                           // 0x44ab90 -- stop + clear this racer's 6 sound handles (@+0x1d0..+0x1e4)
    void ShutDownObject();                         // 0x448f40 (cObject vtable slot 7; PS2 0x00289520)
    void InitialiseObject();                       // 0x448980 (cObject vtable slot 4; PS2 0x00288e80)
    cInputDevice *GetForceFeedbackDevice();        // PS2 0x002894c0; always inlined on PC, below
    // 0x0044a280 (PS2 ProcessMessage__10cLegoRacerFR8String24Pv 0x28ad20, 1204 bytes). NINE arms, each
    // an independent `if`; only the "HIT A RACER" arm returns. Declared NON-VIRTUAL like the rest of
    // this flat view -- the OG's `ret 8` __thiscall shape is what a plain member emits.
    void ProcessMessage(struct String24 &msg, void *param);   // 0x0044a280
    // cLegoRacer::eRacerSounds -- LR2.MAP PlaySound__C10cLegoRacerQ210cLegoRacer12eRacerSounds; the
    // enumerators are [inferred] from the callers.
    enum eRacerSounds {
        RacerSoundLap,          // no sound file; UpdateObject asks for it on every other lap
        RacerSoundFinalLap,
        RacerSoundWin,
        RacerSoundLose,
        RacerSoundGoldenBrick,
        RacerSoundCarBonus
    };
    void PlaySound(eRacerSounds snd) const;                  // 0x0044abd0 (PS2 0x0028bd80)
    // 0x00449750 -- ORACLE-NAMED: PS2 cLegoMiniFig::SpecialCameraControl 0x00290f40 calls
    // ProcessNormalRacerCamera__10cLegoRacerFP7cCameraRiff. ADDED 27.11.2026, non-virtual: no layout change.
    // Return type int as in the reconstruction (src/racer/LegoRacer.cpp sRacerCamOwner view).
    int  ProcessNormalRacerCamera(struct cCamera *cam, int &mode, float pitch, float speed);
    // Attested by LR2.MAP; no PC body of its own is identified (empty or folded, or not located). Return types [inferred].
    int  IsControllerStillConnected();             // PS2 0x0028c300
    int HasAIReachedTarget();                                           // LR2.MAP, unused; return type [inferred]
};
// cLegoRacer::GetForceFeedbackDevice()  (PS2 0x002894c0; inlined on PC) -- the player's own device, if it can push back.
inline cInputDevice *cLegoRacer::GetForceFeedbackDevice()
{
    if (m_racerControl != 1)
        return 0;
    cController *controller = g_controlInterface->GetController(this, 0, 0, 1);
    if (controller == 0)
        return 0;
    cInputDevice *device = controller->GetRealDevice();
    if (device == 0)
        return 0;
    if (device->IsAForceFeedbackDevice())
        return device;
    else
        return 0;
}

LR2_CHECK(offsetof(cLegoRacer, m_playerControl) == 0xb0);
LR2_CHECK(offsetof(cLegoRacer, m_ghostCar) == 0x11c);
LR2_CHECK(offsetof(cLegoRacer, m_position) == 0x14c);
LR2_CHECK(offsetof(cLegoRacer, m_rage) == 0x190);
LR2_CHECK(offsetof(cLegoRacer, m_forcedTexture) == 0x1c4);
LR2_CHECK(offsetof(cLegoRacer, m_mobile) == 0x1e8);
LR2_CHECK(offsetof(cLegoRacer, m_camera) == 0xa8);
LR2_CHECK(offsetof(cLegoRacer, m_seatOrient) == 0x13c);
LR2_CHECK(sizeof(cLegoRacer) == 0x1f4);   // GetObjectSize 0x004487a0

// cRacerGhostCar -- the per-racer ghost recorder/player (Lego Racer.cpp; PS2 class name attested,
// __ct__14cRacerGhostCarFUi). sizeof 0x46538 is the CreateARacer allocation. Moved here from
// src/racer/LegoRacer.cpp 30.11.2026 so cLegoRacer::ProcessMessage can read the mode through m_ghostCar.
// Member names [inferred] from GhostLapChecker 0x0044a780 / the ctor 0x0044a590.
struct sGhostRecord {
    Vector   pos;             // +0x00
    cCompressedQuat dir;      // +0x0c  packed orientation (cCompressedQuat::operator= 0x004a5380)
};
struct cRacerGhostCar {
    int          m_state;           // +0x00  header: 1 = slot holds a stored lap
    int          m_numRecords;      // +0x04
    unsigned     m_frameCount;      // +0x08  lap slot = frameCount % 3
    unsigned     m_writeIndex;      // +0x0c
    int          m_lap;             // +0x10
    sGhostRecord m_records[18000];  // +0x14  (288000 bytes; copied whole by GhostLapChecker)
    Vector       m_samplePos;       // +0x46514
    Quaternion   m_sampleDir;       // +0x46520
    int          m_mode;            // +0x46530  handle bits 3..4: 1 = recording, 2 = playback
    int          m_raceIndex;       // +0x46534  handle bits 0..1: gpRaceData racer slot

    cRacerGhostCar(unsigned handle);         // 0x44a590 (PS2 __ct__14cRacerGhostCarFUi 0x0028b2d0)
    void ResetGhostCar(cLegoRacer *racer);   // 0x44a5c0
    void OverlayGhostDataForFrame(cLegoRacer *racer); // 0x44a5f0 (PS2-attested)
    void GenerateGhostDataForFrame();         // 0x44a710 (PS2-attested)
    void GhostLapChecker(int store);         // 0x44a780
};
LR2_CHECK(offsetof(cRacerGhostCar, m_mode) == 0x46530);
LR2_CHECK(sizeof(cRacerGhostCar) == 0x46538);

extern const char *RacerSoundFiles[6];      // 0x00542c98 [inferred] indexed by eRacerSounds


#endif // LR2_LEGORACER_H
