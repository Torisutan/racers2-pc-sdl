// Snow.cpp — cWorldSnow (per-camera snow effect). PS2 twin Snow.cpp / cWorldSnow @0x26b300. Backend base.
// Sibling of cWorldRain (src/rain/Rain.cpp); shares the cEffectRenderer base. One instance per player camera.

#include "Snow.h"
#include "FloatToInt.h"    // FloatToInt (header inline, fld/fistp)
#include "Overlay.h"       // cOverlay::Free (0x4b2e00)
#include "Particles.h"     // gParticleManager.FreeParticle
#include "MemorySystem.h"  // cMemorySystem::GetMemorySys / FreeMemory
#include "Renderer.h"      // cRenderer::UnloadTexture (0x4c0ee0)
#include "MathsConstants.h"
#include "Random.h"        // cRandomWrapper::GetNonCriticalRandFloat
#include "Camera.h"
#include "MobilePhysics.h"      // cAtomPhysics::Physics30FPSRatio
#include "Point.h"
#include "TerrainOcclusion.h"   // cOcclusionDeterminer
#include "GameControl.h"        // gTheGameManager
#include "ReverbArea.h"         // cReverbAreaManager


// PC 0x0046d7f0. A random overlay coordinate, just off either screen edge at the extremes (-0.12 to 1.08).
// Name and class from the PS2 link map (unused there: expanded everywhere); called on the flake when it restarts.
float cScreenSnow::GetRandomPos()
{
    return (cRandomWrapper::GetRandomWrapper()->GetNonCriticalRandFloat() - 0.1f) * 1.2f;
}

// PC 0x0046d9e0. A random distance from the middle of the snow, -25 to 25 units; SetupParticles takes one for each
// axis of a new particle. Name from the PS2 link map (unused there: expanded in SetupParticles).
float cWorldSnow::GetRandomPos()
{
    return (cRandomWrapper::GetRandomWrapper()->GetNonCriticalRandFloat() - 0.5f) * 50.0f;
}

// cWorldSnow::Render()  (OG 0x0046e340, 0x55 = 39 insns, no padding -- the row's size was flagged
// UNVERIFIED by the 28i sweep and is CONFIRMED here by byte accounting; vtable slot 2).
// Owner "cWorldSnow (Snow.cpp)", read from the row.
//
// Snow is drawn only for the camera it belongs to. Both arms walk the SAME 15 flake overlays
// (+0x5c, stride 0x1c) calling cOverlay::SetVisibility -- byte-DONE at 0x004b2e20 and already
// declared in Overlay.h, so nothing needed inventing.
//
// SHAPES PINNED FROM --dump-og:
//  (1) THE LOOP INDUCTION IS HOISTED ABOVE THE BRANCH: `lea esi,[ebx+92]` and `mov edi,15` both
//      execute before the `jz`, because both arms need them. Declared before the `if` to match.
//  (2) DOWN-COUNTING LOOPS (`dec edi / jnz`), i.e. `do { ... } while (--i);` -- not an up-counter.
//  (3) TAIL DUPLICATION, NOT a shared epilogue: the `pop` counts at the two exits are EQUAL and all
//      three pushes precede the branch, so this is neither shrink-wrapped (28o) nor an `&&` (28m).
//      The first arm ends in `return`, so MSVC duplicates `pop edi / pop esi / pop ebx / ret`.
//  (4) THE DEPTH KEY IS THE LITERAL 1, not computed from anything.
void cWorldSnow::Render()
{
    cScreenSnow *rec = flakes;
    int i = 15;
    if (camera != gCurrentCamera) {
        do {
            rec->a->SetVisibility(0);
            rec++;
        } while (--i);
        return;
    }
    do {
        rec->a->SetVisibility(rec->visible);
        rec++;
    } while (--i);
    // Same idiom as the twin cWorldRain::Render (0x0046cad0, byte-identical): renderer read into a local.
    cRenderer *renderer = gpRenderer;
    renderer->AddSorted(RENDER_TYPE_4, 0, this, 1);
}

