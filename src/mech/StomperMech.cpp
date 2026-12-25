// Stomper Mech.cpp - cLegoStomperMech. PS2 twin Stomper Mech.cpp / cLegoStomperMech. Backend base.

#include "SoundEffect.h"   // cSoundEffect -- the per-step emitter
#include "StomperMech.h"
#include "FloatToInt.h"
#include "AnimMaster.h"
#include "MathsConstants.h"
#include "MiniFigConstants.h"
#include "SoundInterface.h"   // cSoundInterface::GetSoundSystem
#include "InitSoundEffect.h"
#include "Models.h"           // cModel (m_boundingBox, m_shadowInfo)
#include "ShadowInfo.h"
#include <string.h>           // strcpy, strupr

extern void *operator new(unsigned int size);                  // engine op-new wrapper (OG 0x004a4190)
inline void *operator new(unsigned int, void *p) { return p; } // placement new


// cLegoStomperMech::cLegoStomperMech(sInitLegoStomperMech&)  (OG 0x00491a60, 0x40; byte-PASS; was the
// unattested placeholder "cUnk53423c" tagged only by vtable 0x0053423c -- reconciled to the LR2.MAP-attested
// cLegoStomperMech class of this TU). Base-construct, install the primary vtable, zero five state fields, then
// install the secondary (MI) vtable @+0x58.
// Now a real cSkeleton subclass (include/StomperMech.h): the base call and both vptr stores are compiler-emitted.
cLegoStomperMech::cLegoStomperMech(sInitLegoStomperMech &init)
    : cSkeleton(init)
{
    m_stepCount = 0;
    m_stepIndex = 0;
    _unk2b0 = 0;
    m_cycleDone = 0;
    m_cycleEnd = 0;
}

