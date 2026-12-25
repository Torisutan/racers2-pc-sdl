// Dust Puffs.cpp — cEffectDustPuffs. PS2 twin Dust Puffs.cpp / cEffectDustPuffs. Backend base.

#include "DustPuffs.h"
#include "MathsConstants.h"

// The dust smoke texture. This file used to pass
// "game_data/common/textures/Smoke", which occurs 0 times in the whole image; the OG pushes 0x005473dc at
// 0x00470783 and so opens Smoke\smoke001.tga. Repo-local name, like every pooled literal here.

// The three Fatal() arguments of Initialise() are pooled literals too. Our format string and our __FILE__ literal were BOTH wrong: the
// single-backslash spelling drops every backslash under MSVC 6.0 (C4129), so the file used to pass
// "C:DevLego Racers 2Game CodeEffectsDust Puffs.cpp", which occurs 0 times in the whole image, while
// the image holds "C:\Dev\Lego Racers 2\Game Code\Effects\Dust Puffs.cpp" exactly once at 0x00547434.

// OG 0x00470710; PS2 __ct__16cEffectDustPuffsFv 0x002ffef0.
// The two ring cursors and unloaded texture are member initializers.
cEffectDustPuffs::cEffectDustPuffs() : field804(0), field808(0), tex(-1)
{
}

// cEffectDustPuffs::Render()  (OG 0x004709e0, vtable slot 2; PS2 cEffectDustPuffs::Render) -- unconditionally
// dispatch the dust batch through the renderer's context (cRenderer+0x7c) vtable slot 0 (no live-count guard,
// unlike CarSmoke/Sparkles).
void cEffectDustPuffs::Render()
{
    gpRenderer->AddSorted(RENDER_TYPE_4, 0, this, 0);
}

// cEffectDustPuffs::RenderDirectly(void*)  (OG 0x00470a00, 0xc9 bytes; PS2
// RenderDirectly__16cEffectDustPuffsFPv 0x00300400, vtable slot 3) -- draw the dust RING BUFFER. The live
// span runs from field804 to field808, clamped to the 512-slot capacity; slots are indexed `n & 0x1ff`.
// Open the batch (mode 5), SCAN forward for the first valid particle and bind the batch from ITS
// parameters, then draw every valid particle in the span -- restarting from field804, NOT from where the
// scan stopped (unlike cExplosionSmokingDebris::RenderDirectly, which shares one induction). Close (mode 6).
// The counters are compared UNSIGNED in the OG (`jc`/`jnc`), so the locals are unsigned; the two fld/fstp
// pairs are float BY-VALUE args to BeginBatch, not arithmetic.
void cEffectDustPuffs::RenderDirectly(void * /*ctx*/)
{
    gpRenderer->SetRenderPipeline(RENDER_PIPELINE_BEGIN_PARTICLES);

    unsigned int end;
    unsigned int i = field804;
    if (field808 - i < 512)
        end = field808;
    else
        end = i + 512;

    for (; i < end; i++) {
        cParticle *p = particles[i & 0x1ff];
        if (ParticleIsValid(p)) {
            // Named FLOAT locals, not inline `*(float*)` reads: a memory-to-memory float copy compiles to
            // an integer `mov`, where a named float local routes it through the FPU and emits the OG's
            // `fld`/`fstp` pair (the float-local lever).
            float b = p->m_size;
            float a = p->m_f38;
            gpRenderer->SetupParticleRendering(p->m_tex.m_handle, (eTransparencyType)p->m_mode, a, b);
            break;
        }
    }

    for (unsigned int j = field804; j < end; j++) {
        cParticle *q = particles[j & 0x1ff];
        if (ParticleIsValid(q))
            gpRenderer->RenderParticle(*q);
    }

    gpRenderer->SetRenderPipeline(RENDER_PIPELINE_END_PARTICLES);
}

// cEffectDustPuffs::IsInitialised()  (OG 0x004707b0; PS2 cEffectDustPuffs::IsInitialised const) -- the effect is
// initialised once its texture handle has been loaded (tex != -1).
int cEffectDustPuffs::IsInitialised()
{
    return tex != -1;
}

// cEffectDustPuffs::Shutdown()  (OG 0x00470810, vtable slot 4; PS2 cEffectDustPuffs::Shutdown) -- free every live
// dust particle, unhook from the particle manager, unload the texture, and mark uninitialised.
void cEffectDustPuffs::Shutdown()
{
    FreeAllParticles();
    gParticleManager.UnregisterRenderer((cEffectRenderer *)this);
    gpRenderer->UnloadTexture(tex, 1);
    tex = -1;
}

// cEffectDustPuffs::ParticleIsValid(cParticle*)  (OG 0x00470ba0; PS2 const) -- a slot holds a live particle iff
// its pointer is non-null. `this` is unused (dead-this: the arg is read straight off the stack).
//
// THE PARAMETER IS `cParticle*`, NOT `void*` -- but note the BASIS: pointer-vs-pointer is NOT observable in
// the machine code. The body is `mov ecx,[esp+4]; xor eax,eax; test ecx,ecx; setne al; ret 4` -- it never
// dereferences p, and even if it did, every pointer type loads identically. So this rests on the ORACLE and
// on internal consistency, not on the bytes: LR2.MAP gives ParticleIsValid(cParticle*), UpdateParticle(cParticle*)
// on this same class, and FreeParticle(cParticle*) on the manager -- which is handed particles[index] directly.
// Typing the array `cParticle*` (see DustPuffs.h) is what the three signatures jointly assert; the previous
// `void*` array forced the `(cParticle *)` cast in FreeParticle below, which is now gone.
int cEffectDustPuffs::ParticleIsValid(cParticle *p) const
{
    return p != 0;
}

