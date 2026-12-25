// Race Start.cpp — cStartLightsManager (the start-line lights sequence). PS2 twin Race Start.cpp. Anchored by
// GetObjectSize = `mov eax,0xb8; ret` (unique @0x0040f390, single vtable ref). GetObjectSize sweep.

#ifndef RACESTART_H
#define RACESTART_H
#include "LayoutCheck.h"

#include "Renderer.h"                 // cRenderer::UnloadTexture (0x004c0ee0)
#include "SoundInterface.h"           // cSoundInterface::GetSoundSystem + StopSound (slot 15)
#include "Object.h"                   // canonical cObject spine (non-virtual ShutDownObject 0x004a2fe0)

// gTheGameManager singleton @0x005543f8 (multi-view hand-rolled singleton — different TUs cast it to a local view,
// cf. cSavePathBuilder in Application.cpp). Canonical type is cGameManager (GameControl.h); here only its
// ReinitialiseObjectsAndManagers @0x004086e0 is needed, so a local declared-only view avoids the heavy include.
#include "GameControl.h"   // cGameManager + gTheGameManager @0x005543f8 (OBJECT, not a pointer)
struct cRaceManager;   // fwd -- the real class @0x00554474 (RaceControl.h owns it;
                       // forward-declared here to avoid an include cycle)

// The second argument of SetLightColour (LR2.MAP: 18eStartLightsColour). Value names [inferred].
enum eStartLightsColour {
    StartLightsOff,
    StartLightsRed,
    StartLightsGreen
};

// cStartLights -- the six start-light particles, EMBEDDED in cStartLightsManager at +0x5c (vtable 0x0052f900:
// cStartLights::Render 0x0040ef50 is its slot 2). PS2 Race Start.cpp / cStartLights. Polymorphic but with a
// TRIVIAL dtor: ~cStartLightsManager (0x0040f3c0, 0xb bytes) does no vptr restore for it.
// NOTE: worklist.py proposes PC 0x004041e0 for Initialise -- that is a MIS-ATTRIBUTION (0x004041e0 is
// a 4-argument struct-copy helper, not this). The real address is 0x0040ed60, located via the callers
// of cParticleManager::GetParticle (0x004bd4f0).
struct cParticle;
#include "EffectRenderer.h"
struct cStartLightsManager;
struct cCheckPoint;
struct cStartLights : cEffectRenderer {
    virtual void Initialise();           // slot 0, PC 0x0040ed60
    virtual int Update();                  // slot 1 (+0x04), PC 0x0040edb0, PAL 0x002b32e0
    virtual void Render();               // slot 2 (+0x08)  0x0040ef50 -- frustum-cull then submit slot 0
    virtual void RenderDirectly(void *); // slot 3, PC 0x0040f010, PAL 0x002b3830
    virtual void Shutdown();             // slot 4, PC 0x0040f0a0, PAL 0x002b3900
    cParticle *m_particles[6];           // +0x04..+0x18  light particles from gParticleManager
    int        m_numParticles;           // +0x1c  how many slots Initialise filled
    int        m_20;                     // +0x20  cleared by the ctor, not read yet
    int        m_state;                  // +0x24  sequence state (Render draws only when 1)
    float      m_brightness;               // +0x28, read by Update
    cStartLightsManager *m_manager;         // +0x2c, ctor stores the containing manager
    cStartLights(cStartLightsManager *manager)   // inlined in cStartLightsManager's ctor 0x0040f320
        : m_numParticles(0), m_20(0), m_state(0), m_manager(manager)
    {
        for (int i = 0; i < 6; i++)
            m_particles[i] = 0;
    }
    // [inferred] Scalar setter, inlined by the manager (PC 0x40ffe2).
    void SetBrightness(float brightness) { m_brightness = brightness; }
    void SetupLights();                  // 0x0040f0e0 (PS2 SetupLights__12cStartLightsFv 0x2b3970)
};

#include "SoundEffect.h"   // real start/stop sound handle

