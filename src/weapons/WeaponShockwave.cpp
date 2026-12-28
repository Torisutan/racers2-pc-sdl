// Weapon Shockwave.cpp — cWeaponShockwave. PS2 twin Weapon Shockwave.cpp / cWeaponShockwave. Backend base.

#include "WeaponShockwave.h"
#include "SubFrame.h"
#include "PortableMaths.h"
#include "Maths.h"    // Vector — the per-vertex position handed to the vertex buffer
#include "MathsConstants.h"
#include "MiniFigConstants.h"
// Added 2026-10-20 for cWeaponShockwave::InitialiseObject (0x00489b60): its nine function-local
// statics are String24 and sFileName values (spine value types; the three ctors 0x004a2130 /
// 0x004a2170 / 0x004a2320 live in src/file/FileSupportGeneric.cpp).
#include "String24.h"   // String24 (24 bytes) -- the three SFXName statics + the group name fields
#include "FileName.h"   // sFileName (128 bytes) -- the three .vag path statics
#include "InitSoundEffect.h"  // sInitSoundEffect -- the three 0x118 SFX records (SFXCharge/SFXFire/SFXRumble)
#include "LegoRacer.h"        // cLegoRacer::m_mobile (+0x1e8) -- Render's position chain
#include "GenMobile.h"        // cGeneralMobile : cObject (m_renderObject +0x48)
#include "RenderObject.h"     // cRenderObject::m_position (+0x9c)
#include "Textures.h"          // cMaterial::SetLightColour (RenderDirectly)
#include "Lighting.h"          // sColour
#include "ActiveLights.h"      // cActiveLights (RenderDirectly's SetupLights argument)
#include "PrimitiveBuffer.h"
#include "Random.h"            // cRandomWrapper (the particles' start positions)
#include <math.h>              // sinf / cosf, expanded in place

const float cWeaponShockwave::m_ShockBuildTime = 3.0f;   // 0x00533aac
const float cWeaponShockwave::m_ShockFireTime = 4.0f;    // 0x00533ab0

const int   cWeaponShockwave::m_TotalShocks = 8;         // 0x00533ab4
float cWeaponShockwave::m_NextShockTime = m_ShockFireTime / (m_TotalShocks * 2);   // 0x00575cec

// cWeaponShockwave::cWeaponShockwave(sInitLegoWeapon*)  (OG 0x00489ae0, 0x5c bytes; PS2 0x2e5510) — run the
// cLegoWeapon base ctor, then install the sub-effect field/vtable inits (particles @+0x194, ring @+0x5b4),
// the primary + cObject-sub vtables (@+0, @+0x58), and the shock mode flag (@+0x180 = 2). Body-confirmed vs
// the PS2 twin (PC omits the PS2-only +0xb0 store + empty sub-object loop).
cWeaponShockwave::cWeaponShockwave(sInitLegoWeapon *init)
    : cLegoWeapon(init)
{
    // m_particles / m_ring are built by their inline ctors; both derive from cEffectRenderer (PS2 0x2e5510
    // stores __vt__15cEffectRenderer then the derived vtable). The compiler installs every vptr: the hand
    // stores of vtShockwaveMain / vtShockwaveSub58 are gone (08.12.2026). Byte-identical once the sub-object
    // ctors use mem-initialiser lists (fields then vptr, the OG order).
    m_kind = 2;
}

// cWeaponShockwave::UseWeapon()  (OG 0x0048a260, 0x4a bytes) — set the fire state (@+0x184 = 5); if flag bit 3
// @+8 is set, clear it and set bit 25; mark active (@+0x188 = 1); zero the shock counters (@+0x6a4/6a8/6ac);
// then tail-call the sub-object's @+0x6b0 kick (vtable slot 13).
void cWeaponShockwave::UseWeapon()
{
    state = 5;
    m_State.SetSleepingRender(0);
    f188 = 1;
    m_f6a4 = 0;
    m_f6a8 = 0;
    m_shockCount = 0;
    m_sound[0]->StartSound();
}

// cWeaponShockwave::ShockThemCars()  (OG 0x0048a730, 0x64 bytes) — for every car in the car list (@+0x28,
// count @+0x18 of the manager @0x53e3c0) except our own car (@+0x190), invoke its shock handler (vtable slot 32)
// with our shock data (@+0x180); always bump the shock counter @+0x6ac.
// Byte-identical 07.12.2026 as the PS2 0x2e6600 indexed loop over a cached count (the old "invariant SIB"
// residual was the hand-written pointer walk).
void cWeaponShockwave::ShockThemCars()
{
    int count = gpRaceData->m_numRacers;
    for (int i = 0; i < count; i++) {
        cLegoRacer *car = gpRaceData->m_racers[i];
        if (car != m_target)
            car->HitRacerWithWeapon(m_kind, 0.0f, 0);
    }
    m_shockCount++;
}

