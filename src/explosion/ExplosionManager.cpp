// ExplosionManager.cpp -- the cExplosionManager translation unit (PC reconstruction).
// PS2 oracle compiland: Explosion Manager.cpp. Split out of Explosion.cpp at t247: every
// function at or above OG 0x004731f0 is attributed to this compiland by LR2.MAP, which is
// NOT the same set as "the cExplosionManager class" -- cExplosionBlastRing::ctor,
// cExplosionSmokingDebris::ctor, cExplosionRenderer::ctor, cExplosionList::GetElementByIndex,
// cExplosionList::Destroy, ReinitialiseElements and the out-of-line cBGRA(int) live here too, because a
// ctor is emitted in the TU that instantiates the object. See include/Explosion.h for layout.
// Backend: base (SP6 9782) /O2 -- pinned by the goldens re-blessed under this path.


#include "SoundEffect.h"
#include "InitSoundEffect.h"
#include "CollisionSystem.h"   // cCollisionSystem::Enable/DisableCollisions @0x004b9850/0x004b9830
#include "FileName.h"   // sFileName (128-byte path holder) + String24
#include "Maths.h"         // Vector -- the template record builds four of them
#include "Object.h"        // eObjType (the by-value type tag whose 0x00401410 ctor the OG inlines)
#include "SoundInterface.h" // cSoundInterface::GetSoundSystem(int) @0x004af2f0
#include "Explosion.h"
#include "RenderObject.h"   // cRenderObject::m_model (+0x08) -- the default debris model
#include "MobilePhysics.h"  // cAtomPhysics::PhysicsDeltaMS
#include "Random.h"        // cRandomWrapper::GetRandomWrapper
#include "MathsConstants.h"
#include "MiniFigConstants.h"
#include "ExplosionManager.h"
#include "InitGeneralMobile.h"
#include "ObjectControlInline.h"
#include <stdio.h>

// cExplosionRenderer vtable (PC 0x00532db0). Address is reloc-masked at link; the extern only
// needs to exist so MSVC emits the reloc'd vtable store.
// cExplosionBlastRing vtable (PC 0x00532e98).


// The inline form of cExplosionList::GetElementByIndex used at the manager's foreach call sites
// (early-return guard so the inlined layout is `jl compute; xor; jmp`, matching OG).
static __inline cEffectObj *ExplosionElement(cExplosionList *l, int i)
{
    if (i >= l->capacity)
        return 0;
    return (cEffectObj *)((char *)l->base + l->stride * i);
}

// cExplosionManager::ReinitialiseElements(int, cExplosionList*)  (OG 0x00473210, 0x34 bytes)
// — Reinitialise() the first `count` elements. Element fetch is the guarded index expression
// inlined (not a call). __thiscall member: the body never reads `this`, so the CALLEE bytes are
// identical to the old __stdcall rendering; only the SEVEN CALL SITES change shape (measured
// 2026-10-19, docs/evidence/explosion/spine-00473210-thiscall-2026-10-19.md).
void cExplosionManager::ReinitialiseElements(int count, cExplosionList *list)
{
    for (int i = 0; i < count; i++)
        ExplosionElement(list, i)->Reinitialise();
}

// cExplosionManager::cExplosionManager()  (OG 0x004731f0, 0x1c; PS2 __ct__17cExplosionManagerFv 0x2eedd0) —
// clear the active-list head (+0) and the 7 pool-slot heads (+0xc, stride 0x10). cap(+4)/count(+8) are left
// for Initialise.
cExplosionManager::cExplosionManager()
{
    active = 0;                   // +0x00 active-list head
    m_fireballs.base     = 0;     // +0x0c
    m_hotFragments.base  = 0;     // +0x1c
    m_blastRings.base    = 0;     // +0x2c
    m_campFires.base         = 0;     // +0x3c
    m_smokingDebris.base = 0;     // +0x4c
    m_screenFlash.base   = 0;     // +0x5c
    m_sparks.base         = 0;     // +0x6c
}

// [inferred] Two small inlines for the start values of a body: PS2 copies the zero vector and the unit quaternion once more here
// than for the descriptors with the values written out (Camera.cpp, Weapon Pickups.cpp), as for a value returned by an inline.
// Retail's inline budget needs the second one [inferred, inlining evidence only].
static inline Vector ZeroVector() { return Vector(0.0f, 0.0f, 0.0f); }
static inline Quaternion IdentityQuaternion() { return Quaternion(Vector(0.0f, 0.0f, 0.0f), 1.0f); }