// cObject-derived game object (name "Start Lights Manager" @0x53eabc, ctor 0x0040f320, vtable 0x0052f8ac,
// size 0xb8, embedded cStartLights w/ vtable 0x0052f900 @+0x5c). ??_G scalar-deleting-dtor 0x0040f3a0
// (compiler-emitted); real ~cStartLightsManager 0x0040f3c0. Field names [inferred] from use.
struct cStartLightsManager : cObject {
    cCheckPoint   *m_checkPoint;         // +0x58, selected lap checkpoint (Begin / SetupLights)
    cStartLights   m_lights;             // +0x5c..+0x8b embedded light bank
    cMaterial     *m_lightSlots[3];      // +0x8c  per-light records (SetLightColour writes a colour at +0x30)
    int            m_sequence;           // +0x98  (End resets to -1)
    float          m_sequenceTimeRemaining; // +0x9c  seconds until the next light [inferred]
    cSoundEffect *m_sound321;           // +0xa0  "321.vag"; two members, not an array: the ctor initialises both before
    cSoundEffect *m_soundGo;            // +0xa4  "Go.vag"   its vptr store, which VC6 only does for named members
    int            m_coloursInitialised; // +0xa8, first update binds the lap line and clears light colours
    cObject       *m_lightObject;        // +0xac  child game object (cLight embedded at +0x58, colour at +0x68)
    int            m_texture;            // +0xb0  texture handle (ShutDownObject unloads it)
    float          m_brightness;         // +0xb4  colour scale (SetLightColour)

    virtual void InitialiseObject();             // InitialiseObject, PC 0x0040f3d0
    virtual ~cStartLightsManager();      // 0x0040f3c0
    void LoadStartSounds();              // 0x0040f7e0 (PS2 0x2b4290) -- declared-only
    // The PAL map names sInitStartLightsManager for this constructor. The current declaration uses its base.
    cStartLightsManager(sInitCObject *init);   // 0x0040f320
    virtual int GetObjectSize() { return 0xb8; }   // 0x0040f390 (PS2 cStartLightsManager::GetObjectSize) -- return 0xb8
    void ShutDownObject();                  // 0x0040f790 (vtable slot 7)
    void RemoveStartSounds();               // 0x0040fb70 — stop the two start sounds @+0xa4/+0xa0
    virtual int UpdateObject(float dt);       // 0x0040fdd0 (PAL 0x002b4980)
    void Render();                          // 0x00410330 (vtable slot 12) — forward to sub-object @+0x5c
    // 0x00410090 -- ORACLE-ATTESTED (t233): `SetLightColour__19cStartLightsManagerFi18eStartLightsColour`
    // in Race Start.cpp. The old positional name `SetLightColour` and its `int on` second parameter were
    // both wrong: the body dispatches the second argument against 0 and 2, so it is an ENUM, not a flag
    // (0 = off, 2 = green, else red). The parameter TYPE stays `int` -- no placeholder enum is invented
    // here [[placeholder-enum-cast-convention]]; only the misleading spelling is fixed.
    void SetLightColour(int index, eStartLightsColour colour);
    void End();                             // 0x00410040 cStartLightsManager::End() (ORACLE-NAMED t1080)
    void Begin(int mode);                   // 0x0040fbc0 (PAL 0x002b4780)
    float CalcCurrPossStartLinePower();     // 0x00410280
};

// The PAL constructor at 0x002b4f00 names the descriptor. cRaceManager::InitialiseObject
// copies the complete sInitCObject (0x34 bytes) into it on both platforms.
struct sInitStartOfRace : sInitCObject {
    sInitStartOfRace(const sInitCObject &base) : sInitCObject(base) {}
};

struct cEventList;

// cRaceManager stores its "Start of Race Manager" pointer at +0x6c. The start object's PC vtable is 0x0052f964.
struct cStartOfRace : cObject {
    int                  m_state;           // +0x58  start sequence state (End sets 6 = ended) [inferred]
    float                m_elapsedTime;     // +0x5c  time accumulated in the current state [inferred]
    cStartLightsManager *m_lightsMgr;       // +0x60  built by InitialiseObject
    cEventList          *m_script;          // +0x64  UpdateObject saves the result of GetStartOfRaceScript [inferred]

    cStartOfRace(sInitStartOfRace *init);   // 0x00410340
    virtual ~cStartOfRace();                // 0x004103b0 (??_G 0x00410390 is compiler-emitted)
    virtual void InitialiseObject();                // InitialiseObject, 0x004103c0
    virtual int  UpdateObject(float dt);        // UpdateObject, 0x004104a0
    virtual void ShutDownObject();                // ShutDownObject, 0x00410470
    virtual int  GetObjectSize();           // slot 20, 0x00410380
    void End();                             // 0x004107b0 — mark ended (state@+0x58=6) + reset the lights mgr @+0x60
    void RestartTimersAndObjects();         // 0x004107c0 — reinit all objects/managers + reset the frame timer
    cEventList *GetStartOfRaceScript();     // 0x00410810 (PAL 0x002b57f0)
};

LR2_CHECK(sizeof(cStartLights) == 0x30);
LR2_CHECK(sizeof(cStartLightsManager) == 0xb8);
LR2_CHECK(sizeof(sInitStartOfRace) == 0x34);
LR2_CHECK(sizeof(cStartOfRace) == 0x68);

#endif // RACESTART_H