// cWeaponShockwave::ShutDownObject()  (OG 0x0048a1e0, 0x74 bytes) — run the cLegoWeapon base teardown, stop
// the 3 active sound handles (@+0x6b8/+0x6b4/+0x6b0) via the sound system, free the texture (@+0x5b0), then
// shut down the two embedded sub-objects (@+0x5b4 and @+0x194, each via its vtable slot 4).
void cWeaponShockwave::ShutDownObject()
{
    cLegoWeapon::ShutDownObject();          // cLegoWeapon::ShutDownObject 0x451be0
    cSoundInterface *ss = cSoundInterface::GetSoundSystem(1);
    ss->SfxRemoveSound(m_sound[2]);
    ss->SfxRemoveSound(m_sound[1]);
    ss->SfxRemoveSound(m_sound[0]);
    gpRenderer->UnloadTexture(m_texture, 1);
    // Both sub-effects are shut down through their VTABLE (`call [reg+0x10]`), so the source called
    // them through a pointer, not on the member object (VC6 binds a call on an object directly).
    cShockwaveRing *ring = &m_ring;
    ring->Shutdown();
    cShockwaveParticles *parts = &m_particles;
    parts->Shutdown();
}

// cWeaponShockwave::ActivateWeapon(cLegoRacer*)  (vtable slot 22; folded with the Stealth copy at 0x0048e020)
void cWeaponShockwave::ActivateWeapon(cLegoRacer *racer)
{
    cLegoWeapon::ActivateWeapon(racer);
}

// cWeaponShockwave::DeactivateWeapon()  (OG 0x0048a2b0, 0x39 bytes, ends 0x0048a2e9 then SEVEN `90`;
// PS2 DeactivateWeapon__16cWeaponShockwaveFv @0x002e5fc0) -- set the @+8 shutdown bit, run the cLegoWeapon
// base deactivate, then stop the particle sub-object @+0x194 through its vtable slot 4.
//
// THE FLAG BLOCK IS THE SAME REDUNDANT CONSTRUCT src/builder/BuilderCommon.cpp:cCarDisplay::DestroyCar
// already byte-matches, and it is written literally for the same reason: the OG emits
// `or al,8` / `test al,8` / `mov [esi+8],eax` / `jnz` / `or eax,0x2000000` / `mov [esi+8],eax` -- the flag is
// written and IMMEDIATELY RE-TESTED, with a second flag set on a branch that can never be taken. The inner
// test keeps its redundant mask (`mov ecx,eax` / `and ecx,8` / `cmp cl,8`), and the set
// `(*f & 0xfffffff7) | 8` folds to a bare `or al,8` because the mask is the exact complement.
//
// `mov ecx,esi` before the base call is the qualified cLegoWeapon::DeactivateWeapon (0x00481500). The final
// dispatch takes `lea ecx,[esi+0x194]` with the vtable read from `[esi+0x194]` itself -- an EMBEDDED
// sub-object, which is exactly the cSubShutdownV view ShutDownObject already uses at this offset.
void cWeaponShockwave::DeactivateWeapon()
{
    m_State.SetSleepingRender(1);
    ((cLegoWeapon *)this)->cLegoWeapon::DeactivateWeapon();          // cLegoWeapon::DeactivateWeapon 0x00481500
    cShockwaveParticles *parts = &m_particles;
    parts->Shutdown();
}

// cShockwaveParticles::Shutdown()  (OG 0x0048b440, 0x50 bytes) — hand every live particle (array @+4, live
// count @+0x3ec) back to gParticleManager and null its slot, then clear the count. The count is re-read each
// iteration (the free call may alias it).
void cShockwaveParticles::Shutdown()
{
    int i = 0;
    if (i < m_numParticles) {
        cParticle **p = m_particles;
        do {
            gParticleManager.FreeParticle(*p);
            *p = 0;
            i++;
            p++;
        } while (i < m_numParticles);
    }
    m_numParticles = 0;
}

