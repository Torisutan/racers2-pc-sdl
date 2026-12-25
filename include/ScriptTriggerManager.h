#ifndef LR2_SCRIPTTRIGGERMANAGER_H
#define LR2_SCRIPTTRIGGERMANAGER_H
#include "LayoutCheck.h"

#include "Renderer.h"   // cRenderer spine + the attested singleton gpRenderer (0x00549dfc)

#include "Object.h"   // cObject spine -- the real base teardown (cObject::ShutDownObject 0x004a2fe0)

// Script Trigger Manager.cpp — cTriggerManager (Meyers singleton; force-feedback + trigger overlays/particles).
// PS2 twin Script Trigger Manager.cpp / cTriggerManager. cObject-derived. Canonical home for the cTriggerManager
// struct (was a local declared-only view in ScriptedEventList.cpp — now included from there). Backend base.

#include "SoundInterface.h"   // cSoundInterface::GetSoundSystem + SfxRemoveAllFromObj (slot 16) — ShutDownObject
#include "Particles.h"        // gParticleManager (0x0067a318) + FreeParticle (0x004bd590)

// ShutDownObject / SetFFEffectEnabled callees (uniquely-named declared-only views, reloc-masked).
#include "Overlay.h"   // cOverlay::Free 0x004b2e00 / SetVisibility 0x004b2e20
                       // (the former cTMOverlay view; its `SetVisible` was an inferred name)

// The +0x78 sub-object is a cSoundEffect: the three slots its users call -- 7 SetPitch(float) (SetFFSoundPitch),
// 13 and 14 (SetFFEffectEnabled on/off) -- are exactly cSoundEffect's SetPitch / StartSound / StopSound.
// The cTMFFSub view was retired 2026-12-11.
#include "SoundEffect.h"


struct cLegoRacer;

// cObject-derived (PS2 twin; RealDtor tail-jumps cObject::~cObject 0x004a2ed0). Extent 0x84 = the
// `operator new(0x84)` in Instance(). Own fields read off the bodies in this TU and the consumers
// GameControl.cpp (+0x58/+0x5c stores), ScriptTrigger.cpp (+0x5c/+0x7c) and SandyBonusGame.cpp (+0x7c).
// Names [inferred] from use.
struct cTriggerManager : cObject {
    cTriggerManager();                      // FUN_0047e2f0 [declared-only default ctor; masked reloc]
    static cTriggerManager *Instance();     // FUN_0047e360 Meyers singleton
    static void Delete();                   // FUN_0047e3b0 (static) shut down + scalar-delete the singleton, null it
    void SetFFEffectEnabled(int enabled);   // FUN_0047e770 thiscall [declared-only]
    void SetFFSoundPitch(float pitch);      // 0x0047e7c0 thiscall
    // 0x0047e680 (vtable slot 6; PS2 UpdateObject__15cTriggerManagerFf 0x2d9c30) -- advance the trigger
    // ripple: accumulate dt into +0x64, drive a sine off it, fold the |result| into the +0x68 phase wrapped
    // to [0,1), then scroll the three trigger overlays (+0x6c..+0x74) a third of a cycle apart. Returns 1.
    int  UpdateObject(float dt);            // 0x0047e680
    void InitialiseObject();     // 0x0047e3e0 (slot 4) three hidden overlays, the fast-forward sound, the marker particle
    void ShutDownObject();       // 0x0047e620 (slot 7) base + free 3 overlays + stop sounds + unload texture + free particle
    // 0x0047e350 (vtable 0x005331f0). A real virtual dtor on the cObject base: the empty body makes VC6 emit
    // the vptr store and the tail jmp to ~cObject; MSVC derives ??_G 0x0047e330 from it.
    virtual ~cTriggerManager();

    int         m_storyMode;      // +0x58  GameControl sets 1 (story race) / 0 around the race start
    cLegoRacer *m_racer;          // +0x5c  the player racer (gpRaceData->m_racers[0]); cScriptTrigger::Activate
                                  //        hands it to the event list
    int         m_ffEnabled;      // +0x60  SetFFEffectEnabled; UpdateObject idles while 0
    float       m_rippleClock;    // +0x64  UpdateObject accumulates dt
    float       m_ripplePhase;    // +0x68  wrapped to [0,1)
    cOverlay   *m_overlays[3];    // +0x6c  the three trigger overlays (scrolled a third of a cycle apart)
    cSoundEffect *m_ffSub;        // +0x78  the "FF" looping sound (pitch / start / stop)
    cParticle  *m_marker;         // +0x7c  shared trigger marker particle (position written @+0x10 by Render)
    int         m_texture;        // +0x80  trigger texture id (unloaded in ShutDownObject)
};
LR2_CHECK(sizeof(cTriggerManager) == 0x84);

extern cTriggerManager *g_triggerManager;   // 0x00572d08 (the singleton)

#endif // LR2_SCRIPTTRIGGERMANAGER_H
