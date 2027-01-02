// Lightning.cpp — the segmented lightning effect and its object factory.

#include "ObjectAt.h"
#include "Splashes.h"     // port
#include "FloatBits.h"
#include "Lightning.h"
#include "PortableMaths.h"
#include "Camera.h"        // gCurrentCamera -> m_cullingPlanes (cCullingPlanes)
#include "Particles.h"     // gParticleManager.FreeParticle (0x4bd590)
#include "Renderer.h"      // cRenderer::UnloadTexture (0x4c0ee0) / UnloadMaterial (0x4c1050)
#include "MathsConstants.h"

// This TU's one 2*PI is MathsConstants.h's TWOPI [inferred]: start-up initializer 0x004fc760 -> 0x006f9a50.
// The following thread initializer also reads this TU's PI.

#include "RenderGroup.h"   // cRenderGroup spine -- ~cRenderGroup() 0x004a7cc0 (shared prim teardown)

// 0x004fd630. The threads' point arrays construct themselves; the descriptor starts from its defaults.
cLightning::cLightning(sInitLightning *init) : cObject(9, init, 0)
{
    descriptor = *init;
}

// 0x004fd580. PAL RenderDirectly inlines cLightningThread::Render.
// 08.12.2026: BYTE-IDENTICAL, but NOT PROMOTED. The cull loop below is a HAND EXPANSION of the header inline
// cCullingPlanes::IsSphereInside(const Vector*, float) (LR2.MAP: multidef in Lightning.cpp and 7 other
// compilands). The dev wrote `if (!gCurrentCamera->m_cullingPlanes.IsSphereInside(&centre, radius)) return;`;
// it cannot be written that way until the culling-inline-view question is resolved (journal), because a
// header inline would also inline the out-of-line 0x004aa730 calls in IsVisible / cWaterSheet::Render.
// The expansion pins the inline's real body: negate the radius FIRST (0x004aa730 also opens fld/fchs),
// then walk m_normal / m_point to m_normalEnd. Raw-free; slot 19 is cRenderer::ProcessAndRenderGeometry.
void cLightningThread::Render()
{
    float negRadius = -radius;
    cCullingPlanes *planes = &gCurrentCamera->m_cullingPlanes;
    Vector *n = planes->m_normal;
    Vector *p = planes->m_point;
    while (n < planes->m_normalEnd) {
        float d = (centre.x - p->x) * n->x;
        d = d + (centre.y - p->y) * n->y;
        d = d + (centre.z - p->z) * n->z;
        if (d <= negRadius)
            return;
        n++;
        p++;
    }

    UpdateVertexBuffer();
    gpRenderer->ProcessAndRenderGeometry(*renderGroup);
}

// 0x004fdbd0, PAL 0x00371cf0. Render each active thread.
void cLightning::RenderDirectly(void * /*ctx*/)
{
    gpRenderer->SetNoWorldMatrix();

    for (int i = 0; i < descriptor.threadCount; i++)
        threads[i].Render();
}

void cLightning::Render()
{
    if (visible) {
        if (particles[0] != 0) {
            int z = gpRenderer->GetZOrder(&descriptor.start);
            gpRenderer->AddSorted(RENDER_TYPE_5, 0, this, z);
        }
        if (particles[0] != 0) {
            int z = gpRenderer->GetZOrder(&descriptor.start);
            gpRenderer->AddSorted(RENDER_TYPE_2, 0, particles[0], z);
        }
        if (particles[1] != 0) {
            int z = gpRenderer->GetZOrder(&descriptor.end);
            gpRenderer->AddSorted(RENDER_TYPE_2, 0, particles[1], z);
        }
    }
}

// 0x004fd600. PAL ShutDownObject inlines the thread's Shutdown.
void cLightningThread::Shutdown()
{
    if (renderGroup) {
        delete renderGroup;
        renderGroup = 0;
    }
}