// cShockwaveRing::Initialise()  (OG 0x0048a7a0, 0x260 bytes; PS2 0x002e66a0) -- the ring's material, texture and render
// group: 33 columns of three vertices, two bands of triangles between neighbouring columns.
void cShockwaveRing::Initialise()
{
    cMaterialProps material;
    m_counter = 0;
    material.props.m_colour0     = sColour(0.0f, 0.0f, 0.0f, 0.0f);
    material.props.m_colour10    = sColour(0.0f, 0.0f, 0.0f, 0.0f);
    material.props.m_colour20    = sColour(0.0f, 0.0f, 0.0f, 0.0f);
    material.props.m_lightColour = sColour(1.0f, 1.0f, 1.0f, 1.0f);
    material.props.m_unknown40   = 0.0f;
    material.props.m_unknown44   = 0.0f;
    material.props.m_blendMode   = 4;
    m_material = gpRenderer->LoadMaterial(&material, 0);
    m_texture = gpRenderer->LoadTexture("Game Data\\Common\\Effects\\Common\\Textures\\shockwave\\shock0001.tga", 0, -1, 1, 1);

    m_renderGroup = new cRenderGroup;
    m_renderGroup->SetNumVertices(0x63);
    m_renderGroup->SetNumPrimitives(0x80);
    m_renderGroup->SetMaterial(m_material);
    m_renderGroup->SetFlag5(1);
    m_renderGroup->m_textureBlends.Clear();
    m_renderGroup->m_textureBlends.AddBlend(0, m_texture, 0, 3);
    m_renderGroup->SetVertexBuffer(gpRenderer->CreateVertexBuffer(9, 0x63, 1, 1));
    m_renderGroup->SetPrimitiveBuffer(gpRenderer->CreatePrimitiveBuffer(PRIMITIVE_TYPE_0, 0x180));
    FillRingVertexBuffer(m_renderGroup->fc, 1.0f, 1.0f, 0, 0);

    if (m_renderGroup->GetPrimitiveBuffer()->Open(0, 0, 1) == 1) {
        int vertex = 0;
        unsigned short *index = m_renderGroup->GetPrimitiveBuffer()->indexBase;
        for (int segment = 0; segment < 32; segment++) {
            for (int band = 0; band < 2; band++) {
                *index++ = (unsigned short)vertex;
                *index++ = (unsigned short)(vertex + 1);
                *index++ = (unsigned short)(vertex + 3);
                *index++ = (unsigned short)(vertex + 1);
                *index++ = (unsigned short)(vertex + 4);
                *index++ = (unsigned short)(vertex + 3);
                vertex++;
            }
            vertex++;
        }
        m_renderGroup->GetPrimitiveBuffer()->Close(1, 1);
    }
    gpRenderer->FinaliseRenderGroup(*m_renderGroup);
}

// cShockwaveRing::Update()  (OG 0x0048aa00, 0xd bytes) — reset the ring's per-frame counter @+0x10 and report
// still-alive (return 1). PS2 twin Update__14cShockwaveRing (identical).
int cShockwaveRing::Update()
{
    m_counter = 0;
    return 1;
}

// cShockwaveRing::RenderDirectly(void*)  (OG 0x0048aa10, 0x123; PS2 0x002e6990) -- slot 3, called back with
// one queued segment. Clear the queue count, rebuild the ring's vertex buffer for the segment's radius,
// height and phase, tint the ring material by the segment's value (r = g = a, b = 0), then draw the group
// unrotated at the segment's position with neutral lighting.
void cShockwaveRing::RenderDirectly(void *ctx)
{
    sSegment *seg = (sSegment *)ctx;
    cActiveLights lights;
    lights.direction.x = 0.0f;
    lights.direction.y = 0.0f;
    lights.direction.z = 0.0f;
    lights.mask = 0;
    m_counter = 0;
    FillRingVertexBuffer(m_renderGroup->fc, seg->m_radius, seg->m_height, 1, seg->m_phase);
    float c = seg->m_halfColour;
    gpRenderer->GetMaterial(m_material)->SetLightColour(sColour(c, c, 0.0f, c));
    const Vector origin(0.0f, 0.0f, 0.0f);
    if (gSubFrame == 0.0f || seg->m_phase == 0) {
        const Quaternion level(origin, 1.0f);
        gpRenderer->SetWorldMatrix(&level, &seg->m_position);
    } else {
        // port: between two steps. The phase is a 256th of a turn; rings that count up have one above 0.
        const float back = InSubFrame(0.0f, (seg->m_phase > 0 ? 1.0f : -1.0f) * (PI + PI) / 256.0f);
        const float s = (float)Sin(back), c0 = (float)Cos(back);
        Matrix turn;
        turn.SetColumn(0, Vector(c0, 0.0f, -s));
        turn.SetColumn(1, Vector(0.0f, 1.0f, 0.0f));
        turn.SetColumn(2, Vector(s, 0.0f, c0));
        gpRenderer->SetWorldMatrix(&turn, &seg->m_position);
    }
    gpRenderer->SetupLights(&origin, 0.0f, 0, lights);
    gpRenderer->ProcessAndRenderGeometry(*m_renderGroup);
}