// cLegoStomperMech::InitialiseObject()  (OG 0x00491ab0, 0x1691; PS2 0x002f7fa0, vtable slot 4) -- on the first call,
// tell the kind of walker from the start of the object's name and load its footstep sounds and step table. Then the
// skeleton set-up and, on the first call, the small shadow. The descriptor names are the PS2 statics.
void cLegoStomperMech::InitialiseObject()
{
    int created = 0;

    if (!m_State.flag23) {
        created = 1;
        cSoundInterface *sfx = cSoundInterface::GetSoundSystem(1);

        char name[256];
        strcpy(name, m_objName.d);
        strupr(name);

        char *type = name;
        if (type[0] == 'B' && type[1] == 'L' && type[2] == 'U' && type[3] == 'E')
            m_kind = 1;
        else if (type[0] == 'H' && type[1] == 'O' && type[2] == 'P' && type[3] == 'P' && type[4] == 'E' && type[5] == 'R')
            m_kind = 2;
        else if (type[0] == 'B' && type[1] == 'E' && type[2] == 'A' && type[3] == 'S' && type[4] == 'T')
            m_kind = 3;
        else if (type[0] == 'T' && type[1] == 'R' && type[2] == 'E' && type[3] == 'X')
            m_kind = 4;
        else if (type[0] == 'S' && type[1] == 'T' && type[2] == 'E' && type[3] == 'G')
            m_kind = 5;
        else
            m_kind = 0;

        switch (m_kind) {
        case 1:   // the blue mech
        {
            m_stepCount = 6;
            static sInitSoundEffect BlueSound1("Thud", "game data\\sounds\\mars\\bluemech\\foot.vag", m_objName, 1);
            static sInitSoundEffect BlueSound2("Piston", "game data\\sounds\\mars\\bluemech\\pressure.vag", m_objName, 1);
            static sInitSoundEffect BlueSound3("Swivel", "game data\\sounds\\mars\\bluemech\\turner.vag", m_objName, 1);
            static sInitSoundEffect BlueSound4("Thud2", "game data\\sounds\\mars\\bluemech\\foot.vag", m_objName, 1);
            static sInitSoundEffect BlueSound5("Piston2", "game data\\sounds\\mars\\bluemech\\pressure.vag", m_objName, 1);
            static sInitSoundEffect BlueSound6("Swivel2", "game data\\sounds\\mars\\bluemech\\turner.vag", m_objName, 1);

            sfx->SfxAddSound(&BlueSound1, this, 0);
            sfx->SfxAddSound(&BlueSound2, this, 0);
            sfx->SfxAddSound(&BlueSound3, this, 0);
            sfx->SfxAddSound(&BlueSound4, this, 0);
            sfx->SfxAddSound(&BlueSound5, this, 0);
            sfx->SfxAddSound(&BlueSound6, this, 0);

            cSoundEffect *blue1 = sfx->SfxGetSound(this, &String24("Thud"));
            cSoundEffect *blue2 = sfx->SfxGetSound(this, &String24("Piston"));
            cSoundEffect *blue3 = sfx->SfxGetSound(this, &String24("Swivel"));
            cSoundEffect *blue4 = sfx->SfxGetSound(this, &String24("Thud2"));
            cSoundEffect *blue5 = sfx->SfxGetSound(this, &String24("Piston2"));
            cSoundEffect *blue6 = sfx->SfxGetSound(this, &String24("Swivel2"));

            m_steps[0].trigger = 0.0f;
            m_steps[0].emitter = blue1;
            m_steps[0].shake = 8.0f;
            m_steps[1].trigger = 2.0f;
            m_steps[1].emitter = blue2;
            m_steps[1].shake = 0.0f;
            m_steps[2].trigger = 5.0f;
            m_steps[2].emitter = blue3;
            m_steps[2].shake = 0.0f;
            m_steps[3].trigger = 15.0f;
            m_steps[3].emitter = blue4;
            m_steps[3].shake = 8.0f;
            m_steps[4].trigger = 17.0f;
            m_steps[4].emitter = blue5;
            m_steps[4].shake = 0.0f;
            m_steps[5].trigger = 20.0f;
            m_steps[5].emitter = blue6;
            m_steps[5].shake = 0.0f;
            break;
        }
        case 3:   // the beast
        {
            m_stepCount = 4;
            static sInitSoundEffect BeastSound1("BLift", "game data\\sounds\\mars\\scorleg.vag", m_objName, 1);
            static sInitSoundEffect BeastSound2("BThud", "game data\\sounds\\mars\\bluemech\\foot.vag", m_objName, 1);
            static sInitSoundEffect BeastSound3("BLift2", "game data\\sounds\\mars\\scorleg.vag", m_objName, 1);
            static sInitSoundEffect BeastSound4("BThud2", "game data\\sounds\\mars\\bluemech\\foot.vag", m_objName, 1);

            sfx->SfxAddSound(&BeastSound1, this, 0);
            sfx->SfxAddSound(&BeastSound2, this, 0);
            sfx->SfxAddSound(&BeastSound3, this, 0);
            sfx->SfxAddSound(&BeastSound4, this, 0);

            cSoundEffect *beast1 = sfx->SfxGetSound(this, &String24("BLift"));
            cSoundEffect *beast2 = sfx->SfxGetSound(this, &String24("BThud"));
            cSoundEffect *beast3 = sfx->SfxGetSound(this, &String24("BLift2"));
            cSoundEffect *beast4 = sfx->SfxGetSound(this, &String24("BThud2"));

            m_steps[0].trigger = 1.0f;
            m_steps[0].emitter = beast1;
            m_steps[0].shake = 0.0f;
            m_steps[1].trigger = 40.0f;
            m_steps[1].emitter = beast2;
            m_steps[1].shake = 10.0f;
            m_steps[2].trigger = 51.0f;
            m_steps[2].emitter = beast3;
            m_steps[2].shake = 0.0f;
            m_steps[3].trigger = 90.0f;
            m_steps[3].emitter = beast4;
            m_steps[3].shake = 10.0f;
            break;
        }
        case 2:   // the hopper
        {
            m_stepCount = 2;
            static sInitSoundEffect HopSound1("FHop", "game data\\sounds\\mars\\froghop.vag", m_objName, 1);
            static sInitSoundEffect HopSound2("FThud", "game data\\sounds\\mars\\frogfoot.vag", m_objName, 1);

            sfx->SfxAddSound(&HopSound1, this, 0);
            sfx->SfxAddSound(&HopSound2, this, 0);

            cSoundEffect *hop1 = sfx->SfxGetSound(this, &String24("FHop"));
            cSoundEffect *hop2 = sfx->SfxGetSound(this, &String24("FThud"));

            m_steps[0].trigger = 16.0f;
            m_steps[0].emitter = hop1;
            m_steps[0].shake = 0.0f;
            m_steps[1].trigger = 30.0f;
            m_steps[1].emitter = hop2;
            m_steps[1].shake = 4.0f;
            break;
        }
        case 4:   // the t-rex
        {
            m_stepCount = 2;
            static sInitSoundEffect FootSound1("Foot", "game data\\sounds\\mars\\bluemech\\foot.vag", m_objName, 1);

            sfx->SfxAddSound(&FootSound1, this, 0);

            cSoundEffect *foot1 = sfx->SfxGetSound(this, &String24("Foot"));

            m_steps[0].trigger = 3.0f;
            m_steps[0].emitter = foot1;
            m_steps[0].shake = 5.0f;
            m_steps[1].trigger = 17.0f;
            m_steps[1].emitter = foot1;
            m_steps[1].shake = 5.0f;
            break;
        }
        case 5:   // the stegosaur
        {
            m_stepCount = 2;
            static sInitSoundEffect FootSound1("Foot", "game data\\sounds\\mars\\bluemech\\foot.vag", m_objName, 1);

            sfx->SfxAddSound(&FootSound1, this, 0);

            cSoundEffect *foot1 = sfx->SfxGetSound(this, &String24("Foot"));

            m_steps[0].trigger = 0.0f;
            m_steps[0].emitter = foot1;
            m_steps[0].shake = 6.0f;
            m_steps[1].trigger = 30.0f;
            m_steps[1].emitter = foot1;
            m_steps[1].shake = 6.0f;
            break;
        }
        default:
            m_stepCount = 0;
            break;
        }
    }

    cSkeleton::InitialiseObject();

    if (created == 1) {
        cRenderObject *ro = m_renderObject;
        cModel *model = ro->m_model;
        ro->SetShadowable(1, "game data\\common\\effects\\shadow\\mini_shadow.tga", 0);
        model->m_shadowInfo->SetDimensions(*model->m_boundingBox, 1.5f, 1.25f);
        model->m_shadowInfo->SetNoOffset();
    }
}