// cWorldSnow::Shutdown()  (OG 0x0046e5c0, 0x89; PS2 Shutdown__10cWorldSnowFv 0x26c6e0) -- free the 15 flake
// overlays (@+0x5c, stride 0x1c), return the live snow particles (+0x08 array, +0x0c count) to the manager and
// free the particle buffer, then unload the two snow textures (+0x14, +0x10).
void cWorldSnow::Shutdown()
{
    cScreenSnow *rec = flakes;
    int i = 0;
    do {
        rec->a->Free();
        i++;
        rec++;
    } while (i < 0xf);
    cParticle **p = m_particles;
    int j = 0;
    if (fieldc > 0) {
        do {
            gParticleManager.FreeParticle(*p);
            j++;
            p++;
        } while (j < fieldc);
    }
    fieldc = 0;
    if (m_particles != 0) {
        cMemorySystem *ms = cMemorySystem::GetMemorySys();
        ms->FreeMemory(m_particles);
    }
    m_particles = 0;
    gpRenderer->UnloadTexture(field14, 1);
    gpRenderer->UnloadTexture(field10, 1);
}

// cWorldSnow::cWorldSnow(sInitSnow*, cCamera*)  (OG 0x0046d830; PS2 __ct__10cWorldSnow @0x26b300) --
// clear the particle buffer/count and the 15 flake overlays (member inits, emitted between the base and the
// cWorldSnow vptr stores), then seed the (even-masked) particle count from pInit->0x34, cache pInit->0x38
// and the owning camera.
cWorldSnow::cWorldSnow(sInitSnow *pInit, cCamera *cam)
    : m_particles(0), fieldc(0)
{
    fieldc = pInit->f34 & ~1;
    field4c = pInit->f38;
    camera = cam;
}


// PC 0x0046e920, PS2 cWorldSnowManager::cWorldSnowManager(sInitSnow *). Keep a copy of the spawn block; the
// per-camera effects are built later by InitialiseObject.
cWorldSnowManager::cWorldSnowManager(sInitSnow *pInit)
    : cObject(9, pInit, 0), count(0)
{
    m_init = *pInit;
}

// PS2 0x0026ce40; on PC folded with cWorldRainManager::UpdateObject at 0x0046d6f0.
int cWorldSnowManager::UpdateObject(float /*dt*/)
{
    for (int i = 0; i < count; i++)
        children[i]->Update();
    return 0;
}

// cWorldSnowManager::Render()  (OG 0x0046ead0, 0x27 bytes; PS2 `Render__18cWorldSnowManagerFv` 0x26ceb0,
// 104B) -- draw every live per-camera snow child by dispatching cEffectRenderer::Render (vtable slot 2,
// `call [eax+8]`) on each.
//
// **THE MANAGER'S Render, NOT THE CHILD'S.** cWorldSnow::Render 0x0046e340 is the per-camera one and is
// already rowed separately; the two were checked against each other before this was banked.
//
// WHY IT IS Render AND NOT UpdateObject: PS2 Snow.cpp orders InitialiseObject 0x26cc20 ->
// UpdateObject(float) 0x26ce40 -> Render 0x26ceb0 -> ShutDownObject 0x26cf20, so BOTH middle functions
// would fall in this PC hole -- but the hole only holds ONE function (0x27 bytes, then filler). This one
// takes NO arguments (`c3`, not `c2 04 00`), so it cannot be UpdateObject(float); and it dispatches slot 2,
// which IS Render in the effect-child family. UpdateObject lives elsewhere on the PC and is still unrowed.
//
// EXTENT: 12 bytes of 0x90 leading filler (InitialiseObject ends 0x0046eac4, entry is 0x0046ead0); ends
// `c3` at +0x26. No jump table, no x87.
//
// **THE COUNT IS RE-READ EVERY ITERATION** (`mov eax,[ebx+0x68]` inside the loop), so it is a MEMBER read
// in the loop condition -- NOT hoisted into a local. That is the inverse of the "global read >1x = a LOCAL"
// lever, and writing it as a cached local would not match. The array walk is strength-reduced to a pointer
// (edi), while the induction variable esi stays a plain int compared against the re-read count.
void cWorldSnowManager::Render()
{
    for (int i = 0; i < count; i++)
        children[i]->Render();
}