// cShockwaveRing::Shutdown()  (OG 0x0048ab40, 0x3e bytes) — delete the ring's render group (@+4), then free
// its texture (@+8) and material (@+0xc) through the renderer.
void cShockwaveRing::Shutdown()
{
    cRenderGroup *rg = m_renderGroup;
    if (rg)
        delete rg;                                  // dtor 0x4a7cc0 + operator delete
    gpRenderer->UnloadTexture(m_texture, 1);
    gpRenderer->UnloadMaterial(m_material);
}

// cWeaponShockwave::GetTotalWeaponEffectTime()  (OG 0x00489b50; PS2 cWeaponShockwave::GetTotalWeaponEffectTime) -- sum of the effect-time
// components (2 static floats). Names from SLES; addresses are relocs (masked).
float cWeaponShockwave::GetTotalWeaponEffectTime()
{
    return m_ShockBuildTime + m_ShockFireTime;
}

// cWeaponShockwave::InitialiseObject()  (OG 0x00489b60, 0x5e4 bytes, 358 instructions;
// PS2 cWeaponShockwave::InitialiseObject() 0x002e55c0 / LR2.MAP:17542 "Weapon Shockwave.cpp".
// The MAP 0x8AC is the PS2 size and is NOT the PC extent -- 0x5e4 is measured from the terminator
// `ret` at 0x0048a143 + 12 NOP pad + the next 16-aligned body at 0x0048a150).
// Sole entry: .rdata vtable vtShockwaveMain 0x00533b08 slot 4.
//
// De-rawed 09.12.2026. The 0x118 SFX "groups" are sInitSoundEffect records (InitSoundEffect.h: the
// slot-13 SfxAddSound argument, PS2 SfxAddSound__18cPS2SoundInterfaceFP16sInitSoundEffectPvUi), the
// three handles are cSoundEffect* from slot 17 SfxGetSound(owner, name) -- the OG pushes the name
// first, then `this` -- and the per-handle quartet is cSoundEffect slots 6/7/2/14 (SetVol, SetPitch,
// SetFlags, StopSound). The TU-local cShockSFXGroup / cShockSoundSystem / cShockSound views are gone.
//
// SHAPE (measured; evidence packet sections 4/5/6/10):
//  (1) `sub esp,18h / push ebp / mov ebp,ecx` -- this in EBP, NO frame pointer; the one 24-byte
//      local is the String24("Empty") temp, reused by all three record ctors.
//  (2) The entry guard jumps PAST the three pushes and lands PAST the three pops -- ONE if-block.
//  (3) Nine function-local statics; MSVC 6 packs their one-time flags as bits (PS2: nine `init$` rows).
//  (4) The ring's Initialise is dispatched through its vtable (slot 0), so it is called through a
//      pointer (VC6 binds a call on a member object directly) -- as ShutDownObject does.
void cWeaponShockwave::InitialiseObject()
{
    if (!m_State.flag23) {
        cShockwaveRing *ring = &m_ring;
        ring->Initialise();

        m_texture = gpRenderer->LoadTexture(
            "game data\\arctic\\textures\\snowflakes\\snowflake2.tga", 0, -1, 1, 1);
        m_particles.SetTexture(m_texture);

        cSoundInterface *sound = cSoundInterface::GetSoundSystem(1);

        static String24 SFXName1("SWCharge");
        static String24 SFXName2("SWFire");
        static String24 SFXName3("SWRumble");
        static sFileName SFXFile1("Game Data\\sounds\\weapons\\swcharge.vag");
        static sFileName SFXFile2("Game Data\\sounds\\weapons\\swfire.vag");
        static sFileName SFXFile3("Game Data\\sounds\\weapons\\swrumble.vag");
        static sInitSoundEffect SFXCharge(SFXName1, SFXFile1, m_objName, 1);
        static sInitSoundEffect SFXFire(SFXName2, SFXFile2, m_objName, 1);
        static sInitSoundEffect SFXRumble(SFXName3, SFXFile3, m_objName, 1);

        sound->SfxAddSound(&SFXCharge, this, 0);
        sound->SfxAddSound(&SFXFire, this, 0);
        sound->SfxAddSound(&SFXRumble, this, 0);
        m_sound[0] = sound->SfxGetSound(this, &SFXName1);
        m_sound[1] = sound->SfxGetSound(this, &SFXName2);
        m_sound[2] = sound->SfxGetSound(this, &SFXName3);

        m_sound[0]->SetVol(1.0f, 1.0f);
        m_sound[0]->SetPitch(1.0f);
        m_sound[0]->SetFlags(0x140);
        m_sound[0]->StopSound();
        m_sound[1]->SetVol(1.0f, 1.0f);
        m_sound[1]->SetPitch(1.0f);
        m_sound[1]->SetFlags(0x140);
        m_sound[1]->StopSound();
        m_sound[2]->SetVol(1.0f, 1.0f);
        m_sound[2]->SetPitch(1.0f);
        m_sound[2]->SetFlags(0x140);
        m_sound[2]->StopSound();
    }

    cLegoWeapon::InitialiseObject();

    m_State.SetSleepingRender(1);
    m_State.SetSleepingUpdate(1);
    m_shockCount = 0;
}

