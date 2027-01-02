// Laser.cpp — cQuadRing (ring of 8 quads, laser effect). PS2 twin Laser.cpp / cQuadRing. Backend base.
// Found via tools/worklist.py; body-confirmed vs PS2 0x35c7c0.

#include "Laser.h"
#include "Splashes.h"     // port
#include "FloatToInt.h"   // FloatToInt__Ff, the engine's round-to-nearest (PS2 inlines its +-0.49999)
#include "MathsConstants.h"
#include "TextureUV.h"

// cLaserEffect::cLaserEffect(sInitLaser*)  (OG 0x00478110, 0x15b; PS2 __ct__12cLaserEffectFP10sInitLaser 0x35bd40)
// -- category-9 cObject, then copy the beam out of the init block in the PS2 twin's order: endpoints, wave
// type, colour (channel by channel: the init colour is r,g,b,a, the member cBGRA), ring settings; the axis is
// end - start, normalised; then the waveform init block; finally the per-ring alpha decay
// 255 / (fadeTime * numRings), rounded by FloatToInt (PS2 inlines its +-0.49999), or 0 with no fade time.
cLaserEffect::cLaserEffect(sInitLaser *init)
    : cObject(9, init, 0),
      m_start(init->m_start),
      m_end(init->m_end),
      m_waveType(init->m_waveType),
      m_colour(init->m_colour),
      m_numRings(init->m_numRings),
      m_ringRadius(init->m_ringRadius),
      m_radius(init->m_radius),
      m_twist(init->m_twist)
{
    m_axis = m_end;
    m_axis -= m_start;
    m_axis.Normalise();
    m_waveInit.type = init->m_waveType;
    m_waveInit.f04 = init->m_waveParams[0];
    m_waveInit.f08 = init->m_waveParams[1];
    m_waveInit.f0c = init->m_waveParams[2];
    m_waveInit.f10 = init->m_waveParams[3];
    if (init->m_fadeTime != 0.0f)
        m_decay = FloatToInt(255.0f / (init->m_fadeTime * (float)m_numRings));
    else
        m_decay = 0;
}

// cQuadRing::SetAlpha(unsigned char)  (OG 0x004787b0, 0x28 bytes; PS2 0x0035c7c0) — set the alpha byte on
// all 4 vertex colours (@+0x1f/+0x37/+0x4f/+0x67) of each of the 8 quads (stride 0x70), then the global
// alpha @+0x380. Body-confirmed vs PS2 0x35c7c0. PC walks a byte ptr from +0x37 with relative offsets.
void cQuadRing::SetAlpha(unsigned char a)
{
    for (int i = 0; i < 8; i++) {
        m_quads[i].v[0].colour.a = a;   // +0x1f
        m_quads[i].v[1].colour.a = a;   // +0x37
        m_quads[i].v[2].colour.a = a;   // +0x4f
        m_quads[i].v[3].colour.a = a;   // +0x67
    }
    m_alpha = a;
}

#include "Renderer.h"   // cRenderer spine: gpRenderer @0x00549dfc, GetZOrder 0x004bdf00, device @+0x7c

// cQuadRing::Render()  (OG 0x004787e0, 0x34 bytes, ends 0x00478814 then TWELVE `90`) -- submit all eight
// quads of this ring to the renderer, one batch each.
//
// THE STRIDE AND COUNT CONFIRM THE ELEMENT TYPE with nothing guessed: `mov edi,8` and `add esi,0x70` are
// exactly the 8-quads-at-stride-0x70 layout include/Laser.h already documents, and the same shape
// cQuadRing::SetAlpha above walks. The Z-order position is read from quad+0x10.
//
// **THE NAMED LOCAL IS LOAD-BEARING, and the reason is already recorded in src/geyser/Geyser.cpp**: the OG
// evaluates the renderer helper FIRST and only then RELOADS gpRenderer for the DrawBatch dispatch (two
// separate `mov ecx,[0x00549dfc]`). Written as one nested expression MSVC hoists the device/vtable load
// above the inner call. Same idiom, same fix.
//
// ARGUMENTS PUSH RIGHT-TO-LEFT, so `push eax` / `push esi` / `push 0` / `push 3` is DrawBatch(3, 0, quad,
// zorder) -- and `mov ecx,[ecx+0x7c]` is SCHEDULED BETWEEN those pushes, which is MSVC filling a slot (32p),
// not a source-order statement.
void cQuadRing::Render()
{
    for (int i = 0; i < 8; i++) {
        int v = gpRenderer->GetZOrder(&m_quads[i].v[0].pos);
        gpRenderer->AddSorted(RENDER_TYPE_3, 0, &m_quads[i], v);
    }
}