// 0x004fdc10, PAL 0x00371da0.
void cLightning::ShutDownObject()
{
    gSplashes.RemoveBeam(this);     // port
    for (int i = descriptor.threadCount - 1; i >= 0; i--)
        threads[i].Shutdown();
    if (particles[1])
        gParticleManager.FreeParticle(particles[1]);
    if (particles[0])
        gParticleManager.FreeParticle(particles[0]);
    gpRenderer->UnloadTexture(particleTexture, 1);
    gpRenderer->UnloadTexture(texture, 1);
    gpRenderer->UnloadMaterial(material);
    cObject::ShutDownObject();
}

// 0x004fdce0. PAL 0x00371ef0 allocates the same 0x20c0-byte object.
void *cRegisterLightning::MakeGameObj(int /*version*/, void *initData)
{
    return new cLightning((sInitLightning *)initData);
}
#include "Maths.h"          // Vector
#include "Random.h"         // cRandomWrapper -- the LCG is INLINED here

// 0x0050d890 -- ATTESTED as a GLOBAL function by LR2.MAP: `GetBezierPoint__FPC6VectorifR6Vector`
// (the `__F` mangling carries no class). Evaluate an n-point Bezier at t into `out`.
void GetBezierPoint(const Vector *pts, int n, float t, Vector &out);

// cLightningThread::UpdateBezier(int rebuild)  (OG 0x004fcba0, 0x2a2 bytes; PS2
// UpdateBezier__16cLightningThreadFi @0x370be0) -- body-confirmed against the twin.
//
// Re-shape one lightning thread. The thread holds TWO point buffers (+0x000 and +0x180, selected by the
// index at +0x608) plus the live point array at +0x300 and a per-point delta at +0x480; a countdown at
// +0x600 says how many frames of interpolation are left.
//
// While the countdown is running this just ADDS the per-point delta to every live point and ticks down --
// that is the cheap path taken on most frames. When it reaches zero the thread is re-shaped: eight control
// points are re-randomised inside the owner's spread (+0x5c), the buffer index FLIPS, the new buffer is
// filled by evaluating the Bezier at even t, and the delta array is set to (new - old) / steps so the next
// `steps` frames interpolate smoothly between the two shapes. Note Y is left at zero throughout -- the
// scatter is purely in X and Z, and the bolt's vertical run comes from the caller's transform.
//
// `ControlPoints` is a FUNCTION-LOCAL STATIC (the twin names it ControlPoints_1574 and constructs it with
// __construct_array of 8 x 0xc). On PC that shows up as the compiler's one-time guard word plus an atexit
// registration for the array destructor.
void cLightningThread::UpdateBezier(int rebuild)
{
    if (framesLeft == 0) {
        float t = 0.0f;
        float inv, step;
        step = 1.0f / (float)(init->pointCount - 1);
        inv = 1.0f / (float)interpolationFrames;
        static Vector ControlPoints[8];

        float spread = init->spread;
        float half = spread * 0.5f;
        for (int c = 0; c < 8; c++) {
            ControlPoints[c].x = spread * cRandomWrapper::GetRandomWrapper()->GetNonCriticalRandFloat() - half;
            ControlPoints[c].y = 0.0f;
            ControlPoints[c].z = spread * cRandomWrapper::GetRandomWrapper()->GetNonCriticalRandFloat() - half;
        }

        curveIndex ^= 1;
        Vector *next = bezier[curveIndex];
        Vector *prev = bezier[curveIndex ^ 1];
        if (rebuild == 1) {
            for (int i = 0; i < init->pointCount; i++, prev++) {
                GetBezierPoint(ControlPoints, 8, t, *prev);
                t += step;
            }
            prev = bezier[curveIndex ^ 1];
            t = 0.0f;
        }

        for (int i = 0; i < init->pointCount; i++, next++, prev++) {
            GetBezierPoint(ControlPoints, 8, t, *next);
            interpolated[i] = *prev;
            delta[i].x = inv * (next->x - prev->x);
            delta[i].y = 0.0f;
            delta[i].z = inv * (next->z - prev->z);
            t += step;
        }
        framesLeft = interpolationFrames;
    } else {
        for (int i = 0; i < init->pointCount; i++) {
            interpolated[i] += delta[i];
        }
        framesLeft--;
    }
}
// ---------------------------------------------------------------------------------------------
#include "VertexBuffer.h"   // cVertexBuffer: Open/Close (1/2), GetVertexSize (11), GetVertexOffset (14), GetVectorOffset (15)
#include "PrimitiveBuffer.h"
#include "MemorySystem.h"
#include "MobilePhysics.h"   // cAtomPhysics::PhysicsFPS
#include "FloatToInt.h"
#include "FMemcpy.h"
#include "Textures.h"   // cMaterialProps