// ---------------------------------------------------------------------------------------------------
// The global sine lookup table. NEW TO THIS TREE — nothing in include/ or src/ referenced these three
// addresses before. InitSineTable is __cdecl (the call site pushes both args and does `add esp,8`).
// InitSineTable(float*, int) 0x004a5e10 is declared in Maths.h (its definition is in src/maths/Maths.cpp).

// The lazy-init guard is emitted INLINE at every use, so it is written as an inline function here. It
// will reappear verbatim in any other trig-using function and is worth recognising on sight.
// SineLut (the lazy Lut lookup) is the header inline in Maths.h.

// The ring's vertex buffer is the real cVertexBuffer (VertexBuffer.h): Open/Close (1/2), SetDirectAccess (7),
// SetVertex/SetNextVertex (19/20), SetVector(const Vector&) (30), SetTextureCoord(int, const cTextureUV&) (36).
// (The TU-local same-name view was retired 2026-12-11.)
#include "VertexBuffer.h"

// cShockwaveRing::FillRingVertexBuffer(vb, radius, height, mode, phase)  (OG 0x0048ab80, 0x175;
// PS2 0x2e6af0) — fill the shockwave ring's geometry: 0x21 segments around the ring, 3 vertices each.
//
// SIZE 0x175 CONFIRMED: `ret 0x14` at 0x0048acf2, eleven `90` bytes, next function at 0x0048ad00.
// **`ret 0x14` IS the argument count** — 20 bytes = five dwords, with `this` in ECX.
//
// DEAD `this`, NOT A STATIC. The call site at 0x0048a97c does `mov ecx,esi` immediately before the
// CALL, so `this` really is passed; the body simply never reads it. Declared as a normal member.
//
// FRAME 0x18 = SIX FLOATS, fully accounted for: step, uv.u, uv.v, pos.x, pos.y, pos.z (low to high).
// The running vertical position `y` did NOT get a frame slot — VC6 parked it in the (now dead) arg5
// stack slot at orig+0x14, because `phase` had already been copied into EBX.
//
// `height` IS ASSIGNED THROUGH: the opening `fst [esp+0x30]` writes height*0.5f back into arg3's OWN
// slot, so the parameter is reused as the local. Written as a plain assignment to the parameter.
//
// `fadd st0,st0` IS A DOUBLING — `height + height`, never `height * 2.0f` (the 14c/14l lever).
//
// THE SECOND LAZY-INIT BLOCK IS UNREACHABLE AND IS WRITTEN OUT ANYWAY. Both guard tests compile to
// `test eax,eax` against the SAME register: if the first test found the guard clear, the first block
// sets EAX to 1, so the second test can never fire. VC6 emitted it because the source has the inline
// guard twice. Note the two blocks differ in codegen — the first stores the guard from EAX
// (`mov eax,1; mov [guard],eax`), the second as an immediate (`mov [guard],1`).
//
// `radius` is re-read from its parameter slot at both use sites rather than cached (Rule 6: the
// per-site choice is the OG's, not a family default).
void cShockwaveRing::FillRingVertexBuffer(cVertexBuffer *vb, float radius, float height, int mode, int phase)
{
    Vector pos;
    cTextureUV uv;

    height = height * 0.5f;
    float step = -((height + height) * 0.5f);
    phase = phase & 0xff;

    vb->SetDirectAccess(mode);
    if (vb->Open(0, 0, 1, 0) == 1) {
        vb->SetVertex(0);
        uv.u = 0.0f;
        int i = 0x21;
        do {
            pos.x = SineLut(phase) * radius;
            int ci = phase + 0x40;
            if (ci > 0xff)
                ci = ci - 0x100;
            pos.z = SineLut(ci) * radius;
            uv.v = 0.0f;
            int j = 3;
            float y = height;
            do {
                pos.y = y;
                vb->SetVector(pos);
                vb->SetTextureCoord(0, uv);
                vb->SetNextVertex();
                y = y + step;
                uv.v = uv.v + 0.5f;
            } while (--j);
            uv.u = uv.u + 0.25f;
            phase = (phase + 8) & 0xff;
        } while (--i);
        vb->Close(1);
    }
    vb->SetDirectAccess(0);
}