// cExplosionManager::Initialise() -- PC 0x00473250, PS2 0x002eee00. The first call builds the seven pools, loads the
// textures and gives every smoking-debris element its boulder and sound; later calls only reset the pools. LR2.MAP names
// the three statics, and the PS2 body names the class of every pool: 3 is cExplosionCampFire, 6 is cExplosionSparks.
void cExplosionManager::Initialise()
{
    char fileName[0x80];

    // The pool sizes: names and locals [inferred, known only from the bytes (owner OK 24.12.2026)].
    const int fireballCount = 0x20;
    const int hotFragmentCount = 8;
    const int blastRingCount = 8;
    const int campFireCount = 0x10;
    const int debrisCount = 0x20;
    const int screenFlashCount = 1;
    const int sparkCount = 8;

    m_reskinned = 0;
    if (active == 0) {
        static sInitGeneralMobile ExplosionObjectGM(
            sInitCObject(cObjectControl(1), String24("Explosion Object")),
            sInitMobilePhysics(
                sInitAtomPhysics(ZeroVector(), IdentityQuaternion(), 2.0f, 0.8f, 0),
                1000.0f, MatDiag(1.0f, 1.0f, 1.0f)),
            "game data\\common\\effects\\explosions\\models\\rock.md2");

        activeCount = 0;
        activeCap = fireballCount;
        activeCap += hotFragmentCount;
        activeCap += blastRingCount;
        activeCap += campFireCount;
        activeCap += debrisCount;
        activeCap += screenFlashCount;
        activeCap += sparkCount;
        active = new sActiveEntry[activeCap];

        m_fireballs.Create(new cExplosionFireball[fireballCount], sizeof(cExplosionFireball), fireballCount);
        m_hotFragments.Create(new cExplosionHotFragments[hotFragmentCount], sizeof(cExplosionHotFragments), hotFragmentCount);
        m_blastRings.Create(new cExplosionBlastRing[blastRingCount], sizeof(cExplosionBlastRing), blastRingCount);
        m_campFires.Create(new cExplosionCampFire[campFireCount], sizeof(cExplosionCampFire), campFireCount);
        m_smokingDebris.Create(new cExplosionSmokingDebris[debrisCount], sizeof(cExplosionSmokingDebris), debrisCount);
        m_screenFlash.Create(new cExplosionScreenFlash[screenFlashCount], sizeof(cExplosionScreenFlash), screenFlashCount);
        m_sparks.Create(new cExplosionSparks[sparkCount], sizeof(cExplosionSparks), sparkCount);

        m_texExplosion = gpRenderer->LoadTexture("game data\\common\\textures\\explosion2\\combined.tga", 0, -1, 1, 1);
        m_texFireball = gpRenderer->LoadTexture("game data\\common\\effects\\common\\textures\\fireball\\combined.tga", 0, -1, 1, 1);
        m_texSnowflake = gpRenderer->LoadTexture("game data\\arctic\\textures\\snowflakes\\snowflake2.tga", 0, -1, 1, 1);
        for (int i = 0; i < 0x10; i++) {
            sprintf(fileName, "game data\\common\\effects\\explosions\\textures\\ring%02d.tga", i + 1);
            m_ringTex[i] = gpRenderer->LoadTexture(fileName, 0, -1, 1, 1);
        }

        static String24 SoundName("Lava Fire");
        static sFileName SoundFileName("Game Data\\sounds\\common\\lavashot.vag");
        cSoundInterface *sound = cSoundInterface::GetSoundSystem(1);
        for (int j = 0; j < debrisCount; j++) {
            cExplosionSmokingDebris *debris = (cExplosionSmokingDebris *)m_smokingDebris.GetElementByIndex(j);

            sprintf(ExplosionObjectGM.name.d, "Explosion Boulder %d", j);
            debris->SetDebrisObject(new cBoulderObject(8, &ExplosionObjectGM));
            debris->GetDebrisObject()->InitialiseObject();
            debris->GetDebrisObject()->m_State.SetFlag22(1);
            debris->ToggleDebrisObject(0);

            sInitSoundEffect init(SoundName, SoundFileName, ExplosionObjectGM.name, 1);
            sound->SfxAddSound(&init, debris->GetDebrisObject(), 0);
            debris->SetSound(sound->SfxGetSound(debris->GetDebrisObject(), &SoundName));
            debris->GetSound()->SetFlags(0x180);
            debris->GetSound()->SetObjectDistances(150.0f, 250.0f);
        }
        m_debrisModel = ((cExplosionSmokingDebris *)m_smokingDebris.GetElementByIndex(0))->GetDebrisObject()->m_renderObject->m_model;
    } else {
        ReinitialiseElements(fireballCount, &m_fireballs);
        ReinitialiseElements(hotFragmentCount, &m_hotFragments);
        ReinitialiseElements(blastRingCount, &m_blastRings);
        ReinitialiseElements(campFireCount, &m_campFires);
        ReinitialiseElements(debrisCount, &m_smokingDebris);
        ReinitialiseElements(screenFlashCount, &m_screenFlash);
        ReinitialiseElements(sparkCount, &m_sparks);

        sActiveEntry *entry = active;
        sActiveEntry *end = active + activeCount;
        while (entry < end) {
            RemoveFromList(entry, end);
        }
    }
}

