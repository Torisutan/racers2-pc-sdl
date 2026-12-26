// Particles.cpp — cParticleManager pool + renderer registry (PC reconstruction).
// PS2 oracle: Particles.cpp. See include/Particles.h for layout/anchors. Backend: base (SP6 9782) /O2.

#include "Particles.h"
#include "MemorySystem.h"   // cMemorySystem::GetMemorySys()->FreeMemory + ::operator delete
#include "MathsConstants.h"

// The particle pool. DEFINED HERE as its single LR2.MAP owner (`gParticleManager ... found in
// Particles.cpp`, PS2 .bss 172 bytes -- zero-initialised, no user-declared ctor). Declared
// `extern` in include/Particles.h, which the effect TUs include.
cParticleManager gParticleManager;              // 0x0067a318  (LR2.MAP .bss, 0xac bytes modelled)

// port: the places of the particles one step ago, in the order of the pool. Not in cParticle, which keeps its size.
static const int NumParticles = 4000;
struct sOldParticlePlace {
    sParticlePlace place;
    int            isKnown;     // 0: it is new, or was put somewhere else
};
static sOldParticlePlace *sOldPlaces;
static float sSubFrame;

void cParticleManager::StoreOldPlaces()
{
    if (sOldPlaces == 0)
        return;
    for (const cParticle *p = activeHead; p != 0; p = p->next) {
        sOldParticlePlace &old = sOldPlaces[p - poolBase];
        old.place.position = p->m_pos;
        old.place.width = p->m_f38;
        old.place.height = p->m_f3c;
        old.isKnown = 1;
    }
}

void cParticleManager::SetSubFrame(float subFrame)
{
    sSubFrame = subFrame;
}

sParticlePlace cParticleManager::GetPlace(const cParticle &particle) const
{
    sParticlePlace place = { particle.m_pos, particle.m_f38, particle.m_f3c };
    if (sSubFrame == 0.0f || sOldPlaces == 0)
        return place;
    const sOldParticlePlace &old = sOldPlaces[&particle - poolBase];
    if (old.isKnown) {
        place.position.x += (old.place.position.x - place.position.x) * sSubFrame;
        place.position.y += (old.place.position.y - place.position.y) * sSubFrame;
        place.position.z += (old.place.position.z - place.position.z) * sSubFrame;
        place.width += (old.place.width - place.width) * sSubFrame;
        place.height += (old.place.height - place.height) * sSubFrame;
    }
    return place;
}

void cParticleManager::StartAnew(const cParticle *p)
{
    if (p != 0 && sOldPlaces != 0)
        sOldPlaces[p - poolBase].isKnown = 0;
}

void cParticleManager::MoveOldPlace(const cParticle *p, const Vector &by)
{
    if (p != 0 && sOldPlaces != 0 && sOldPlaces[p - poolBase].isKnown)
        sOldPlaces[p - poolBase].place.position += by;
}

// cParticleManager::GetObjectSize()  (OG 0x004bd3b0; PS2 cParticleManager::GetObjectSize) -- the object size.
int cParticleManager::GetObjectSize()
{
    return 0xac;
}

// cParticleManager::UpdateObject(float)  (OG 0x004bd3c0, 0x2e; PS2 0x002c5d00, vtable slot 6) -- tick
// every registered renderer, then report "handled" by returning 1.
//
// THREE SHAPES PINNED FROM THE OG, ALL LOAD-BEARING:
//  (1) A WALKING POINTER *AND* A SEPARATE INDEX, BOTH LIVE (the 27j lever). The OG seeds
//      `lea edi,[ebx+92]` and `xor esi,esi`, then each iteration does `mov ecx,[edi]` / `inc esi` /
//      `add edi,4` / `cmp esi,eax`. An `renderers[i]` subscript would fold both into one indexed
//      addressing mode (`[ebx+esi*4+0x5c]`) and lose edi entirely.
//  (2) THE COUNT IS RE-READ EVERY ITERATION -- `mov eax,dword ptr [ebx+88]` sits INSIDE the loop body,
//      after the virtual call. Do not hoist it into a local; the call could change it, and the OG
//      reloads accordingly (the un-hoisting lever, 26a/26j/27j).
//  (3) THE `dt` PARAMETER IS DEAD. It is never read -- the OG only balances it with `ret 4`.
//