// cWeaponShockwave::Render()  (OG 0x0048a650, 0xdf = 65 insns; PS2 Render__16cWeaponShockwaveFv 0x2e64d0).
// De-rawed 09.12.2026: the three callees are PS2-named -- CalculateRingColour(float) 0x0048ada0 (ret 4,
// result in st(0)), cShockwaveRing::Render(float,float,float,int,const Vector&) 0x0048ad00 (ret 0x14) and
// cShockwaveParticles::Render(Vector&) 0x0048b2e0. The six pushes the old 3+3-arg views split are 1 + 5:
// &top, m_ringPhase[i], [radius -> CalculateRingColour], colour, height, m_ringRadius[i].
// The source position is the racer's vehicle render object: m_target->m_mobile->m_renderObject->m_position
// (+0x190 -> +0x1e8 -> +0x48 -> +0x9c).
//  - Both guards exit through `pop edi / add esp,32 / ret` (ebx/ebp/esi shrink-wrapped into the body).
//  - The pool constants are the shared .rdata floats (PoolConstants.h), read separately each time.
void cWeaponShockwave::Render()
{
    if (state != 5)
        return;
    if (f188 == 1)
        return;

    Vector position = m_target->m_mobile->m_renderObject->m_position;
    Vector top = position;
    top.y += 1.0f;

    for (int i = 0; i < 6; i++) {
        // port: between two steps; UpdateObject has made the step for the next time larger by 1%
        const float radius = m_ringRadius[i] > 5.0f ? InSubFrame(m_ringRadius[i], -m_f6a0 / 1.01f) : m_ringRadius[i];
        float height = radius / 80.0f;
        height *= 0.5f;
        height += 0.5f;
        height *= 30.0f;
        m_ring.Render(radius, height, CalculateRingColour(radius), m_ringPhase[i], top);
    }

    m_particles.Render(position);
}

// cShockwaveParticles::Render(Vector&)  (OG 0x0048b2e0, 0x44 bytes; PS2 Render__19cShockwaveParticlesFR6Vector
// @0x002e7610) -- keep the position it is handed, look up its Z order and queue the particle set as one batch.
void cShockwaveParticles::Render(Vector &pos)
{
    m_position = pos;
    int z = gpRenderer->GetZOrder(&m_position);
    gpRenderer->AddSorted(RENDER_TYPE_4, 0, this, z);
}

// cWeaponShockwave::CalculateRingColour(float)  (OG 0x0048ada0, 0x77 bytes; PS2 0x002e6e10) -- the ring's
// brightness for its radius: black outside 5..80, full at 20, linear on both sides.
float cWeaponShockwave::CalculateRingColour(float radius)
{
    if (radius > 80.0f)
        return 0.0f;
    if (radius < 5.0f)
        return 0.0f;
    if (radius > 20.0f)
        return 1.0f - (radius - 20.0f) / 60.0f;
    return 1.0f - (20.0f - radius) / 15.0f;
}

// cShockwaveRing::Render(float,float,float,int,const Vector&)  (OG 0x0048ad00, 0x93; PS2 0x002e6d40) -- queue
// one ring of this frame; a black ring is not drawn.
void cShockwaveRing::Render(float radius, float height, float colour, int phase, const Vector &pos)
{
    float halfColour = colour * 0.5f;
    sSegment *seg = &m_segments[m_counter];
    if (halfColour != 0.0f && m_counter < 6) {
        seg->m_radius = radius;
        seg->m_halfColour = halfColour;
        seg->m_phase = phase;
        seg->m_position = pos;
        seg->m_height = height;
        int z = gpRenderer->GetZOrder(&pos);
        gpRenderer->AddSorted(RENDER_TYPE_4, seg, this, z);
        m_counter++;
    }
}