// cWorldSnowManager::ShutDownObject()  (OG 0x0046eb00, slot 7; PS2 @0x26cf20) -- shut down and delete every
// per-camera child (highest index first), then run the cObject base teardown.
void cWorldSnowManager::ShutDownObject()
{
    for (int i = count - 1; i >= 0; i--) {
        children[i]->Shutdown();
        delete children[i];
    }
    cObject::ShutDownObject();            // cObject::ShutDownObject 0x004a2fe0 (real base teardown)
}

// The three .rdata float constants the detail interpolation uses. Addresses read from the OG's masked
// operands; g_one52f2d0 (= 1.0f) is the same constant already named in PoolConstants.h/BuilderCommon.h.

// THE FOUR PLACEHOLDER HELPERS THAT USED TO SIT HERE WERE ALL ALREADY-NAMED FUNCTIONS, AND THREE OF THE
// FOUR ADDRESSES ENCODED IN THEIR NAMES WERE WRONG (corrected 2026-09-03 by reading the OG call sites in
// cWorldSnowManager::InitialiseObject 0x0046e9b0 instead of trusting the names):
//   Helper472dd0()      -> `call 004A2DD0` = cObjectList::GetpObjList()      (byte-DONE; ObjectList.h)
//   Helper4ab1c0()      -> `call 004AB1C0` = cObjectList::GetNumWorldCameras()   (the ONLY right one)
//   Helper472ec0(i)     -> `call 004AB220` = cObjectList::GetWorldCamera(int)
//   Helper4fd8c0(o, p)  -> `call 0046D830` = cWorldSnow::cWorldSnow(sInitSnow*, cCamera*) -- the ctor,
//                          a byte-DONE row of THIS FILE, which makes the alloc/if/else a `new` expression.
// 0x00472dd0 is not even a function: it is MID-BODY inside cExplosionSmokingDebris (the enclosing start is
// 0x00472d60), so a call there would pop the return address into esi. The sibling cWorldRainManager::
// InitialiseObject in src/rain/Rain.cpp -- same 0x114 extent, same shape -- was already written against the
// canonical names; this one had been left on invented placeholders. Nothing is unattributed here any more.
#include "ObjectList.h"   // cObjectList::GetpObjList (0x004a2dd0) / GetNumWorldCameras (0x004ab1c0)
                          // / GetWorldCamera (0x004ab220)

#include <new>

// cWorldSnowManager::InitialiseObject()  (OG 0x0046e9b0, 0x147; PS2 0x0026cc20, vtable slot 4)
// Written 28g from the decode 28f banked on the status row -- the dump was NOT re-derived.
//
// **BUILD VARIANT: /Oy- . The OG opens `push ebp` / `mov ebp,esp` / `sub esp,12`, the 26d/26g
// frame-pointer signature. This is a FLAGS axis, not a source shape -- compiled with the default
// flags the prologue can never match.**
//
// SHAPES PINNED FROM THE OG:
//  (1) THREE 4-BYTE LOCALS, and [ebp-4] IS REUSED THREE WAYS: seeded with 1.0f by an INTEGER
//      immediate store (`mov dword ptr [ebp-4],0x3f800000`), later fed to `fild` as an int, and
//      finally used as the loop's walking pointer. One slot, three types.
//  (2) THE COUNT IS STORED THEN CLAMPED, NOT CLAMPED THEN STORED: `mov [esi+104],eax` comes BEFORE
//      the `jle`, and the clamp path re-stores the literal 4. It is then RE-READ at the loop bottom.
//  (3) A THREE-ARM INTERPOLATION on the renderer's detail level (@+0x4d0), arms pinned individually:
//      detail <= 6 uses `fsubr` (K2 - n*K1); detail >= 8 uses `fadd` (n*K3 + K2, with `add edi,-8`);
//      otherwise the 1.0f default from (1) is simply left in place.
//  (4) +0xa0 IS DIVIDED BY THE COUNT FIRST (`cdq` / `idiv`), stored back, and only then scaled by the
//      interpolated factor and converted with `fistp`.
//  (5) THE LOOP walks `children` with a POINTER in [ebp-4] and a SEPARATE counter in edi.
//  (6) **A LATENT NULL DEREFERENCE IN THE OG, REPRODUCED DELIBERATELY: when the allocation fails the
//      OG sets eax to 0 and FALLS INTO the shared tail that stores it and then dispatches through it
//      (`mov [ebx],eax / mov edx,[eax] / call [edx]`). Both arms converge on that tail; only eax
//      differs. This is faithful reconstruction, not a bug to fix (rule 18).**
void cWorldSnowManager::InitialiseObject()
{
    int   detail = gpRenderer->m_detailLevel;
    float f = 1.0f;

    cObjectList *list = cObjectList::GetpObjList();
    cObject::InitialiseObject();      // 0x004a2f10, already byte-matched

    count = list->GetNumWorldCameras();
    if (count > 4)
        count = 4;
    if (count == 0)
        return;

    int n = m_init.f34 / count;
    m_init.f34 = n;

    if (detail <= 6)
        f = 1.0f - (float)(6 - detail) * 0.15f;
    else if (detail >= 8)
        f = (float)(detail - 8) * 0.2f + 1.0f;

    m_init.f34 = FloatToInt(f * (float)n);

    for (int i = 0; i < count; ++i) {
        children[i] = new cWorldSnow(&m_init, (cCamera *)list->GetWorldCamera(i));
        children[i]->Initialise();
    }
}