// The material and texture corners of every laser quad: untextured, whole texture. Type and names [inferred]; the
// start-up code 0x00478830 builds the two corners as temporaries.
struct sLaserTexture {
    int        material;
    cTextureUV uvMin;
    cTextureUV uvMax;

    sLaserTexture(int m, const cTextureUV &tl, const cTextureUV &br) : material(m), uvMin(tl), uvMax(br) {}
};
static sLaserTexture gLaserTexture(-1, cTextureUV(0.0f, 1.0f), cTextureUV(1.0f, 0.0f));   // 0x005726e8

// cVectorRing::Build(const Vector&, const Vector&, float)  (OG 0x004789b0, 0xb8 bytes; PS2 0x0035ca20) --
// eight points round `axis` at `radius` about `centre`: a perpendicular rotated by i/8 of a turn. The PC
// step is this TU's start-up TWOPI times 0.125 (the PS2 folds it to 0.7853982).
void cVectorRing::Build(const Vector &centre, const Vector &axis, float radius)
{
    float step = TWOPI / 8.0f;
    Vector perp;
    PerpendicularVector(perp, axis);
    for (int i = 0; i < 8; i++) {
        m_points[i] = perp;
        RotVectorAroundAnAxis(m_points[i], axis, (float)i * step, 0);
        m_points[i] *= radius;
        m_points[i] += centre;
    }
}

// cQuadRing::Build(const cVectorRing &, const cVectorRing &, const cBGRA &)  (PC 0x00478890, PAL 0x0035c860) -- one quad per step
// round the beam, between the rings at its two ends.
void cQuadRing::Build(const cVectorRing &start, const cVectorRing &end, const cBGRA &colour)
{
    sLaserQuad *quad = m_quads;
    for (int i = 0; i < 8; i++, quad++) {
        int prev = i - 1;
        if (i == 0)
            prev = 7;
        quad->v[0].pos = start.m_points[i];
        quad->v[1].pos = end.m_points[i];
        quad->v[2].pos = start.m_points[prev];
        quad->v[3].pos = end.m_points[prev];
        cBGRA c = colour;
        quad->v[0].colour = c;
        quad->v[1].colour = c;
        quad->v[2].colour = c;
        quad->v[3].colour = c;
        quad->v[0].colour.a = 255;
        quad->v[1].colour.a = 255;
        quad->v[2].colour.a = 255;
        quad->v[3].colour.a = 255;
        quad->m_material = gLaserTexture.material;
        quad->v[0].u = gLaserTexture.uvMin.u;
        quad->v[1].u = gLaserTexture.uvMax.u;
        quad->v[2].u = gLaserTexture.uvMin.u;
        quad->v[3].u = gLaserTexture.uvMax.u;
        quad->v[0].v = gLaserTexture.uvMin.v;
        quad->v[1].v = gLaserTexture.uvMin.v;
        quad->v[2].v = gLaserTexture.uvMax.v;
        quad->v[3].v = gLaserTexture.uvMax.v;
        quad->m_mode = 1;
    }
}

// cLaserEffect::~cLaserEffect()  (OG 0x00478290, 0xb bytes; PS2 0x35c500-family) — restore the vtable and
// tail-chain the cObject base destructor. Single inheritance, one vtable, so the whole body is
// `mov [ecx],&vt` + `jmp cObject::~cObject`. OG bytes `c7 01 a8 2f 53 00 / e9 35 ac 02 00`; that rel32
// decodes to 0x004a2ed0 = cObject::~cObject. VC6 keeps it out-of-line so the ??_G thunk at
// 0x00478270 emits a real masked-reloc CALL.
// 03.12.2026: a REAL destructor on the real cObject base -- the compiler emits the vptr store
// (??_7cLaserEffect = 0x00532fa8) and the tail jump to virtual ~cObject (0x004a2ed0) itself.
cLaserEffect::~cLaserEffect()
{
}

// cLaserEffect::~cLaserEffect() [scalar deleting destructor]  (OG 0x00478270, 0x1e bytes) — MSVC ??_G thunk
// (vtable slot 0): run ~cLaserEffect(), then operator delete(this) iff the deleting flag is set.
void *cLaserEffect::ScalarDeletingDtor(char flags)
{
    this->cLaserEffect::~cLaserEffect();
    if (flags & 1) operator delete(this);
    return this;
}