// cShockwaveParticles::RenderDirectly(void*)  (OG 0x0048b330, 0x110; PS2 0x002e7680) -- carry the particles
// along with the weapon, then draw them.
void cShockwaveParticles::RenderDirectly(void * /*ctx*/)
{
    Vector move = m_position;
    Vector &lastMove = m_lastMove;
    move.x -= lastMove.x;
    move.y -= lastMove.y;
    move.z -= lastMove.z;
    cParticle **p = m_particles;
    if (m_numParticles > 0) {
        gpRenderer->SetRenderPipeline(RENDER_PIPELINE_BEGIN_PARTICLES);
        gpRenderer->SetupParticleRendering(m_texture, (*p)->m_mode, ((*p)->m_f38), ((*p)->m_size));
        for (int i = 0; i < m_numParticles; i++, p++) {
            (*p)->m_pos += move;
            gParticleManager.MoveOldPlace(*p, move);     // port
            gpRenderer->RenderParticle(**p);
        }
        gpRenderer->SetRenderPipeline(RENDER_PIPELINE_END_PARTICLES);
    }
    lastMove = m_position;      // port: retail keeps `move`, right only for the first two pictures of a step
}

// [inferred] A draw of 0 up to `scale` from the second stream, through cRandqfloat::rand: Initialise 0x0048ae20 works the
// limit out between fetching the wrapper and the call. The parentheses round the result to float once more, as retail does.
static inline float NonCriticalRand(cRandomWrapper *random, float scale)
{
    return (random->a1.rand() * scale);
}

// [inferred] The particle's place in the cloud, before the cloud's rotation: the per-effect words +0x4c..+0x54.
static inline Vector CloudOffset(const cParticle *p) { return Vector(p->m_f4c, p->m_fade, p->m_f54); }
static inline void SetCloudOffset(cParticle *p, const Vector &offset)
{
    p->m_f4c = offset.x;
    p->m_fade = offset.y;
    p->m_f54 = offset.z;
}

// cShockwaveParticles::Initialise(float,float)  (OG 0x0048ae20, 0x298; PS2 0x002e6ed0) -- a cloud of 250 particles on
// random spots 10 to 15 units out, each with the speed that brings it to 3 units in the given time.
void cShockwaveParticles::Initialise(float buildTime, float totalTime)
{
    cTextureRect tex(m_texture, cTextureUV(0.0f, 1.0f), cTextureUV(1.0f, 0.0f));
    Shutdown();
    m_numParticles = 0;
    m_position = Vector(0.0f, 0.0f, 0.0f);
    m_lastMove = Vector(0.0f, 0.0f, 0.0f);      // port
    m_angles = Vector(0.0f, 0.01f, 0.0f);
    m_spin = 0.005f;
    Vector offset, inner;
    for (int i = 0; i < 250; i++) {
        cParticle *p = gParticleManager.GetParticle();
        if (p == 0)
            return;
        float theta = NonCriticalRand(gRandom(), PI + PI);
        float phi = NonCriticalRand(gRandom(), PI + PI);
        float radius = NonCriticalRand(gRandom(), 5.0f) + 10.0f;
        offset.x = radius * (float)Sin(phi) * (float)Sin(theta);
        offset.y = radius * -(float)Cos(phi);
        offset.z = radius * (float)Sin(phi) * (float)Cos(theta);
        SetCloudOffset(p, offset);
        p->SetTint(0xffff8000u);
        p->SetSize(0.25f, 0.25f);
        p->m_mode = (eTransparencyType)4;
        p->m_tex = tex;
        inner = offset;
        inner.Normalise();
        inner *= 3.0f;
        offset -= inner;
        offset *= 1.0f / (totalTime / buildTime);
        p->m_vel = offset;
        m_particles[m_numParticles] = p;
        m_numParticles++;
    }
}

// cParticle::SetTint(cBGRA)  (OG 0x0048b0c0, 0xa bytes; no PS2 twin, no MAP name: [inferred]) -- store the
// particle's byte colour @+0x1c.
void cParticle::SetTint(cBGRA tint)
{
    m_tint = tint;
}