// The registry entry of this file, constructed at start-up by 0x0046eb50.
#include "ClassRegistration.h"

struct cRegisterWorldSnow : cClassRegistration {
    cRegisterWorldSnow() : cClassRegistration("cWorldSnow") {}
    void *MakeGameObj(int version, void *initData);   // slot 1, 0x0046eb70
};

cRegisterWorldSnow gRegisterWorldSnow;    // 0x00571ba0
cClassRegistration *pRegisterWorldSnow = &gRegisterWorldSnow;   // 0x0054714c

// cRegisterWorldSnow::MakeGameObj(int, void *)  (OG 0x0046eb70; PS2 cRegisterWorldSnow @0x26d030) -- allocate
// and construct the snow manager from the spawn descriptor.
void *cRegisterWorldSnow::MakeGameObj(int /*version*/, void *initData)
{
    return new cWorldSnowManager((sInitSnow *)initData);
}

// cScreenSnow::Regenerate(float)  (OG 0x0046d880, 0x152 bytes; name from the PS2 link map) -- put a flake somewhere new on the screen
// with a new size, angle, life and turning speed. `aspect` keeps it square.
void cScreenSnow::Regenerate(float aspect)
{
    float size = cRandomWrapper::GetRandomWrapper()->GetNonCriticalRandFloat() * 0.03f + 0.05f;
    // The last number is drawn first, as in the original; the order of arguments depends on the compiler.
    float positionY = GetRandomPos();
    float positionX = GetRandomPos();
    a->SetPosition(sPoint(positionX, positionY));
    a->Jump();              // port
    a->SetSize(sPoint(size, size * aspect));
    cRandomWrapper *random = cRandomWrapper::GetRandomWrapper();
    float turn = PI * 2.0f;
    a->SetAngle(random->a1.GetScaledRand(turn));
    m_life = FloatToInt(cRandomWrapper::GetRandomWrapper()->GetNonCriticalRandFloat() * 100.0f + 150.0f);
    m_turn = cRandomWrapper::GetRandomWrapper()->GetNonCriticalRandFloat() * 2.0f - 1.0f;
    m_i08 = 0;
    m_i04 = 0;
    m_i0c = 0;
}

// cWorldSnow::RenderDirectly(void*)  (OG 0x0046e3a0, 0x21f; PS2 0x0026c4b0; slot 3) -- keep the snow 25 units ahead of the
// camera, scatter it again when the camera has jumped more than half of that, and draw both halves, one texture each.
// OPEN (66%), one difference only: retail calls Vector::Dot 0x00431ef0 for the length of the jump, ours expands it (inline
// share 64, limit 54). With that call forced in a scratch probe every other byte is identical.
void cWorldSnow::RenderDirectly(void * /*pView*/)
{
    if (fieldc > 0) {
        Vector ahead;
        camera->MobilePhysics()->GetRotationMat()->GetColumn(2, ahead);
        ahead *= 25.0f;
        Vector centre = *camera->MobilePhysics()->GetPosition();
        centre += ahead;
        Vector move = m_centre;
        move -= centre;
        m_centre = centre;
        if (move.GetLength() > 12.5f)
            SetupParticles();
        if (m_fade > 0.0f) {
            Quaternion identity(Vector(0.0f, 0.0f, 0.0f), 1.0f);
            Vector zero(0.0f, 0.0f, 0.0f);
            gpRenderer->SetWorldMatrix(&identity, &zero);
            cParticle **p = m_particles;
            gpRenderer->SetRenderPipeline(RENDER_PIPELINE_BEGIN_PARTICLES);
            for (int i = 0; i < 2; i++) {
                int texture = i == 0 ? field10 : field14;
                cParticle **end = p + (fieldc >> 1);
                cParticle *first = *m_particles;
                gpRenderer->SetupParticleRendering(texture, first->m_mode, first->GetWidth(), first->GetSize());
                for (; p < end; p++)
                    gpRenderer->RenderParticle(**p);
            }
            gpRenderer->SetRenderPipeline(RENDER_PIPELINE_END_PARTICLES);
        }
    }
}