// cLegoStomperMech::ShutDownObject()  (OG 0x00493240, 0x1a bytes; PS2 0x002f9f50, vtable slot 7) — un-shadow the
// mech's render object (@+0x48) then run the cSkeleton base teardown.
void cLegoStomperMech::ShutDownObject()
{
    m_renderObject->SetShadowable(0, 0, 1);
    cSkeleton::ShutDownObject();   // cSkeleton::ShutDownObject 0x004c2280 (real base)
}

// cRegisterLegoStomperMech::MakeGameObj(int, void*)  (OG 0x004933f0, 0x25 bytes) — allocate a cLegoStomperMech
// (0x31c = its GetObjectSize) and construct from init data; null on alloc fail. Correlated to PS2 by unique size 0x31c.
void *cRegisterLegoStomperMech::MakeGameObj(int version, void *initData)
{
    return new cLegoStomperMech(*(sInitLegoStomperMech *)initData);
}

#include "Maths.h"          // Vector -- the shake origin is copied by value out of a vcall
#include "CameraShaker.h"   // cEffectCameraShaker::MakeAShake 0x00470000

// The effects-manager singleton; its camera-shaker sub-object hangs at +0x68 (cEffectsManager::camShaker).
#include "EffectsManager.h"   // g_effectsManager @0x0055449c (cEffectsManager*)
#include "GameControl.h"   // gTheGameManager -- owns the sub-manager pointers (split-variable fix)

// The reference animation rate, 30 fps. Same object src/skeleton/WalkerSkeleton.cpp names -- identical
// spelling and type, so it is one symbol shared, not a duplicate.