// cLaserEffect::ShutDownObject()  (OG 0x00478620, 0x29 bytes; slot 7; PS2 0x0035c500) — run the cObject base
// teardown, scalar-delete the sub-object @+0xa8 (vtable slot 0, flag 1) if present, then free the heap buffer
// @+0xc0 (the PC build deletes it unconditionally; op delete tolerates null).
void cLaserEffect::ShutDownObject()
{
    gSplashes.RemoveBeam(this);     // port
    cObject::ShutDownObject();            // cObject::ShutDownObject 0x004a2fe0 (real base teardown)
    // `delete` through the polymorphic cWaveForm = null test + vtable slot 0 (scalar deleting dtor, flag 1).
    delete m_waveForm;
    // cQuadRing has no destructor, so the PS2 `delete[]` is a plain operator delete on PC (no null test).
    delete[] m_rings;
}

// cLaserEffect::InitialiseObject()  (OG 0x004782a0, 0x378 bytes; PS2 0x0035c020, vtable slot 4) -- the first time, build
// the beam: one quad ring per step from start to end, its centre winding round the axis at m_radius, then the
// waveform that drives the alpha. With a trail decay the waveform sweeps over the rings instead.
void cLaserEffect::InitialiseObject()
{
    if (!m_State.flag23) {
        m_rings = new cQuadRing[(size_t)m_numRings];
        Vector beam = m_end;
        beam -= m_start;
        float twist = TWOPI * m_twist / (float)m_numRings;
        Vector side;
        PerpendicularVector(side, m_axis);
        int i;
        float angle;
        for (i = 0, angle = 0.0f; i < m_numRings; i++, angle += twist) {
            float from = (float)i / (float)m_numRings;
            float to = (float)(i + 1) / (float)m_numRings;

            Vector start = beam;
            start *= from;
            start += m_start;
            Vector offset = side;
            RotVectorAroundAnAxis(offset, m_axis, angle, 0);
            offset *= m_radius;
            start += offset;

            Vector end = beam;
            end *= to;
            end += m_start;
            Vector endOffset = side;
            RotVectorAroundAnAxis(endOffset, m_axis, angle + twist, 0);
            endOffset *= m_radius;
            end += endOffset;

            cVectorRing startRing;
            startRing.Build(start, m_axis, m_ringRadius);
            cVectorRing endRing;
            endRing.Build(end, m_axis, m_ringRadius);
            m_rings[i].Build(startRing, endRing, m_colour);
        }
        if (m_decay == 0) {
            m_waveForm = cWaveForm::Factory(m_waveInit);
        } else {
            m_waveInit.f08 = m_waveInit.f04 = (float)m_numRings * 0.5f;
            m_waveForm = cWaveForm::Factory(m_waveInit);
        }
    }
    cObject::InitialiseObject();
    m_time = 0.0f;
}

// cLaserEffect::UpdateObject(float)  (OG 0x00478650, 0x111; PS2 UpdateObject__12cLaserEffectFf
// 0x35c5b0, vtable slot 6) -- body-confirmed. Advance the effect clock (+0xc4) and sample the curve
// at +0xa8 for a ring index. With no trail decay configured (+0xac == 0) every ring in the +0xc0
// array (count +0xb0, stride 900) gets the same clamped 0..255 alpha. Otherwise the sampled index is
// clamped to the ring count and the rings are walked BACKWARDS from it, wrapping at 0, with the alpha
// starting at 255 and decaying by +0xac per ring down to a floor of 15 -- the comet-tail look.
// Shape from PS2 0x35c5b0: FloatToInt (inlined there as +-0.49999), a counted for-loop walking a ring
// pointer (i++, ring++ in the increment), and m_numRings-1 decay steps (while (n-- != 0)).
int cLaserEffect::UpdateObject(float dt)
{
    m_time += dt;
    int idx = FloatToInt(m_waveForm->Evaluate(m_time));
    if (m_decay == 0) {
        if (idx < 0)
            idx = 0;
        else if (idx > 0xff)
            idx = 0xff;
        cQuadRing *ring = m_rings;
        for (int i = 0; i < m_numRings; i++, ring++)
            ring->SetAlpha((unsigned char)idx);
    } else {
        if (idx < 0)
            idx = 0;
        else if (idx > m_numRings - 1)
            idx = m_numRings - 1;
        int alpha = 0xff;
        int n = m_numRings - 1;
        while (n-- != 0) {
            idx--;
            if (idx < 0)
                idx = m_numRings - 1;
            m_rings[idx].SetAlpha((unsigned char)alpha);
            alpha -= m_decay;
            if (alpha < 0xf)
                alpha = 0xf;
        }
    }
    gSplashes.Beam(this, m_start, m_end, (float)m_colour.r / 255.0f, (float)m_colour.g / 255.0f, (float)m_colour.b / 255.0f, m_decay == 0 ? (float)idx / 255.0f : 0.5f, false);     // port
    return 1;
}