#include "Renderer.h"        // cRenderer spine
#include "RenderCache.h"     // cRenderCache::Render (groupedCache)
#include "EffectRenderer.h"  // cEffectRenderer::Render / Update


// cParticleManager::Render()  (OG 0x004bd3f0, 0x8e = 46 insns, no padding -- the row's size was flagged
// UNVERIFIED by the 28i sweep and is CONFIRMED here by byte accounting; vtable slot 2).
// Owner Particles.cpp, read from the row.
//
// SHAPES PINNED FROM --dump-og:
//  (1) `call dword ptr [eax+292]` is +0x124 = cRenderBatchVT::SetBatchMode, ALREADY MODELLED in
//      include/RenderBatchVT.h as slot 73. Four calls: 0 to open, a CONDITIONAL 14, then 5, then 6.
//  (2) THE TWO 10-BYTE STORES AT +1224/+1228 HOLD LITERAL 0 -- read out of the image, not assumed
//      to be relocs (the 28l lesson: a masked operand is not automatically an address).
//  (3) THE LOOP IS 28a's BYTE-MATCHED SHAPE REUSED: index and walking pointer both live
//      (`inc esi` alongside `add edi,4`), with rendererCount RE-READ at the bottom of every pass.
//  (4) ONE exit, so no epilogue question arises.
void cParticleManager::Render()
{
    gpRenderer->RenderCache(1);
    gpRenderer->SetRenderPipeline(RENDER_PIPELINE_BEGIN_PARTICLES);

    cEffectRenderer **pp = renderers;
    for (int i = 0; i < rendererCount; ++i, ++pp)
        (*pp)->Render();

    gpRenderer->SetRenderPipeline(RENDER_PIPELINE_END_PARTICLES);
}

int cParticleManager::UpdateObject(float /*dt*/)
{
    cEffectRenderer **pp = renderers;
    for (int i = 0; i < rendererCount; ++i, ++pp)
        (*pp)->Update();
    return 1;
}

// cParticleManager::RegisterRenderer(cEffectRenderer*)  (OG 0x004bd480, 0x14 bytes) — append to the
// renderer array. PS2 twin cParticleManager::RegisterRenderer 0x002c5e60.
void cParticleManager::RegisterRenderer(cEffectRenderer *r)
{
    renderers[rendererCount] = r;
    rendererCount++;
}

// cParticleManager::UnregisterRenderer(cEffectRenderer*)  (OG 0x004bd4a0, 0x43 bytes) — linear
// search for `r`, then compact the array over the hole. PS2 twin 0x002c5e80.
void cParticleManager::UnregisterRenderer(cEffectRenderer *r)
{
    // Statement shape from the PS2 twin: counted search, then a counted shift that re-reads rendererCount.
    for (int i = 0; i < rendererCount; i++) {
        if (renderers[i] == r) {
            rendererCount--;
            for (; i < rendererCount; i++)
                renderers[i] = renderers[i + 1];
            return;
        }
    }
}

// cParticleManager::GetParticle()  (OG 0x004bd4f0, 0x91 bytes) — pop the free-list head, link it in
// at the active-list head, and reset its fields to defaults. Returns 0 when the pool is empty.
// PS2 twin cParticleManager::GetParticle 0x002c5f00.
cParticle *cParticleManager::GetParticle()
{
    cParticle *p = freeHead;
    if (p == 0)
        return 0;
    freeHead = p->next;
    p->next = activeHead;
    p->prev = 0;
    if (activeHead != 0)
        activeHead->prev = p;
    activeHead = p;
    StartAnew(p);               // port

    p->m_tint = cBGRA(0xffffffff);
    p->m_colour = cBGRA(0xffffffff);
    p->m_f38 = 1.0f;
    p->m_f3c = 1.0f;
    p->m_size = 1.0f;
    p->m_mode = TRANSPARENCY_OPAQUE;
    p->m_vel = Vector(0.0f, 0.0f, 0.0f);
    p->m_depthBias = 0.0f;
    p->m_f40 = 0;
    return p;
}