// cEffectDustPuffs::FreeParticle(unsigned)  (OG 0x00470bb0; PS2 cEffectDustPuffs::FreeParticle) -- if the slot
// holds a live particle, return it to the manager, clear the slot, bump the freed counter and report 1; else 0.
int cEffectDustPuffs::FreeParticle(unsigned int index)
{
    if (!ParticleIsValid(particles[index]))
        return 0;
    gParticleManager.FreeParticle(particles[index]);
    particles[index] = 0;
    field804++;
    return 1;
}

// cEffectDustPuffs::FreeAllParticles()  (OG 0x004707c0; PS2 cEffectDustPuffs::FreeAllParticles) -- walk all 512
// slots freeing any live particle and clearing the slot, then reset both counters. field804 is the walk index
// (kept in a register but written back each iteration so the callees see it via `this`).
void cEffectDustPuffs::FreeAllParticles()
{
    unsigned int i = 0;
    cParticle **p = particles;
    do {
        field804 = i;
        if (ParticleIsValid(*p))
            FreeParticle(i);
        *p = 0;
        i++;
        p++;
    } while (i < 512);
    field804 = 0;
    field808 = 0;
}

// cEffectDustPuffs::Initialise()  (OG 0x00470740, 0x6d bytes; vtable slot 0; PS2 0x002fff20) — zero all 512
// particle slots (rep stosd), assert it isn't already initialised, load the dust smoke texture into the handle
// (@+0x80c), reset the two counters (@+0x804/+0x808), and register as a particle renderer.
void cEffectDustPuffs::Initialise()
{
    for (int i = 0; i < 512; i++)
        particles[i] = 0;
    if (IsInitialised())
        Fatal("Line : %d\nFile : \"%s\"\nERROR : \"%s\"\n\n", 0x2f, "C:\\Dev\\Lego Racers 2\\Game Code\\Effects\\Dust Puffs.cpp", "Object Already Initialised");
    tex = gpRenderer->LoadTexture("game data\\common\\textures\\Smoke\\smoke001.tga", 0, -1, 1, 1);
    field804 = 0;
    field808 = 0;
    gParticleManager.RegisterRenderer((cEffectRenderer *)this);
}

// PC 0x00470850, PAL 0x00300120. Age the live part of the ring; a finished puff gives its particle back.
int cEffectDustPuffs::Update()
{
    unsigned int end;
    unsigned int i = field804;
    if (field808 - i < 512)
        end = field808;
    else
        end = i + 512;

    for (; i < end; i++) {
        unsigned int index = i & 0x1ff;
        cParticle *p = particles[index];
        if (!UpdateParticle(p))
            FreeParticle(index);
    }
    return 1;
}

static const int DustFadeInFrames = 5;     // [inferred] names
static const int DustFadeOutFrames = 10;

// PC 0x004708c0, PAL 0x003001d0. Five frames up to full colour, ten down to nothing.
int cEffectDustPuffs::UpdateParticle(cParticle *p)
{
    if (!ParticleIsValid(p))
        return 0;

    static const float FadeInRate = 1.0f / (float)DustFadeInFrames;     // 0x00571c98 [inferred] names
    static const float FadeOutRate = 1.0f / (float)DustFadeOutFrames;   // 0x00571c90

    int age = p->m_age;
    if (age >= DustFadeInFrames + DustFadeOutFrames)
        return 0;

    float brightness;
    if (age < DustFadeInFrames)
        brightness = (float)age * FadeInRate;
    else
        brightness = 1.0f - (float)(age - DustFadeInFrames) * FadeOutRate;

    cBGRA colour = p->m_colour;
    colour *= brightness;
    p->m_tint = colour;
    p->m_age++;
    return 1;
}

// PC 0x00470c00, PAL 0x00300760. The oldest puff loses its slot when the ring is full.
cParticle *cEffectDustPuffs::GetFreeParticle()
{
    cParticle *p = gParticleManager.GetParticle();
    if (p == 0)
        return 0;

    if (field808 >= 0xffffffff)
        FreeAllParticles();

    unsigned int index = field808++ & 0x1ff;
    if (ParticleIsValid(particles[index]))
        FreeParticle(index);
    particles[index] = p;
    return p;
}

// cEffectDustPuffs::MakeDustParticle(const Vector&,const cBGRA&,float,float)  (OG 0x00470ad0, 0xce bytes; PS2
// 0x00300540). Spawn one dust puff: skipped below detail level 4 (renderer+0x4d0); a null particle from the
// global pool aborts. The new particle takes the colour (+0x0c and +0x1c), the position (+0x10), the 0.25f
// size (+0x34), the scale in both +0x38/+0x3c, mode 2, a cleared +0x4c, and the dust texture quad (+0x20).
// The alpha argument is not read (PS2 leaves $f13 unused).
void cEffectDustPuffs::MakeDustParticle(const Vector &pos, const cBGRA &colour, float scale, float /*alpha*/)
{
    if (gpRenderer->m_detailLevel > 3) {
        cParticle *p = GetFreeParticle();
        if (p != 0) {
            p->m_tint = colour;
            p->SetColour(colour);
            p->SetSize(scale, scale);
            p->m_size = 0.25f;
            p->m_pos = pos;
            p->m_f4c = 0.0f;
            p->m_mode = (eTransparencyType)2;
            p->m_tex = cTextureRect(tex, cTextureUV(0.0f, 0.0f), cTextureUV(1.0f, 1.0f));
        }
    }
}