// cWorldSnow::SetupParticles()  (OG 0x0046e770, 0x1a5 bytes; PS2 0x26c7b0) -- find out whether the camera is in the
// open, then scatter all the particles round the centre again, half with each texture.
void cWorldSnow::SetupParticles()
{
    unsigned char c = (unsigned char)FloatToInt(m_fade * 255.0f);
    cBGRA colour;
    colour.a = c;
    colour.b = c;
    colour.g = c;
    colour.r = c;

    if (cOcclusionDeterminer::pOcclusionDeter != 0)
        m_outside = cOcclusionDeterminer::pOcclusionDeter->m_underground != 1;
    if (m_outside == 1)
        m_outside = gTheGameManager.m_reverbAreaMgr->IsOutsideAllAreas(camera);
    m_fade = m_outside == 0 ? 0.0f : 1.0f;

    cParticle **p = m_particles;
    for (int i = 0; i < 2; i++) {
        int texture = i == 0 ? field10 : field14;
        for (int j = 0; j < fieldc >> 1; j++, p++) {
            SetupParticle(*p);
            (*p)->m_tint = colour;
            (*p)->m_mode = (eTransparencyType)2;
            // The last number is drawn first, as in the original; the order of arguments depends on the compiler.
            float offsetZ = GetRandomPos();
            float offsetY = GetRandomPos();
            float offsetX = GetRandomPos();
            Vector offset(offsetX, offsetY, offsetZ);
            (*p)->m_pos = m_centre;
            (*p)->SetSize(0.5f, 0.5f);
            (*p)->m_size = 0.04f;
            (*p)->m_pos += offset;
            gParticleManager.StartAnew(*p);        // port
            (*p)->m_tex = cTextureRect(texture, cTextureUV(0.0f, 1.0f), cTextureUV(1.0f, 0.0f));
        }
    }
}

// cWorldSnow::Initialise()  (OG 0x0046da20, 0x2a1 bytes; PS2 0x26b3c0; slot 0) -- load the two flake textures, take an
// even number of particles from the pool and scatter them, then make the 15 flakes that melt on the screen.
void cWorldSnow::Initialise()
{
    sOverlayProps props;
    m_centre = Vector(0.0f, 0.0f, 0.0f);
    m_24 = Vector(0.0f, 0.0f, 0.0f);
    m_30 = Vector(0.0f, -0.1f, 0.0f);
    m_48 = -300;
    field4c = 0;
    m_outside = 1;
    m_fade = 1.0f;
    m_aspect = (float)camera->m_viewRect.w / (float)camera->m_viewRect.h;
    field10 = gpRenderer->LoadTexture("game data\\arctic\\textures\\snowflakes\\snowflake1.tga", 0, -1, 1, 1);
    field14 = gpRenderer->LoadTexture("game data\\arctic\\textures\\snowflakes\\snowflake2.tga", 0, -1, 1, 1);

    cMemorySystem *memory = cMemorySystem::GetMemorySys();
    m_particles = (cParticle **)memory->GetMemoryHigh((size_t)fieldc * sizeof(cParticle *), "Snow particles");
    int n;
    for (n = 0; n < fieldc; n++) {
        cParticle *p = gParticleManager.GetParticle();
        if (p == 0)
            break;
        m_particles[n] = p;
    }
    if (n & 1) {
        n--;
        gParticleManager.FreeParticle(m_particles[n]);
    }
    fieldc = n;
    SetupParticles();

    props.colour = 0xffffffff;
    props.flags = 0;
    props.i44 = 2;
    props.cameraType = 3;
    props.texture = cTextureRect(field10, cTextureUV(0.0f, 0.0f), cTextureUV(1.0f, 1.0f));
    for (int i = 0; i < 15; i++) {
        props.corner[0] = sPoint(0.0f, 0.0f);
        props.corner[1] = props.corner[0];
        props.corner[1] += sPoint(0.05f, 0.05f);
        props.angle = 0.0f;
        flakes[i].a = gOverlayManager.GetOverlay(props);
        flakes[i].a->SetScreenHold(SCREEN_HOLD_NONE);
        flakes[i].a->SetVisibility(0);
        flakes[i].visible = 0;
    }
}