// cParticleManager::InitialiseObject()  (OG 0x004bd2e0, ~0x9a bytes) — allocate the 4000-slot
// particle pool (0x68 bytes/slot), construct each slot's inner array, then thread every slot onto the
// free list (prev/next @ +0x60/+0x64) with the tail's next nulled. Name [inferred].
void cParticleManager::InitialiseObject()
{
    cParticle *prev = 0;
    cObject::InitialiseObject();
    poolBase = new cParticle[NumParticles];
    sOldPlaces = new sOldParticlePlace[NumParticles]();     // port
    activeHead = 0;
    freeHead = poolBase;

    cParticle *cur = poolBase;
    for (int i = 0; i < NumParticles; i++) {
        cur->prev = prev;
        cur->next = cur + 1;
        prev = cur;
        cur++;
    }
    poolBase[NumParticles - 1].next = 0;
}


// cParticleManager::ShutDownObject()  (OG 0x004bd380, 0x29 bytes; PS2 0x002c5ca0, vtable slot 7) -- the REAL
// ShutDownObject: free the particle-pool allocation @+0x9c, then chain to the cObject base ShutDownObject.
#include "Object.h"   // cObject::ShutDownObject 0x004a2fe0 (base teardown)
void cParticleManager::ShutDownObject()
{
    if (poolBase != 0) {
        delete[] poolBase;
        delete[] sOldPlaces;            // port
        sOldPlaces = 0;
        poolBase = 0;
        activeHead = 0;
        freeHead = 0;
    }
    cObject::ShutDownObject();            // 0x004a2fe0
}



// cParticleManager::FreeParticle(cParticle*)  (OG 0x004bd590, 0x3e bytes) — unlink from the active
// list, push onto the free list. PS2 twin cParticleManager::FreeParticle 0x002c5fe0.
void cParticleManager::FreeParticle(cParticle *p)
{
    if (p != 0 && poolBase != 0) {      // port: retail writes into the deleted pool when waterfalls end after it
        cParticle *next = p->next;
        cParticle *prev = p->prev;
        if (next != 0)
            next->prev = prev;
        if (prev != 0)
            prev->next = next;
        else
            activeHead = next;
        cParticle *fh = freeHead;
        p->prev = 0;
        p->next = fh;
        freeHead = p;
    }
}

// t1299 DEPARTURE NOTE [renamed-from]: the FOUR bodies that opened Renderer.cpp's run --
//   0x004bd5e0 TWOPI's start-up code (the shared-header 2*PI constant, i.e. the TU MARKER)
//   0x004bd5f0 InitialiseRenderCache / 0x004bd6d0 FreeRenderCache / 0x004bd710 ClearRenderCache
// -- USED TO BE DEFINED HERE and now live in src/render/Renderer.cpp. The move was owed since
// t1189 and deferred there in as many words ("gets its own tick"); t1247 named it a FILING debt.
//
// WHY THEY WERE NEVER THIS TU'S: LR2.MAP attests `Clear__12cRenderCacheFv (func,global) found in
// Renderer.cpp` -- out-of-line, exactly one compiland -- and the marker wall agrees: between the
// 2*PI marker at 0x004bd5e0 and the next at 0x004becd0 there are 26 bodies, and every attested
// one says Renderer.cpp -- 22 attested, 20 of them (func,global) and 2 COMDATs, which cannot
// vote (t1298). This file's own run ENDS at 0x004bd590.
//
// THE OLD ARGUMENT FOR KEEPING THE MARKER HERE WAS CIRCULAR, AND THIS IS WHY IT IS RECORDED:
// it read "the owning .obj is settled by CONTAINMENT: this sits between two byte-DONE rows of
// this file, 0x004bd590 and 0x004bd5f0" -- but 0x004bd5f0 was itself misfiled, so the argument
// used the error as its own evidence. A containment argument is only as good as the filing of
// its endpoints, and a MARKER is a WALL: it is the boundary, never something contained by it.
//
// This note is a HISTORICAL reference, not a claim on those addresses.