// cLightningThread::Initialise(sInitLightning&, int, int)  (OG 0x004fc770, 0x427; PS2 0x00370640) -- build the bolt's
// render group: four vertices and four triangles for each step along it, two strips that cross. Then shape it twice, so
// that there is a curve to start from and one to move to.
void cLightningThread::Initialise(sInitLightning &initData, int material, int texture)
{
    int i;
    init = &initData;
    cRandomWrapper *random = cRandomWrapper::GetRandomWrapper();
    float turn = PI * 2.0f;
    phase = random->a1.GetScaledRand(turn);
    phaseSpeed = PI / 60.0f;
    phaseStep = (cRandomWrapper::GetRandomWrapper()->GetNonCriticalRandFloat() * 2.0f + 1.0f) * PI / (float)init->pointCount;

    renderGroup = new cRenderGroup;
    vertexCount = init->pointCount * 4;
    triangleCount = init->pointCount * 4 - 4;
    int numIndices = triangleCount * 3;
    renderGroup->SetMaterial(material);
    renderGroup->SetNumPrimitives(triangleCount);
    renderGroup->SetNumVertices(vertexCount);
    renderGroup->SetVertexBuffer((cVertexBuffer *)gpRenderer->CreateVertexBuffer(9, vertexCount, 1, 1));
    renderGroup->SetPrimitiveBuffer((cPrimitiveBuffer *)gpRenderer->CreatePrimitiveBuffer(PRIMITIVE_TYPE_0, numIndices));
    renderGroup->SetFlag5(1);
    renderGroup->m_textureBlends.Clear();
    renderGroup->m_textureBlends.AddBlend(0, texture, 0, 3);

    cPrimitiveBuffer *buffer = renderGroup->f10;
    if (buffer->Open(0, 0, 1) == 1) {
        unsigned short *indices = (unsigned short *)cMemorySystem::GetMemorySys()->GetMemory((size_t)(numIndices * 2), "Temp indices");
        unsigned short *p = indices;
        for (i = 0; i < triangleCount >> 2; i++) {
            short base = (short)(i * 4);
            *p++ = (unsigned short)base;
            *p++ = (unsigned short)(base + 1);
            *p++ = (unsigned short)(base + 5);
            *p++ = (unsigned short)base;
            *p++ = (unsigned short)(base + 5);
            *p++ = (unsigned short)(base + 4);
            *p++ = (unsigned short)(base + 3);
            *p++ = (unsigned short)(base + 2);
            *p++ = (unsigned short)(base + 6);
            *p++ = (unsigned short)(base + 3);
            *p++ = (unsigned short)(base + 6);
            *p++ = (unsigned short)(base + 7);
        }
        fmemcpy(buffer->nextIndex, indices, (size_t)(numIndices * 2));
        buffer->nextIndex += numIndices;
        cMemorySystem::GetMemorySys()->FreeMemory(indices);
        buffer->Close(1, 1);
    }

    cVertexBuffer *vertices = renderGroup->fc;
    if (vertices->Open(0, 0, 1, 0) == 1) {
        vertices->SetVertex(0);
        for (i = 0; i < vertexCount >> 2; i++) {
            vertices->SetTextureCoord(0, cTextureUV(0.0f, 0.0f));
            vertices->SetNextVertex();
            vertices->SetTextureCoord(0, cTextureUV(1.0f, 0.0f));
            vertices->SetNextVertex();
            vertices->SetTextureCoord(0, cTextureUV(0.0f, 1.0f));
            vertices->SetNextVertex();
            vertices->SetTextureCoord(0, cTextureUV(1.0f, 1.0f));
            vertices->SetNextVertex();
        }
        vertices->Close(1);
    }
    gpRenderer->FinaliseRenderGroup(*renderGroup);

    verticesUpdated = 0;
    interpolationFrames = FloatToInt((float)cAtomPhysics::PhysicsFPS * init->interpolationTime);
    curveIndex = 0;
    for (i = 0; i < 2; i++) {
        framesLeft = 0;
        UpdateBezier(1);
    }
}