// cWorldSnow::SetupParticle(cParticle*)  (OG 0x0046e650, 0x11c; name from the PS2 link map, expanded in SetupParticles
// there) -- the speed of a new particle: straight down in calm snow, else down with a little to each side.
void cWorldSnow::SetupParticle(cParticle *particle)
{
    if (field4c == 1) {
        particle->m_vel = Vector(0.0f, -0.1f, 0.0f);
    } else {
        float z = cRandomWrapper::GetRandomWrapper()->a1.GetScaledRand(1.0f);
        float y = cRandomWrapper::GetRandomWrapper()->a1.GetScaledRand(1.0f);
        float x = cRandomWrapper::GetRandomWrapper()->a1.GetScaledRand(1.0f);
        particle->m_vel = Vector((x - 0.5f) * 0.1f, (y - 0.5f) * 0.05f - 0.1f, (z - 0.5f) * 0.1f);
    }
}

// [inferred] The draw behind the wind: Update 0x0046dcd0 calls cRandqfloat::rand (0x0043bcb0) on the second stream here,
// and expands the header's draw everywhere else. The PS2 multiplies each of these draws by 1.0 before it takes 0.5 off; on the
// PC only the rounding of the draw is left (0x0046de7c, 0x0046ded2), hence the inner brackets (known only from the bytes).
static inline float NonCriticalRand(cRandomWrapper *random) { return 1.0f * (random->a1.rand()); }