// cExplosionManager::Render()  (OG 0x00473c60, 0x20 bytes) — call Render() on every element in
// the active list. PS2 twin cExplosionManager::Render 0x002eff30.
void cExplosionManager::Render()
{
    sActiveEntry *p = active;
    sActiveEntry *end = active + activeCount;
    for (; p < end; p++)
        p->elem->Render();
}

// cExplosionManager::Update()  (OG 0x00473bf0, 0x69 bytes) — Update() every active element;
// swap-remove any that report finished (return 0), returning the slot to its pool. PS2 twin
// cExplosionManager::Update 0x002efe60.
int cExplosionManager::Update()
{
    sActiveEntry *entry = active;
    sActiveEntry *end = active + activeCount;
    while (entry < end) {
        if (entry->elem->Update() == 0)
            RemoveFromList(entry, end);
        else
            entry++;
    }
    return 0;
}

// cExplosionManager::Shutdown()  (OG 0x00473c80, 0x235 bytes; PS2 0x002effa0) -- give the boulders their own model
// back and delete them with their sounds, free the textures, then take down every pool and the active list.
void cExplosionManager::Shutdown()
{
    cSoundInterface *sound = cSoundInterface::GetSoundSystem(1);
    int i;
    for (i = 31; i >= 0; i--) {
        cExplosionSmokingDebris *debris = (cExplosionSmokingDebris *)m_smokingDebris.GetElementByIndex(i);
        sound->SfxRemoveSound(debris->GetSound());
        debris->GetDebrisObject()->m_renderObject->m_model = m_debrisModel;
        debris->GetDebrisObject()->ShutDownObject();
        delete debris->GetDebrisObject();
        debris->SetDebrisObject(0);
    }
    for (i = 15; i >= 0; i--)
        gpRenderer->UnloadTexture(m_ringTex[i], 1);
    gpRenderer->UnloadTexture(m_texSnowflake, 1);
    gpRenderer->UnloadTexture(m_texFireball, 1);
    gpRenderer->UnloadTexture(m_texExplosion, 1);
    m_sparks.Destroy();
    m_screenFlash.Destroy();
    m_smokingDebris.Destroy();
    m_campFires.Destroy();
    m_blastRings.Destroy();
    m_hotFragments.Destroy();
    m_fireballs.Destroy();
    if (active != 0) {
        ::operator delete(active);
        active = 0;
    }
    m_reskinned = 0;
}

// cExplosionManager::AddToList(cExplosionList*)  (OG 0x00473f00, ~0x70 bytes) — scan `list`
// for the first free element (its +4 flag == 0), claim it (flag = 1), record {list, element} in
// the active list, and return it. Returns 0 if the active list is full or the pool is exhausted.
void *cExplosionManager::AddToList(cExplosionList *list)
{
    // PS2 twin (inlined into InitiateFireball 0x002f0430): full -> 0, else GetElement() and record it.
    if (activeCount == activeCap)
        return 0;
    cEffectObj *e = list->GetElement();
    if (e != 0) {
        active[activeCount].pool = list;
        active[activeCount].elem = e;
        activeCount++;
    }
    return e;
}