// cLightningThread::UpdateVertexBuffer()  (OG 0x004fd400, 0x17c; PS2 0x00371570) -- once per change: scale both side
// offsets to the thread's width and write four vertices per point, one each side of it along both offsets.
void cLightningThread::UpdateVertexBuffer()
{
    if (verticesUpdated == 0) {
        cVertexBuffer *vb = renderGroup->fc;
        offsetA *= init->width;
        offsetB *= init->width;
        if (vb->Open(0, 0, 1, 0) == 1) {
            char *p = vb->GetVertexOffset(0) + vb->GetVectorOffset();
            int stride = vb->GetVertexSize();
            int n = init->pointCount;
            Vector *q = points;
            for (int i = 0; i < n; i++, q++) {
                ObjectAt<Vector>(p)->x = q->x + offsetA.x;
                ObjectAt<Vector>(p)->y = q->y + offsetA.y;
                ObjectAt<Vector>(p)->z = q->z + offsetA.z;
                p += stride;
                ObjectAt<Vector>(p)->x = q->x - offsetA.x;
                ObjectAt<Vector>(p)->y = q->y - offsetA.y;
                ObjectAt<Vector>(p)->z = q->z - offsetA.z;
                p += stride;
                ObjectAt<Vector>(p)->x = q->x + offsetB.x;
                ObjectAt<Vector>(p)->y = q->y + offsetB.y;
                ObjectAt<Vector>(p)->z = q->z + offsetB.z;
                p += stride;
                ObjectAt<Vector>(p)->x = q->x - offsetB.x;
                ObjectAt<Vector>(p)->y = q->y - offsetB.y;
                ObjectAt<Vector>(p)->z = q->z - offsetB.z;
                p += stride;
            }
            vb->Close(1);
        }
        verticesUpdated = 1;
    }
}

// cLightning::InitialiseObject()  (OG 0x004fd730, 0x2f5; PS2 0x00371780, vtable slot 4) -- load the material and the two
// textures, put a glowing particle at each end, build the threads and run the first tick. Ends that lie on top of each
// other are moved apart by one unit.
void cLightning::InitialiseObject()
{
    cMaterialProps props;
    cObject::InitialiseObject();
    visible = 1;

    props.props.m_colour0 = sColour(0.0f, 0.0f, 0.0f, 0.0f);
    props.props.m_colour10 = sColour(0.0f, 0.0f, 0.0f, 0.0f);
    props.props.m_colour20 = sColour(0.0f, 0.0f, 0.0f, 0.0f);
    props.props.m_lightColour = sColour(1.0f, 1.0f, 1.0f, 1.0f);
    props.props.m_unknown40 = 0.0f;
    props.props.m_unknown44 = 0.0f;
    props.props.m_blendMode = 4;
    material = gpRenderer->LoadMaterial(&props, 0);
    texture = gpRenderer->LoadTexture("game data\\common\\textures\\lightning.tga", 0, -1, 1, 1);
    particleTexture = gpRenderer->LoadTexture("game data\\common\\effects\\common\\textures\\flares\\big_flare.tga", 0, -1, 1, 1);

    Vector span = descriptor.end;
    span -= descriptor.start;
    if (span.GetLengthSquared() < 0.001f) {
        descriptor.end = descriptor.start;
        descriptor.end += Vector(1.0f, 0.0f, 0.0f);
    }

    int i;
    for (i = 0; i < 2; i++) {
        particles[i] = gParticleManager.GetParticle();
        if (particles[i] != 0) {
            if (i == 0)
                particles[i]->m_pos = descriptor.start;
            else
                particles[i]->m_pos = descriptor.end;
            particles[i]->m_tex = cTextureRect(particleTexture, cTextureUV(0.0f, 1.0f), cTextureUV(1.0f, 0.0f));
            particles[i]->SetSize(descriptor.particleSize, descriptor.particleSize);
            particles[i]->m_mode = TRANSPARENCY_ADDITIVE;
            particles[i]->m_depthBias = -0.01f;
        }
    }

    for (i = 0; i < descriptor.threadCount; i++)
        threads[i].Initialise(descriptor, material, texture);
    UpdateObject(0.0f);
}