// cLegoStomperMech::UpdateObject(float)  (OG 0x00493260, 0x152; PS2 UpdateObject__16cLegoStomperMechFf
// 0x2f9f90, vtable slot 6) -- body-confirmed. Structural twin of cWalkerSkeleton::ProcessFootsteps.
//
// Run the cSkeleton base update, then (when the walker has footsteps, m_kind @+0x2a4) advance the stomp cycle. The
// animation is authored at a reference 30 fps, so the current anim time (+0x14 of the entry at
// skel+0x1e4 -> +0x90) is rescaled by 30/rate, where rate is the anim's own (+0x138) or 30 when there is
// no anim bound. The "cycle finished" latch (+0x314) clears once time wraps back below the recorded end
// (+0x318). On reaching the current step's trigger with the latch clear: sample the mech's position off
// the MI secondary base, advance the step index (+0x2ac), wrap it at the step count (+0x2a8) -- setting
// the latch and recording the end time -- fire the step's emitter, and shake the camera by the step's
// amount (skipped when zero).
//
// THE BY-VALUE PARAMETER IS REUSED AS SCRATCH, TWICE. The OG never keeps `dt` after the base call: it
// stores the rescaled time into [ebp+8] (`fstp dword ptr [ebp+8]`), reads it back for the latch compare
// and for the +0x318 store, and later overwrites the same slot with the shake amount (`fst dword
// ptr [ebp+8]`) before pushing it. Declaring separate locals instead costs frame and reload shape.
int cLegoStomperMech::UpdateObject(float dt)
{
    int r = cSkeleton::UpdateObject(dt);
    if (m_kind != 0) {
        cAnimPlayer *entry = m_animMaster->m_elems[0];
        // The rate is an INLINE TERNARY, not a named local, and that is load-bearing. The OG's x87 push
        // order is time, rate, 30.0 (`fld [eax+20]` before the branch, then `fld` in each arm, then
        // `fld 30.0`, `fdiv st,st(1)`, `fmul st,st(2)`). Hoisting the rate into its own variable makes
        // MSVC evaluate it FIRST and multiply against memory instead, which is a different shape.
        float time = entry->m_frame.time;
        dt = time * (30.0f / (entry->m_entry != 0 ? entry->m_entry->frameRate : 30.0f));
        if (m_cycleDone != 0 && dt < m_cycleEnd)
            m_cycleDone = 0;
        // A DEAD int conversion the OG really does emit: `fld [ebp+8]` / `fistp [ebp-4]`, whose result is
        // never read (it is the 4 bytes by which the OG's frame exceeds the Vector local). Plain C cannot
        // express it -- MSVC either routes an `(int)` cast through __ftol or, since nothing consumes the
        // value, deletes the statement outright. Inline asm is the only spelling that survives, and it is
        // the same fld/fistp pair that byte-matched cTimerText::ConvertTimeToText.
        // The PS2-attested header inline FloatToInt (same fld/fistp WalkerSkeleton's ProcessFootsteps uses);
        // its result is unused here, but the inline asm keeps the conversion in the code stream.
        int rounded = FloatToInt(dt);
        sStomperStep *step = &m_steps[m_stepIndex];
        // `dt >= step[2]`, NOT `step[2] <= dt`: the OG loads dt first (`fld [ebp+8]` then `fcomp` the
        // table entry), so dt is the left operand. The mirrored spelling flips both the fld/fcomp operands
        // and the fnstsw mask (test ah,1/jnz vs test ah,65/jz).
        if (dt >= step->trigger && m_cycleDone == 0) {
            Vector pos = *GetPosition();   // inherited cMobilePhysics slot 5, `this` adjusted by +0x58 (no null test)
            m_stepIndex = m_stepIndex + 1;
            // `idx >= count`, not `count <= idx`: the OG emits `cmp eax,ecx / jl`, i.e. the index is the
            // LEFT operand. The mirrored spelling gives `cmp ecx,eax / jg`.
            if (m_stepIndex >= m_stepCount) {
                m_stepIndex = 0;
                m_cycleDone = 1;
                m_cycleEnd = dt;
            }
            cSoundEffect *em = step->emitter;
            if (em != 0)
                em->StartSound();
            dt = step->shake;
            if (dt != 0.0f)
                ((cEffectCameraShaker *)gTheGameManager.m_effectsMgr->camShaker)
                    ->MakeAShake(3, pos, 0.2f, 45.0f, dt, 0);
        }
        r = 1;
    }
    return r;
}

// cRegisterLegoStomperMech::cRegisterLegoStomperMech()  (OG 0x004933d0, 0x1a bytes) -- the 0x1a
// registration idiom. DECODED OPERANDS carry the identity (4 of 5 insns are masked relocs, so the score
// validates codegen only): string 0x00549194 reads "cLegoStomperMech"; receiver 0x005773d8 is also the
// store destination; call 0x004bd200 is the shared base ctor; stored vtable 0x00534290 is the registry's.
// ATTRIBUTION: sandwiched between rowed src/mech functions, corroborated by the oracle -- the PS2 owner
// of every cLegoStomperMech symbol is "Stomper Mech.cpp", this TU.

inline cRegisterLegoStomperMech::cRegisterLegoStomperMech()
    : cClassRegistration((char *)"cLegoStomperMech")
{
}

cRegisterLegoStomperMech RegisterLegoStomperMech;    // 0x005773d8
cClassRegistration *pRegisterLegoStomperMech = &RegisterLegoStomperMech;   // 0x005490ec