// THE TWO POOLED FLOAT CONSTANTS OF THE Initiate* FAMILY, read off the existing tree rather than
// re-derived: 0x0052fa14 = 0.15f (named in car/hud/rain/snow) and 0x00530fa0 = 50.0f (named in
// renderobject). They are written here as LITERALS, not as externs -- see 31p: MSVC loads a pooled
// literal as the SECOND x87 operand (`fld [param]; fmul [pool]`, which is what the OG does) but an
// extern global as the FIRST. The addresses are recorded here so the identification is not lost.
// 0x00579140 is cAtomPhysics::PhysicsFPS. src/engine/InitEngine.cpp declares that address
// `unsigned int`; the OG converts it here with a plain `fild` (a SIGNED load), so the USE in this
// function is signed and it is declared `int` locally. Flagged rather than silently unified.

// cExplosionManager::InitiateScreenFlash(unsigned, const Vector*, float, float)
// (OG 0x00474120, 0x4e) -- claim the screen-flash slot from the pool at +0x5c and arm it.
//
// THE ODD ONE OF THE FAMILY: it does NOT bail when the pool is empty. All three siblings return on a
// null claim; this one FALLS BACK TO ELEMENT 0 of the pool and, if even that does not exist, calls
// THROUGH A NULL POINTER. The fallback is the guarded index expression inlined -- `mov eax,[esi+8]`
// (capacity) / `test` / `jg` / `xor eax,eax` -- i.e. exactly ExplosionElement(pool, 0), with the
// stride*0 folded away. The latent null-deref is REPRODUCED, NOT FIXED: a screen flash is a
// singleton effect, so in the shipped game the pool always has its one element.
//
// `1.0f / (PhysicsFPS * in)` is the fraction of the fade consumed per physics step -- the same
// per-step idiom cExplosionBlastRing::Initiate uses, and the reason `fild` appears again (0x00579140
// is an INTEGER). The OG computes it as `fmul` then `fdivr [pool]`, the reverse-divide with the
// dividend in memory, which is what a literal 1.0f numerator produces.
void cExplosionManager::InitiateScreenFlash(cBGRA colour, const Vector *at, float in, float out)
{
    cExplosionList *pool = &m_screenFlash;
    cExplosionScreenFlash *sf = (cExplosionScreenFlash *)AddToList(pool);
    if (sf == 0)
        sf = (cExplosionScreenFlash *)ExplosionElement(pool, 0);
    sf->Init4730e0(colour, 1.0f, 1.0f / (cAtomPhysics::PhysicsFPS * in), at, out);
}

// cExplosionManager::InitiateBlastRing(const Vector&, float, float, float, float, cBGRA, cBGRA,
// const Vector*)  (OG 0x00474010, 0x60) -- claim a blast-ring slot from the pool at +0x2c and, if one
// was free, seed it. `ret 0x20` = eight declared parameters.
//
// The eleven-argument call is fully pinned by the callee's PS2-attested mangling: only TWO of our
// floats are transformed (scale by 50.0f, speed by PhysicsFPS), two are forwarded untouched, and the
// remaining four arguments are supplied here -- a 60.0f lifetime literal (`push 0x42700000`), a
// literal 0x10, a POINTER INTO THE MANAGER at +0x7c (`add esi,0x7c` / `push esi`, not a load), and the
// caller's axis. The two colours are forwarded as raw 32-bit copies.
void cExplosionManager::InitiateBlastRing(const Vector &pos, float scale, float radius, float speed,
                                          float delay, cBGRA inner, cBGRA outer,
                                          const Vector *axis)
{
    cExplosionBlastRing *ring =
        (cExplosionBlastRing *)AddToList(&m_blastRings);
    if (ring != 0)
        ring->Initiate(pos, scale * 50.0f, radius, cAtomPhysics::PhysicsFPS * speed, delay,
                       60.0f, 0x10, m_ringTex, inner, outer, axis);
}