// cShockwaveParticles::Update(float,float)  (OG 0x0048b0d0, 0x209; PS2 0x002e72a0) -- fade the cloud in over the first
// quarter and out over the last tenth, turn it faster and faster, and draw every particle inwards.
// left is [inferred, known only from the bytes (owner OK 24.12.2026)]; fade is its own variable on PS2, too, and each loop has its own counter.
int cShockwaveParticles::Update(float time, float totalTime)
{
    if (m_numParticles > 0) {
        cBGRA colours[4] = { 0xffff3000u, 0xffff4000u, 0xffff5000u, 0xffff6000u };
        float fadeIn = totalTime * 0.25f;
        float fadeOut = totalTime * 0.9f;
        float fade;
        if (time < fadeIn)
            fade = time / fadeIn;
        else if (time < fadeOut)
            fade = 1.0f;
        else {
            float left = totalTime - time;
            fade = left / (totalTime - fadeOut);
        }
        for (int i = 0; i < 4; i++)
            colours[i] *= fade;

        m_angles.y += m_spin;
        m_spin += 0.0025f;
        Matrix rotation;
        rotation.RotAnglesToMatrix(m_angles);
        Vector xAxis, zAxis;
        rotation.GetColumn(0, xAxis);
        rotation.GetColumn(2, zAxis);
        Vector back(0.0f, 0.0f, 0.0f);
        back -= m_lastMove;
        cParticle **slot = m_particles;
        for (int n = 0; n < m_numParticles; n++, slot++) {
            cParticle *p = *slot;
            Vector offset = CloudOffset(p);
            gParticleManager.MoveOldPlace(p, back);     // port: the cloud turns round 0, Render carries it to the weapon
            offset -= p->m_vel;
            SetCloudOffset(p, offset);
            p->m_pos.x = offset.Dot(xAxis);
            p->m_pos.y = offset.y;
            p->m_pos.z = offset.Dot(zAxis);
            (*slot)->m_tint = colours[n & 3];
        }
        m_lastMove = Vector(0.0f, 0.0f, 0.0f);
    }
    return 1;
}

#include "GameControl.h"      // gTheGameManager
#include "EffectsManager.h"   // cEffectsManager::camShaker / explosion
#include "CameraShaker.h"     // cEffectCameraShaker::StartGlobalShake
#include "Explosion.h"        // cExplosionManager

// cWeaponShockwave::UpdateObject(float)  (OG 0x0048a2f0, 0x359; PS2 0x002e6060, slot 6) -- once fired: lay the rings out
// round the racer (1), draw them in faster and faster while the particles gather (2), then blow, and shock the other cars
// again and again until the fire time is over (3).
int cWeaponShockwave::UpdateObject(float dt)
{
    int active = cLegoWeapon::UpdateObject(dt);
    if (state >= 5) {
    Vector place = m_target->m_mobile->m_renderObject->m_position;
    int i;
    switch (f188) {
    case 3:
        for (i = 0; i < 6; i++) {
            m_ringPhase[i] += (i & 1) ? 1 : -1;
            if (m_ringRadius[i] > 5.0f)
                m_ringRadius[i] -= m_f6a0;
        }
        m_f6a0 *= 1.01f;
        if (m_shockCount < m_TotalShocks) {
            m_f6a8 += dt;
            if (m_f6a8 >= m_NextShockTime) {
                ShockThemCars();
                if (m_shockCount == 2)          // port: once, retail starts it anew in every step until the next shock
                    m_sound[2]->StartSound();
                m_f6a8 -= m_NextShockTime;
            }
        }
        m_f6a4 += dt;
        if (m_f6a4 >= m_ShockFireTime)
            DeactivateWeapon();
        break;
    case 2:
        m_f6a4 += dt;
        for (i = 0; i < 6; i++) {
            m_ringPhase[i] += (i & 1) ? 1 : -1;
            if (m_f6a4 < m_ShockBuildTime * 0.7f) {
                m_ringRadius[i] -= m_f6a0;
                if (m_ringRadius[i] < 5.0f)
                    m_ringRadius[i] += 60.0f;
            } else if (m_ringRadius[i] > 5.0f) {
                m_ringRadius[i] -= m_f6a0;
            }
        }
        m_f6a0 *= 1.01f;
        m_particles.Update(m_f6a4, m_ShockBuildTime);
        if (m_f6a4 >= m_ShockBuildTime) {
            f188 = 3;
            m_f6a4 = 0.0f;
            gTheGameManager.m_effectsMgr->camShaker->StartGlobalShake(m_ShockFireTime, 10.0f, 0);
            const Vector *axis = &m_target->m_mobile->m_renderObject->m_position;
            gTheGameManager.m_effectsMgr->explosion->InitiateBlastRing(Vector(0.0f, 1.0f, 0.0f), 2.5f, 15.0f, 3.0f, 0.01f,
                cBGRA(0xffffff00), cBGRA(0xffff4000), axis);
            gTheGameManager.m_effectsMgr->explosion->InitiateScreenFlash(cBGRA(0xffffff00), &place, 2.0f, 500.0f);
            m_particles.Shutdown();
            m_sound[1]->StartSound();
        }
        break;
    case 1:
        for (i = 0; i < 6; i++) {
            m_ringRadius[i] = (float)i * 10.0f + 80.0f;
            m_ringPhase[i] = 0;
        }
        m_f6a0 = 0.75f;
        m_particles.Initialise(dt, m_ShockBuildTime);
        m_particles.Update(0.0f, m_ShockBuildTime);
        f188 = 2;
        break;
    }
    return 1;
    }
    return active;
}