// cRegisterLaser::MakeGameObj(int, void*)  (OG 0x00478b60, 0x25 bytes; PS2 MakeGameObj__14cRegisterLaserFiPv)
// -- allocate a cLaserEffect (0xc8) and construct it from the init data; null on alloc fail.
//
// **MOVED HERE 2026-08-01 from src/lighting/Lighting.cpp (renamed to PS2Lighting.cpp at t1258),
// where it was mis-attributed as
// cRegisterLightSpot::MakeGameObj.** The old file's disambiguation note had the size collision (both
// classes are 0xc8) resolved BACKWARDS: it reasoned "the ctor builds a direction vector and calls
// Normalise, therefore cLightSpot", but the cLaserEffect twin does exactly that -- end minus start,
// Normalise -- so the direction-vector ctor IS cLaserEffect's. Bytes were always right (the ctor call is a
// masked reloc); only the MANGLED NAME was wrong.
#include <new>

void *cRegisterLaser::MakeGameObj(int /*version*/, void *initData)
{
    return new cLaserEffect((sInitLaser *)initData);
}

// The file-scope registry object for "cLaserEffect"'s class name "cLaser" (string @0x005478f0) and its
// load-time initializer (OG 0x00478ba0, 0x1a; jmp thunk 0x00478b90) -- the inlined ctor: push the name,
// `mov ecx,<object>`, call cClassRegistration's ctor 0x004bd200, store this class's vtable (0x00532ff8).
// It sits right after MakeGameObj, at the end of this TU's .text. 2026-12-09 Shank-Mods/port1; shape
// matches Shank-Mods/racers2 (reference only).
inline cRegisterLaser::cRegisterLaser()
    : cClassRegistration("cLaser")
{
}

cRegisterLaser gRegisterLaser;   // 0x005726c8
cClassRegistration *pRegisterLaser = &gRegisterLaser;   // 0x005478ec

// cLaserEffect::Render()  (OG 0x00478770, 0x33 bytes) -- draw every ring the effect owns.
//
// SIZE RE-DERIVED: `ret` at 0x004787a2, padding from 0x004787a3 -- exactly 0x33.
//
// THE STRIDE CONFIRMS THE ELEMENT TYPE: the loop advances by 0x384, and include/Laser.h already documents
// cQuadRing as 8 quads at stride 0x70 plus a global alpha byte at +0x380 -- i.e. 0x384. So +0xc0 is a
// cQuadRing array and +0xb0 its count; nothing had to be guessed.
//
// THE COUNT IS RE-READ EVERY ITERATION (`mov eax,[ebx+0b0h]` inside the loop), so it stays in the loop
// condition rather than being hoisted; the ARRAY BASE by contrast is loaded once before the loop, so that
// one IS a local walked by `ring += 0x384`.
void cLaserEffect::Render()
{
    int i = 0;
    cQuadRing *ring = m_rings;
    while (i < m_numRings) {
        ring->Render();
        i++;
        ring++;
    }
}

// PC 0x00478a70, PS2 0x0035cb20 -- a unit vector at right angles to v: take the world axis v leans on least and
// remove the part of it that lies along v.
void PerpendicularVector(Vector &out, const Vector &v)
{
    Vector unit(0.0f, 0.0f, 0.0f);
    float *least = &unit.x;
    float smallest = v.x;
    if (smallest > v.y) {
        smallest = v.y;
        least = &unit.y;
    }
    if (smallest > v.z)
        least = &unit.z;
    *least = 1.0f;
    float invLength = 1.0f / v.GetLengthSquared();
    float scale = (unit.z * v.z + unit.y * v.y + unit.x * v.x) * invLength * invLength;
    Vector along(v.x * scale, v.y * scale, v.z * scale);
    out = unit;
    out.x -= along.x;
    out.y -= along.y;
    out.z -= along.z;
    out.Normalise();
}