// cExplosionManager::InitiateHotFragments(const Vector&, float, float, int, cBGRA, float)
// (OG 0x00473fb0, 0x52) -- claim a hot-fragments slot from the pool at +0x1c and, if one was free, arm it.
//
// SHAPES PINNED FROM THE BYTES:
//  (1) THE TWO FLOAT ARGUMENTS HAVE OPPOSITE OPERAND ORDERS, and that is real, not a rendering artefact:
//      `fld [scale]` / `fmul [0x0052fa14]` is scale * 0.15f, while `fild [0x00579140]` / `fmul [speed]`
//      is PhysicsFPS * speed -- the global FIRST there because it is what starts the x87 chain.
//  (2) `fild` (not `fld`) PROVES 0x00579140 IS AN INTEGER widened to float, not a float constant.
//  (3) EACH FLOAT ARGUMENT IS PASSED BY `push <reg>` TO RESERVE THE SLOT, THEN `fstp [esp]` INTO IT --
//      the register pushed is whatever happened to be live, and its value is immediately overwritten.
//  (4) `this` is LEFT IN ecx for the AddToList call, and the arming call's receiver is the ALLOCATED
//      RECORD (`mov ecx,eax`). Ghidra showed no receiver -- the ninth time this run.
//  (5) `ret 0x18` = six declared parameters, matching the header signature exactly.
void cExplosionManager::InitiateHotFragments(const Vector &pos, float scale, float speed,
                                             int count, cBGRA colour, float life)
{
    cExplosionHotFragments *hf =
        (cExplosionHotFragments *)AddToList(&m_hotFragments);
    if (hf != 0)
        hf->Initiate(pos, scale * 0.15f, cAtomPhysics::PhysicsFPS * speed,
                     m_texSnowflake, count, colour, life);
}

// cExplosionManager::InitiateFireball(const Vector&, float)  (OG 0x00473f80, 0x2e) -- claim a fireball
// slot from the pool at +0xc and, if one was free, arm it.
//
// SHAPES PINNED FROM THE BYTES:
//  (1) `scale` IS DEAD -- the OG never reads [esp+0xc], and pushes a LITERAL 0x42a00000 (80.0f) where the
//      scale would go. `ret 8` proves the parameter is still declared, so it is REPRODUCED, not dropped.
//      This is a real quirk of the shipped build: Initiate passes its own `scale` straight through and the
//      callee ignores it. Reproduced, not fixed.
//  (2) `this` IS LEFT IN ecx for the AddToList call -- entry ecx is still correct, so the OG only does
//      `lea eax,[esi+0xc]` / `push eax` / `call` with no reload.
//  (3) THE RECEIVER OF THE ARMING CALL IS THE ALLOCATED RECORD (`mov ecx,eax`), not the manager.
//  (4) The manager's +0xbc is read BEFORE the position argument and pushed FIRST (rightmost).
void cExplosionManager::InitiateFireball(const Vector &pos, float scale)
{
    cExplosionFireball *fb =
        (cExplosionFireball *)AddToList(&m_fireballs);
    if (fb != 0)
        fb->Initiate(pos, 80.0f, 0x10, m_texExplosion);
}

// cExplosionManager::Initiate(const Vector&, float, int)  (OG 0x004741d0, 0xaf bytes; PS2
// Initiate__17cExplosionManagerFRC6Vectorfi 0x002f0ae0) -- the explosion-flag dispatcher: each bit of
// `flags` fires one effect of the composite explosion. Bit 3 (0x8) is unused in both builds.
// Body-confirmed vs PS2 0x2f0ae0; the twin INLINES the pool-claim block into every branch (and so runs
// 904B) where the PC build calls the out-of-line InitiateX helpers.
void cExplosionManager::Initiate(const Vector &pos, float scale, int flags)
{
    if (flags & 1)
        InitiateFireball(pos, scale);
    if (flags & 2)
        InitiateHotFragments(pos, scale, 3.0f, 1000, 0xffff00, 1.0f);
    if (flags & 4)
        InitiateBlastRing(pos, scale, 15.0f, 2.0f, 0.0f, 0, 0, 0);
    if (flags & 0x10)
        InitiateSmokingDebris(pos, scale, 5, 0);
    if (flags & 0x20)
        InitiateScreenFlash(cBGRA(0xffff8000), 0, 1.0f, 1.0f);
}

// --- cExplosionManager::InitiateSmokingDebris callees / globals (declared-only cross-TU views) ---

// The RNG/global-state singleton accessor (PS2 cRandomWrapper::GetRandomWrapper, OG 0x004b99b0) —
// STATIC, no `this`. Only the word @+0x48 is read here; it gates the whole debris burst. Other TUs
// declare their own view of the same singleton (src/secondaries, src/gamecontrol, src/network).
#include "Random.h"   // cRandomWrapper::GetRandomWrapper() @0x004b99b0 -- the canonical static getter
#include "StoryControl.h"   // sRaceData / RaceData(): +0x48 m_terrain
#include "Terrain2.h"      // cTerrain2::m_debrisTexture (+0x4a58)