// cWorldSnow::Update()  (OG 0x0046dcd0, 0x664; PS2 0x0026b780; slot 1) -- fade the snow in or out, turn the wind now and
// then, move the particles and keep them round the centre, and let flakes land on the screen when the camera moves into
// the snow or the snow blows into the camera.
int cWorldSnow::Update()
{
    int land = 0;
    Vector high = m_centre;
    Vector low = m_centre;
    Vector oldWind = m_30;

    if (cOcclusionDeterminer::pOcclusionDeter != 0)
        m_outside = cOcclusionDeterminer::pOcclusionDeter->m_underground != 1;
    if (m_outside == 1)
        m_outside = gTheGameManager.m_reverbAreaMgr->IsOutsideAllAreas(camera);
    if (m_outside == 1) {
        m_fade += cAtomPhysics::Physics30FPSRatio * (1.0f / 120.0f);
        if (m_fade > 1.0f)
            m_fade = 1.0f;
    } else {
        m_fade -= cAtomPhysics::Physics30FPSRatio * (1.0f / 15.0f);
        if (m_fade < 0.0f)
            m_fade = 0.0f;
    }

    unsigned char c = (unsigned char)FloatToInt(m_fade * 255.0f);
    cBGRA colour;
    colour.a = c;
    colour.b = c;
    colour.g = c;
    colour.r = c;

    high.x += 25.0f;
    high.y += 25.0f;
    high.z += 25.0f;
    low.x -= 25.0f;
    low.y -= 25.0f;
    low.z -= 25.0f;

    if (m_48 == -300) {
        if (NonCriticalRand(cRandomWrapper::GetRandomWrapper()) > 0.995f) {
            if (field4c == 1) {
                // The last number is drawn first, as in the original; the order of arguments depends on the compiler.
                float windZ = (NonCriticalRand(cRandomWrapper::GetRandomWrapper()) - 0.5f) * 0.2f;
                float windX = (NonCriticalRand(cRandomWrapper::GetRandomWrapper()) - 0.5f) * 0.2f;
                m_windStep = Vector(windX, -0.15f, windZ);
            }
            else {
                // The last number is drawn first, as in the original; the order of arguments depends on the compiler.
                float windZ = (NonCriticalRand(cRandomWrapper::GetRandomWrapper()) - 0.5f) * 0.2f;
                float windX = (NonCriticalRand(cRandomWrapper::GetRandomWrapper()) - 0.5f) * 0.2f;
                m_windStep = Vector(windX, -0.1f, windZ);
            }
            m_windStep -= m_30;
            m_48 = 200;
            m_windStep *= 0.005f;
        }
    } else {
        m_48--;
        if (m_48 > 0)
            m_30 += m_windStep;
    }

    if (m_fade > 0.0f) {
        cParticle **p = m_particles;
        for (int i = 0; i < fieldc; i++, p++) {
            const Vector before = (*p)->m_pos;      // port
            if ((*p)->m_pos.x > high.x)
                (*p)->m_pos.x -= 50.0f;
            else if ((*p)->m_pos.x < low.x)
                (*p)->m_pos.x += 50.0f;
            if ((*p)->m_pos.y > high.y)
                (*p)->m_pos.y -= 50.0f;
            else if ((*p)->m_pos.y < low.y)
                (*p)->m_pos.y += 50.0f;
            if ((*p)->m_pos.z > high.z)
                (*p)->m_pos.z -= 50.0f;
            else if ((*p)->m_pos.z < low.z)
                (*p)->m_pos.z += 50.0f;
            Vector jump = (*p)->m_pos;
            jump -= before;
            gParticleManager.MoveOldPlace(*p, jump);     // port: to the other side, not across the picture
            Vector &velocity = (*p)->m_vel;
            velocity -= oldWind;
            velocity += m_30;
            (*p)->m_pos += (*p)->m_vel;
            (*p)->m_tint = colour;
        }
    }

    if (camera != 0) {
        Vector move = *camera->MobilePhysics()->GetPosition();
        move -= m_24;
        m_24 = *camera->MobilePhysics()->GetPosition();
        float length = move.GetLength();
        Matrix rotation = *camera->MobilePhysics()->GetRotationMat();
        Vector ahead;
        ahead.x = rotation.Get(0, 2);
        ahead.y = rotation.Get(1, 2);
        ahead.z = rotation.Get(2, 2);
        if (length > 0.005f) {
            if (ahead.Dot(move) > 0.0f) {
                float draw = cRandomWrapper::GetRandomWrapper()->GetNonCriticalRandFloat();
                if (draw > 1.0f - (length < 1.0f ? length : 1.0f) * 0.5f)
                    land = 1;
            }
        } else if (ahead.Dot(m_30) < 0.0f) {
            if (cRandomWrapper::GetRandomWrapper()->GetNonCriticalRandFloat() > 0.95f)
                land = 1;
        }
    }

    for (int i = 0; i < 15; i++) {
        if (flakes[i].visible == 1) {
            if (flakes[i].m_i04++ >= 30) {
                flakes[i].m_i0c = FloatToInt(cRandomWrapper::GetRandomWrapper()->GetNonCriticalRandFloat() * 0.8f) + 2;
                flakes[i].m_i04 = 0;
            }
            if (flakes[i].m_i08 < flakes[i].m_i0c)
                flakes[i].m_i08++;
            else if (flakes[i].m_i08 > flakes[i].m_i0c)
                flakes[i].m_i08--;
            flakes[i].a->MovePosition(sPoint(0.0f, (float)flakes[i].m_i08 / 8000.0f));
            flakes[i].a->SetAngle(flakes[i].a->props.angle + flakes[i].m_turn * ((float)flakes[i].m_i08 / 256.0f));
            if (--flakes[i].m_life <= 0)
                flakes[i].visible = 0;
        } else if (land == 1) {
            land = 0;
            if (m_outside == 1) {
                flakes[i].Regenerate(m_aspect);
                flakes[i].visible = 1;
            }
        }
        int life = flakes[i].m_life;
        flakes[i].a->SetColour(cBGRA((unsigned char)life, (unsigned char)life, (unsigned char)life, (unsigned char)life));
    }
    return 1;
}