// cLightning::UpdateObject(float)  (OG 0x004fda30, 0xe3; PS2 0x00371a90, vtable slot 6) -- tick every
// active bolt, push a fresh flicker value into the two attached particles, and occasionally toggle a flag.
//
// SHAPES PINNED FROM `--dump-og` BEFORE WRITING:
//  (1) THE LCG IS INLINED TWICE, NOT CALLED. Both sites are the idiom this TU already uses (see
//      UpdateBezier above): GetRandomWrapper() [0x004b99b0, byte-matched in src/random] then
//      `s = c[5]*c[9] + c[6]; c[9] = s; bits = (c[8] & s) | c[7]`, reinterpreted as a float in [1,2)
//      and brought to [0,1) by `- g_one52f2d0`. The `imul` operand order is c[5]*c[9], NOT c[9]*c[5]
//      -- the OG loads c[5] first (`mov ecx,[eax+20]`) and multiplies BY c[9].
//      The `add eax,20` before the [+4/+8/+12/+16] reads is the BIASED BASE POINTER (25e): the stream
//      being used is `a1`, the SECOND cRandqfloat, at wrapper +0x14.
//  (2) THE BOLT LOOP WALKS A POINTER (`add ebx,2040`) WITH A SEPARATE COUNTER, and RE-READS `count`
//      every iteration (27j/28a/28d + the un-hoisting lever).
//  (3) THE PARTICLE LOOP IS A DOWN-COUNTER: `mov edx,2 / ... / dec edx / jnz`, walking `ecx` by 4 over
//      the two particle pointers at +0x20b8/+0x20bc, skipping nulls.
//  (4) THE FLICKER IS COPIED VIA AN INTEGER REGISTER (`mov edi,[esp+8]` then two `mov [eax+56/60],edi`)
//      -- that is MSVC's own float-copy choice from a float local, as in 28c; write plain assignments.
//  (5) THE `!= 1.0f` TEST IS AN INTEGER BIT COMPARE: the OG emits `cmp dword ptr [esi+8352],0x3f800000`
//      (immediate read from the image at 0x004fdabe), not an fcomp.
//  (6) THE FINAL GUARD IS STRICT `<`: `test ah,1` (C0) with `jz` skipping, so the toggle happens only
//      when the new sample is BELOW the threshold (27q's decode). The toggle itself is `^= 1`
//      (immediate read at 0x004fdb04).
//  (7) `dt` IS DEAD -- never read, only balanced by `ret 4`.
//  Both draws take the scaled overload with 1.0: the PS2 twin (0x00371a90) keeps the `* 1.0`.
int cLightning::UpdateObject(float /*dt*/)
{
    float scaled = cRandomWrapper::GetRandomWrapper()->GetNonCriticalRandFloat(1.0f) * descriptor.particleSize;
    float flicker = scaled + descriptor.particleSize;

    for (int i = 0; i < descriptor.threadCount; ++i)
        threads[i].Update();

    cParticle **pp = particles;
    for (int n = 2; n != 0; --n, ++pp) {
        cParticle *p = *pp;
        if (p != 0) {
            p->m_f38 = flicker;
            p->m_f3c = flicker;
        }
    }

    if (descriptor.toggleChance != 1.0f) {
        if (cRandomWrapper::GetRandomWrapper()->GetNonCriticalRandFloat(1.0f) < descriptor.toggleChance)
            visible ^= 1;
    }
    gSplashes.Beam(this, descriptor.start, descriptor.end, 0.45f, 0.6f, 1.0f, visible ? 1.0f : 0.0f, true);       // port
    return 0;
}