// Session/player table (the same global other TUs view as `gpRaceData`, see GameData.h). Its +0x48
// sub-object carries the debris re-skin texture id @+0x4a58 (-1 = leave the model's own texture).
#include "RaceData.h"   // sRaceData *gpRaceData @0x0053e3c0 (canonical, PS2-attested layout)

// cExplosionManager::InitiateSmokingDebris(const Vector&, float, int, cModel*)  (OG 0x00474070,
// 0xac bytes; PS2 0x002f0770) — spawn `count` smoking-debris elements at `pos`.
// A null `model` falls back to the manager's default debris model (+0xc8). Nothing happens at all
// unless the RNG singleton's +0x48 gate is set. On the first burst only (+0xcc latch) the debris
// model is re-skinned to the session's current debris texture. Each iteration claims one element
// from pool #4 (+0x4c) and arms it; a failed claim (pool exhausted) just skips that iteration and
// still consumes a count — the OG does not retry, and neither does the PS2 twin.
// `scale` is dead in BOTH builds (the twin passes a literal 0.0f in the element's float slot too).
void cExplosionManager::InitiateSmokingDebris(const Vector &pos, float scale, int count, cModel *model)
{
    (void)scale;
    if (model == 0)
        model = m_debrisModel;       // +0xc8 default debris model

    if (cRandomWrapper::GetRandomWrapper()->m_randomEnabled != 0) {
        if (m_reskinned == 0) {              // +0xcc one-shot re-skin latch
            cTerrain2 *sub = (cTerrain2 *)RaceData()->m_terrain;
            m_reskinned = 1;                 // OG latches BEFORE testing `sub` — keep this order
            if (sub != 0) {
                int texId = sub->m_debrisTexture;
                if (texId != -1)
                    (m_debrisModel)->ReplaceTexture(-1, texId);
            }
        }
        // The pool address is written INSIDE the loop, not hoisted into a local above it: MSVC lifts the
        // loop-invariant `lea ebp,[esi+0x4c]` into the loop PREHEADER, i.e. past the `count > 0` guard,
        // which is what lets it shrink-wrap `push ebp` into the branch the way the OG does. A local
        // declared before the loop starts ebp's live range above the guard and forces a prologue push.
        for (int i = 0; i < count; i++) {
            cExplosionSmokingDebris *d =
                (cExplosionSmokingDebris *)AddToList(&m_smokingDebris);
            if (d != 0)
                d->Initiate(pos, model, 0.0f, 1, m_texSnowflake, 20.0f, 1.0f);
        }
    }
}

// cExplosionManager::InitiateVolanicBoulder(const Vector&, float, float, cModel*)
// (OG 0x00474170, 0x57; PS2 InitiateVolanicBoulder__17cExplosionManagerFRC6VectorffP6cModel --
// the misspelling is the ORACLE'S and is kept verbatim).
//
// Arms ONE element of the same +0x4c debris pool InitiateSmokingDebris drives, behind the same
// RNG-singleton gate, but with a fixed 100.0f/8 burst and the manager's +0xc0 instead of +0xc4.
// `d` and `e` are forwarded untouched into the callee's last two float slots -- the ones the debris
// burst fills with 20.0f and 1.0f.
//
// TWO ORDERING DIFFERENCES FROM ITS SIBLING, BOTH PINNED BY THE BYTES:
//  (1) the RNG gate comes FIRST here and the null-model default sits INSIDE it; InitiateSmokingDebris
//      defaults the model BEFORE testing the gate.
//  (2) `this` is RELOADED into ecx (`mov ecx,esi`) for the pool claim, because the GetRandomWrapper
//      call clobbered it -- the other four Initiate* helpers leave it in ecx from entry.
void cExplosionManager::InitiateVolanicBoulder(const Vector &pos, float d, float e, cModel *model)
{
    if (cRandomWrapper::GetRandomWrapper()->m_randomEnabled != 0) {
        if (model == 0)
            model = m_debrisModel;   // +0xc8 default debris model
        cExplosionSmokingDebris *boulder =
            (cExplosionSmokingDebris *)AddToList(&m_smokingDebris);
        if (boulder != 0)
            boulder->Initiate(pos, model, 100.0f, 8, m_texFireball, d, e);
    }
}