// 0x004fdcc0. Register the name stored at 0x0054b9a0.
inline cRegisterLightning::cRegisterLightning()
    : cClassRegistration("cLightning")
{
}

cRegisterLightning gRegisterLightning;   // 0x006f99d0
cClassRegistration *pRegisterLightning = &gRegisterLightning;   // 0x0054b974

static inline float LightningAbs(float value)   // [inferred]
{
    int bits = FloatBits(value) & 0x7fffffff;
    return BitsToFloat(bits);
}

// cLightningThread::Update()  (OG 0x004fce60, 0x598; PS2 0x00370f40) -- lay the bolt's points along the straight line from
// start to end, each off by up to half the jitter, then push them sideways by the current curve and a travelling wave
// that dies out at both ends. Last, the bounding sphere.
int cLightningThread::Update()
{
    float halfJitter = init->jitter * 0.5f;
    UpdateBezier(0);

    Vector step = init->end;
    step -= init->start;
    Vector direction = step;
    step *= 1.0f / (float)init->pointCount;
    direction.Normalise();

    // [inferred, known only from the bytes (owner OK 24.12.2026)]: start, last and lastPoint; other combinations give the same bytes. A counter per loop as on PS2.
    const Vector &start = init->start;
    Vector pos = start;
    points[0] = start;
    int last = init->pointCount - 1;
    Vector &lastPoint = points[last];
    lastPoint = init->end;
    cRandomWrapper *random;
    for (int i = 1; i < init->pointCount - 1; i++) {
        pos += step;
        random = cRandomWrapper::GetRandomWrapper();
        points[i].x = pos.x + random->GetNonCriticalRandFloat(init->jitter) - halfJitter;
        random = cRandomWrapper::GetRandomWrapper();
        points[i].y = pos.y + random->GetNonCriticalRandFloat(init->jitter) - halfJitter;
        random = cRandomWrapper::GetRandomWrapper();
        points[i].z = pos.z + random->GetNonCriticalRandFloat(init->jitter) - halfJitter;
    }

    Vector axis;
    axis = Vector(0.0f, 0.0f, 1.0f);
    float dot = axis.Dot(direction);
    if (LightningAbs(dot) > 0.9f)
        axis = Vector(0.0f, 1.0f, 0.0f);
    offsetA.CrossProduct(axis, direction);
    offsetA.Normalise();
    offsetB.CrossProduct(offsetA, direction);
    offsetB.Normalise();
    orientation.SetColumn(0, offsetA);
    orientation.SetColumn(1, direction);
    orientation.SetColumn(2, offsetB);

    Vector offset;
    int angle = 0;
    int angleStep = (128 << 16) / (init->pointCount - 1);
    float wave = phase;
    Vector waveOffset;
    waveOffset.x = init->waveRadius;
    waveOffset.y = 0.0f;
    waveOffset.z = 0.0f;
    for (int n = 0; n < init->pointCount; n++) {
        float scale = (float)Sin(wave) * SineLut(angle >> 16);
        angle += angleStep;
        wave += phaseStep;
        offset.x = (interpolated[n].x + waveOffset.x) * scale;
        offset.y = (interpolated[n].y + waveOffset.y) * scale;
        offset.z = (interpolated[n].z + waveOffset.z) * scale;
        offset *= orientation;
        points[n] += offset;
    }
    phase += phaseSpeed;

    centre = init->end;
    centre -= init->start;
    centre *= 0.5f;
    radius = (centre.GetLength() > init->jitter * 0.5f + init->spread + init->waveRadius ? centre.GetLength() : init->jitter * 0.5f + init->spread + init->waveRadius) + init->particleSize * 2.0f;
    centre += init->start;
    verticesUpdated = 0;
    return 1;
}
