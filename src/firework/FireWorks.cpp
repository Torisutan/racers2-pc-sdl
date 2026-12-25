// FireWorks.cpp -- cFireWorkManager, the firework-effect subsystem (LR2, PC). PS2 oracle: FireWorks.cpp.
// The manager owns 4 cFireWork instances (0x470 bytes each) as a pointer array @+0x00..+0x0c, with a
// running flag @+0x10, and drives their lifecycle by iterating and calling the matching virtual on each.
// Identified via the firework sound/name strings ("Game Data\sounds\Firework\launch01.vag" etc.) that
// cFireWork::Initialise (vtable[0] @0x474350) registers. cFireWork here is a placeholder for the vtable
// slot layout only (its own methods live elsewhere in this .obj). Backend base.

#include "FireWorks.h"  // cFireWorkManager (promoted 10.12.2026 so EffectsManager/GameControl reach it)
#include "PortableMaths.h"
#include "Maths.h"      // Vector -- SetNextTrailParticle takes the spawn position BY VALUE (3 pushed dwords)
#include "Overlay.h"    // cBGRA -- the trail colour is built BYTE-WISE in a 4-byte local, then stored as one dword
#include "Random.h"
#include "DustPuffs.h"
#include "EffectsManager.h"
#include "Explosion.h"
#include "GameControl.h"      // gTheGameManager
#include "Renderer.h"   // cRenderer (device @+0x7c) + the renderer singleton gpRenderer @0x00549dfc
#include "SoundEffect.h"     // cSoundEffect (handles from SfxGetSound)
#include "SoundInterface.h"   // cSoundInterface::GetSoundSystem(int) @0x004af2f0 + StopSound (slot 15) -- Shutdown
#include "Particles.h"        // cParticleManager + gParticleManager @0x0067a318; FreeParticle @0x004bd590
#include "MathsConstants.h"


// (cRandomWrapper -- the trail colour draws from the SECOND SHORT stream (b1 @+0x34).)
// Every trail particle's +0x4c slot is stamped with cMobilePhysics::DeltaTime.
#include "MobilePhysics.h"

// **VIRTUAL ORDER CORRECTED 2026-08-26 (tick 38j) FROM THE PS2 TWIN.** It previously read
// Initialise / Render / Shutdown / V3 / Update, which mis-labelled three slots. The vtable at 0x00532ee4
// is [0]=0x00474350 [1]=0x00474e70 [2]=0x004758d0 [3]=0x00475900 [4]=0x00474d20, and PS2 FireWorks.cpp
// defines its methods in the address order Initialise, Shutdown, SetNextTrailParticle, Update, Render,
// RenderDirectly, GetParticles -- which lines up 1:1 with the PC addresses, anchored at five rows that
// were already independently attested. **THE RENAME IS BYTE-NEUTRAL: the old names were a consistent
// PERMUTATION, so every `(*p)->X()` call site kept its slot index, which is exactly why every one of
// these functions byte-matched while carrying the wrong name.**
struct cFireWork {
    virtual void Initialise();      // vtable[0] 0x00474350  (PS2 Initialise__9cFireWorkFv, 0xd44)
    virtual int  Update();          // vtable[1] 0x00474e70  (PS2 Update__9cFireWorkFv, 0xe90)
    virtual void Render();          // vtable[2] 0x004758d0  (PS2 Render__9cFireWorkFv, 0x58)
    virtual void RenderDirectly(void *p);   // vtable[3] 0x00475900  (PS2 RenderDirectly__9cFireWorkFPv, 0xf0)
    virtual void Shutdown();        // vtable[4] 0x00474d20  (PS2 Shutdown__9cFireWorkFv, 0xdc)

    // DATA +0x04..+0x37 (03.12.2026; was char pad04[0x34]). Names [inferred] from GetParticles/Render/Initialise.
    Vector m_pos;                // +0x04  spawn position (GetParticles: pos; Initialise: origin; Render -> GetZOrder)
    Vector m_rocketPos;          // +0x10  the rocket, from Update
    Vector m_rocketVel;          // +0x1c  its speed; Update pulls it down by 0.025 every tick
    cBGRA m_colour;              // +0x28  one of four, drawn by Update at the launch
    int   m_f2c;                 // +0x2c  GetParticles: 0 [meaning TODO]
    int   m_f30;                 // +0x30  GetParticles: 0 [meaning TODO]
    int   _unk34;                // +0x34
    int   m_nextTrail;           // +0x38  ring cursor into m_trail, wraps after 0xff
    // +0x3c..+0x4f -- FIVE sound handles. This was `char pad3c[0x50-0x3c]` (0x14 bytes) until 39q; the hole
    // is EXACTLY 5 ints, and Shutdown stops all five through cSoundInterface::StopSound (slot 15) in
    // DESCENDING order 0x4c,0x48,0x44,0x40,0x3c. **THE ARRAY SPELLING AND THE NAME ARE OURS** -- five
    // separate int members would be codegen-identical, so the byte match does NOT attest that this is one
    // array. What IS attested: the extent, the element width, and that all five are StopSound arguments.
    int   m_sounds[5];           // +0x3c  (role: sound handles; name ours)
    cParticle *m_trail[256];     // +0x50 .. +0x44f  (object is 0x470)
    // +0x450 the 0x14-byte cTextureRect every trail particle receives at +0x20 (GetParticles copies it WHOLE;
    // Initialise builds it as {ember texture, 0, 1, 1, 0}). Its default constructor zeroes the handle.
    cTextureRect m_trailTex;     // +0x450..+0x463
    int   m_texture;             // +0x464  handle passed to cRenderer::UnloadTexture(h, 1) by Shutdown (39q).
                                 //         DESCRIPTIVE ROLE ONLY -- the name is ours, not attested.
    int   m_active;              // +0x468  in use; the manager picks a slot with 0 here, SwitchFireWorks sets it to bool(enable) [inferred name]
    float m_field46c;            // +0x46c  the manager stamps MakeFireWork's 2nd argument here (object ends)

    cFireWork();                             // 0x00474330 (PS2 __ct__9cFireWorkFv -- ORACLE-ATTESTED)
    void SetNextTrailParticle(Vector pos);   // 0x00474db0 (PS2 SetNextTrailParticle__9cFireWorkF6Vector)

    // 0x004759a0 -- **NAME RESOLVED 2026-08-26 (tick 38j), no longer the address-anchored `Fn4759a0`.**
    // 38i left it unnamed because the call operand is a masked reloc. The PS2 address-order alignment
    // settles it independently of the codegen: this is the 7th function in the TU on both platforms, and
    // PS2's 7th is `GetParticles__9cFireWorkFRC6Vector` (0xd8; PC 0x004759a0..0x00475a50 is 0xb0). It is
    // non-virtual on both, consistent with its absence from the 5-slot vtable. STILL UNROWED.
    void GetParticles(const Vector &pos);
};

// cFireWork::Render()  (OG 0x004758d0, 0x2e bytes; effect-family vtable slot 2) -- when the trail ring holds
// anything (@+0x50), dispatch the batch through the renderer context (cRenderer+0x7c) vtable slot 0, passing the
// value the renderer derives from this firework's position (@+0x04). Identical 46-byte shape to
// cGeyserObject::Render 0x00477f20 -- SAME TEMPLATE, only the two offsets differ.
// cFireWork::RenderDirectly(void*)  (OG 0x00475900, 0xa0 = 160 bytes; PS2 RenderDirectly__9cFireWorkFPv
// 0x00349770, 0xf0; vtable slot 3) -- draw the trail ring through the shared batch template. Open the batch
// (mode 5), SCAN the 256 trail slots for the first live particle (non-null AND its +0x50 set) and bind the
// batch from ITS parameters, then draw the rest.
//
// DIFFERS FROM cEffectDustPuffs::RenderDirectly IN ONE WAY THAT IS IN THE OG, NOT AN ACCIDENT: the draw
// loop CONTINUES from where the scan stopped -- the OG never reloads the base pointer, it keeps walking
// `esi` and counts `0x100 - i` iterations -- whereas DustPuffs restarts from its ring base. Same template,
// different induction.
//
// The two float args go through NAMED FLOAT LOCALS on purpose (the float-local lever, same as DustPuffs):
// a named float routes the copy through the FPU and emits the OG's `fld`/`fstp` pair, where an inline
// `*(float *)` read would compile to an integer `mov`.
void cFireWork::RenderDirectly(void *ctx)
{
    cParticle **p = m_trail;
    gpRenderer->SetRenderPipeline(RENDER_PIPELINE_BEGIN_PARTICLES);

    int i = 0;
    for (; i < 0x100; i++, p++) {
        if (*p != 0 && (*p)->m_live != 0) {
            float b = (*p)->m_size;
            float a = (*p)->m_f38;
            gpRenderer->SetupParticleRendering((*p)->m_tex.m_handle, (eTransparencyType)(*p)->m_mode, a, b);
            break;
        }
    }

    if (i < 0x100) {
        int n = 0x100 - i;
        do {
            if (*p != 0 && (*p)->m_live != 0)
                gpRenderer->RenderParticle(**p);
            p++;
        } while (--n != 0);
    }

    gpRenderer->SetRenderPipeline(RENDER_PIPELINE_END_PARTICLES);
}

void cFireWork::Render()
{
    if (m_trail[0] != 0) {
        // NAMED LOCAL (see Geyser.cpp): a nested call lets MSVC hoist the device/vtable load above the helper.
        int v = gpRenderer->GetZOrder(&m_pos);
        gpRenderer->AddSorted(4, 0, this, v);
    }
}

// cFireWork::Shutdown()  (OG 0x00474d20, 0x81 bytes; vtable slot 4; PS2 `Shutdown__9cFireWorkFv`, 0xdc) --
// stop this firework's five sounds, hand all 256 trail particles back to the global particle manager
// (zeroing each slot), then unload the texture. **SAME TEMPLATE AS cEffectCarSmoke::Shutdown 0x00470140**
// (src/effects/CarSmoke.cpp): identical FreeParticle/zero/advance loop body and the same trailing
// `gpRenderer->UnloadTexture(h, 1)`. Only two things differ: the count is the CONSTANT 256 (so the
// `if (n > 0)` guard CarSmoke needs is folded away and the do/while stands alone), and the five StopSound
// calls come first.
//
// EXTENT: read from the bytes, ending at the `c3` at +0x80 -- 15 bytes of 0x90 filler then follow before
// SetNextTrailParticle at 0x00474db0. No trailing jump table. NOT gap-derived.
//
// `snd` IS A REAL LOCAL, not a repeated getter call: the sound system stays in ESI across all five calls.
// The five member loads are DESCENDING (0x4c,0x48,0x44,0x40,0x3c), which is source order -- VC6 /O2 does
// not unroll, so these are five statements, not a reverse loop.
void cFireWork::Shutdown()
{
    cParticle **p = m_trail;
    cSoundInterface *snd = cSoundInterface::GetSoundSystem(1);
    snd->SfxRemoveSound((cSoundEffect *)m_sounds[4]);
    snd->SfxRemoveSound((cSoundEffect *)m_sounds[3]);
    snd->SfxRemoveSound((cSoundEffect *)m_sounds[2]);
    snd->SfxRemoveSound((cSoundEffect *)m_sounds[1]);
    snd->SfxRemoveSound((cSoundEffect *)m_sounds[0]);

    int n = 256;
    do {
        gParticleManager.FreeParticle(*p);
        *p = 0;
        p++;
    } while (--n);

    gpRenderer->UnloadTexture(m_texture, 1);
}
// The 20-byte block at cFireWork+0x450 (m_trailTex) is a cTextureRect, copied WHOLE into each trail particle
// (VC6 emits `rep movsd` ecx=5 for the 20-byte struct assignment).

// cFireWork::GetParticles(const Vector &)  (OG 0x004759a0, 0xa4 bytes; PS2 `GetParticles__9cFireWorkFRC6Vector`
// 0x349860, 0xd8) -- arm this firework at `pos` and claim its 256 trail particles, but ONLY if the ring is
// empty (`m_trail[0] == 0`); a firework that already holds particles is left alone.
// **SAME TEMPLATE AS cGeyserObject::GetParticles 0x00477e70** (src/geyser/Geyser.cpp, 0xa8 bytes) -- the same
// family that already supplied cFireWork::Render's template. Identical GetParticle loop, identical
// +0x4c..+0x5c zero block, identical +0x48 mode / +0x34 size stores. FOUR differences: the whole loop is
// wrapped in the empty-ring guard; there is NO `Fatal` on pool exhaustion (a null particle is stored and its
// init simply skipped, and the loop continues); the per-particle payload is a 20-byte `rep movsd` from
// this+0x450 rather than a single tint dword; and the constants are 256 / mode 4 / size 1.0f (Geyser: 128 /
// mode 2 / size 5.0f).
//
// EXTENT: read from the bytes -- `c2 04 00` at +0xa1, then 12 bytes of 0x90 filler before
// cFireWorkManager::cFireWorkManager at 0x00475a50. No trailing jump table.
//
// SHAPE: `*slot = p` is emitted BEFORE the null test, so the store is unconditional and only the init is
// guarded. `slot++` / `n--` sit OUTSIDE the guard. Both loop variables are stack-homed (esp+0x18, esp+0x10)
// because ebx is pinned to the zero constant and esi/edi are consumed by the block copy.
void cFireWork::GetParticles(const Vector &pos)
{
    m_active = 0;
    m_pos = pos;
    m_f2c = 0;
    m_nextTrail = 0;
    m_f30 = 0;

    if (m_trail[0] == 0) {
        for (int i = 0; i < 0x100; i++) {
            cParticle *p = gParticleManager.GetParticle();
            m_trail[i] = p;
            if (p != 0) {
                p->m_f4c = 0.0f;
                p->m_live = 0;
                p->m_f54 = 0.0f;
                p->m_user58 = 0.0f;
                p->m_f5c = 0.0f;
                p->m_mode = TRANSPARENCY_ADDITIVE;
                p->m_size = 1.0f;
                p->m_tex = m_trailTex;
            }
        }
    }
}

// cFireWork::cFireWork()  (OG 0x00474330, 0x13 bytes; PS2 `__ct__9cFireWorkFv`, FireWorks.cpp).
//   mov eax,ecx / mov dword [eax+0x450],0 / mov dword [eax],0x00532ee4 / ret     (2+10+6+1 == 0x13)
// NAME IS ORACLE-ATTESTED, and the ADDRESS is pinned by two independent facts rather than by position
// alone: (1) containment -- the nearest rowed rows either side, 0x00474300 and 0x00474db0, are both this
// file; (2) the stored vtable 0x00532ee4 is cFireWork's own, proved by reading .rdata there -- its slot 0
// is 0x00474350, which this TU already attributes to cFireWork::Initialise, and the four dwords in front
// of it are cRegisterFireWork's 4-slot registry vtable (slot 1 == MakeGameObj 0x00474300, the banked one).
// No base-class ctor call and no other stores, so this is the most-derived class's own ctor.
// The +0x450 store is the default constructor of the cTextureRect member, so it comes before the vptr store.
cFireWork::cFireWork()
{
}


// FUN_00475a50 -- construct the 4 fireworks (0x470 bytes each).
cFireWorkManager::cFireWorkManager()
{
    for (int i = 0; i < 4; i++)
        m_fireworks[i] = new cFireWork;
}

// FUN_00475a90 -- free the 4 fireworks (back to front).
cFireWorkManager::~cFireWorkManager()
{
    for (int i = 3; i >= 0; i--)
        delete m_fireworks[i];
}

// FUN_00475ab0 -- clear the running flag, then Initialise() each firework.
// NEAR-FLOOR (85.7%): the extra m_running=0 store makes MSVC push the loop's callee-saved reg in the
// prologue while the OG defers it (2-instruction scheduling; the storeless siblings byte-match).
void cFireWorkManager::Initialise()
{
    cFireWork **p = m_fireworks;
    ((int *)p)[4] = 0;          // m_running @ this+0x10, stored via the walk pointer (esi) so MSVC reuses one reg
    int i = 4;
    do {
        (*p)->Initialise();
        p++;
        i--;
    } while (i != 0);
}

// 0x00475ad0 -- Shutdown() each firework.  (RENAMED FROM Update IN 38j; slot index unchanged, so the
// emitted bytes are unchanged.)
void cFireWorkManager::Shutdown()
{
    for (int i = 0; i < 4; i++)
        m_fireworks[i]->Shutdown();
}

// 0x00475af0, 0x2b -- if running, Update() each firework; returns 1 either way.
// (RENAMED FROM Render IN 38j; ENTRY AND GUARD CORRECTED t552.)
//
// ⚠ THE EARLY-OUT GUARD WAS MISSING FROM THIS BODY UNTIL t552, AND THE LEDGER ROW HID IT. The row
// carried pc_addr 0x00475afd, which is 0xd bytes INSIDE this function -- it is the jump TARGET of the
// guard, a real instruction boundary, so the OG slice disassembled cleanly and the golden matched the
// loop half perfectly. A correct-looking byte gate over a body that starts mid-function.
// The OG opens: 8b 41 10 MOV EAX,[ECX+0x10] / 85 c0 TEST / 75 06 JNZ 0x00475afd / b8 01 00 00 00
// MOV EAX,1 / c3 RET -- i.e. bail out returning 1 without touching any firework.
// THE SIBLING PROVED IT INDEPENDENTLY: cFireWorkManager::Render at 0x00475b20 is the structurally
// parallel function, its row spans 0x20 covering guard AND loop, and its source below ALREADY had the
// m_running test. Two parallel methods, one with the guard and one without, was the tell.
int cFireWorkManager::Update()
{
    if (m_running == 0)
        return 1;
    for (int i = 0; i < 4; i++)
        m_fireworks[i]->Update();
    return 1;
}

// 0x00475b20 -- if running, Render() each firework.  (RENAMED FROM Shutdown IN 38j.)
void cFireWorkManager::Render()
{
    if (m_running != 0) {
        for (int i = 0; i < 4; i++)
            m_fireworks[i]->Render();
    }
}

// cFireWork::SetNextTrailParticle(Vector)  (OG 0x00474db0, 0xba; PS2 SetNextTrailParticle__9cFireWorkF6Vector
// @0x348750) -- claim the next particle in the 256-entry trail ring and (re)arm it at `pos`.
//
// The ring cursor is read-then-bumped, and only wrapped AFTER the RNG draw, so the wrap test sees the
// already-incremented value. The particle pointer is fetched with the OLD cursor and may legitimately be
// null (the ring is sparsely populated), which is why every field write sits behind the null test.
//
// The colour is a 4-byte cBGRA built FIELD BY FIELD in a stack local (hence the `push ecx` that opens the
// function) and then copied into the particle as one dword: blue 0x34, green a fresh 7-bit random value,
// red 0xfc, alpha 0xff.
//
// Two constants here are load-bearing, and both were found by matching rather than guessed:
//   * the wrap test is `>= 256`, NOT `> 255`. Spelling it `> 255` makes MSVC hoist 255 into a register and
//     share it with the alpha byte (`mov eax,255` / `cmp ebx,eax` / `mov [..],al`), which costs a
//     callee-saved push and derails the whole tail. With 256 the compare is a plain immediate and alpha
//     stays an immediate too.
//   * the green mask runs on the FULL dword (`and ecx,127`), so it is kept in an unsigned int; masking the
//     byte-typed field directly narrows it to `and cl,127`.
void cFireWork::SetNextTrailParticle(Vector pos)
{
    cParticle *p = m_trail[m_nextTrail];
    m_nextTrail = m_nextTrail + 1;

    // Second SHORT stream (cRandomWrapper::b1 @+0x34), PS2 0x348750: state = inc + state * mult, assigned to
    // the member and READ BACK (as on the PS2) -- that is what splits the OG's `mov edx,[eax+4]; add ecx,edx`.
    cRandqUINT32 &r = cRandomWrapper::GetRandomWrapper()->b1;
    r.m_state = r.m_inc + r.m_state * r.m_mult;
    unsigned int s = r.m_state;
    s = s & 0x7f;                               // masked IN PLACE, so the AND stays 32-bit

    if (m_nextTrail >= 0x100)
        m_nextTrail = 0;

    cBGRA col;
    col.b = 0x34;
    col.g = (unsigned char)s;
    col.r = 0xfc;
    col.a = 0xff;

    if (p != 0) {
        p->m_tint = col;
        // Store order from PS2 0x348750: f4c, live, f54, user58, pos, vel.
        p->m_f4c = cMobilePhysics::DeltaTime;
        p->m_live = 1;
        p->m_f54 = 0.15f;
        p->m_user58 = 0.0f;
        p->m_pos = pos;
        p->m_vel = Vector(0.0f, 0.0f, 0.0f);
    }
}

// cFireWork::Update()  (OG 0x00474e70, 0xa31; PS2 0x00348880; slot 1) -- wait for the delay, launch the rocket in one of four
// colours, let it rise and fall with a trail behind it, blow it up in one of three ways in turn, and fade the particles.
// Returns 0 while there is nothing to draw.
// OPEN: 777 of 783. Left are the place of one constant before the first switch, the operand order of one sum in
// m_rocketPos += m_rocketVel, and how the first draw in the trail loop addresses the stream.
// The random values are drawn, scaled and shifted in separate steps: only that gives retail's order at the start and in
// way.GetLength().
// As in the PS2 twin: the explosion sets `p` itself and copies the colour once, the direction is scaled by 1.0, the life is
// drawn with its scale, and the last loop writes the colours through the address of the tint.
// The jump into case 0: cases 0 and 2 run one copy of the explosion and every other value skips it, on both platforms.
int cFireWork::Update()
{
    cParticle **p;
    if (m_trail[0] == 0)
        return 0;

    float x = gRandom()->GetNonCriticalRandFloat();
    float z = gRandom()->GetNonCriticalRandFloat();
    x *= 0.3f;
    x -= 0.15f;
    z *= 0.3f;
    z -= 0.15f;
    Vector speed(x, 0.0f, z);

    int i;
    switch (m_active) {
    case 1:
        if (m_field46c > 0.0f) {
            m_field46c -= cMobilePhysics::DeltaTime;
            return 0;
        }
        switch (gRandom()->GetNonCriticalRandInt() & 3) {
        case 0:
            m_colour = cBGRA(0xc0, 0xc0, 0xc0, 0xff);
            break;
        case 1:
            m_colour = cBGRA(0x40, 0xc0, 0xc0, 0xff);
            break;
        case 2:
            m_colour = cBGRA(0x40, 0xc0, 0x40, 0xff);
            break;
        case 3:
            m_colour = cBGRA(0x40, 0x40, 0xc0, 0xff);
            break;
        }
        ((cSoundEffect *)m_sounds[0])->StartSound();
        ((cSoundEffect *)m_sounds[1])->StartSound();
        m_rocketPos = m_pos;
        m_rocketVel = speed;
        m_active++;
    case 2:
    case 3:
        if (m_active == 2) {
            if (m_rocketVel.y < 1.545f)
                m_rocketVel.y += 0.045f;
            else
                m_active = 3;
        }
        if (!(m_rocketVel.y < 0.0f))
            break;
        m_active++;
    case 4:
        switch (m_f2c) {
        case 1:
            ((cSoundEffect *)m_sounds[2])->StartSound();
            ((cSoundEffect *)m_sounds[3])->StartSound();
            m_f2c = 2;
            gTheGameManager.m_effectsMgr->explosion->InitiateHotFragments(m_rocketPos, 4.0f, 12.0f, 0x200, m_colour, 3.0f);
            m_active = 1;
            break;
        case 2:
            ((cSoundEffect *)m_sounds[3])->StartSound();
            m_f30 = 1;
            m_f2c = 0;
            goto explode;
        case 0:
            ((cSoundEffect *)m_sounds[2])->StartSound();
            m_f30 = 0;
            m_f2c = 1;
        explode: {
            p = m_trail;
            float segment = (PI + PI) / 16.0f;
            float slice = PI / 16.0f;
            cBGRA colour = m_colour;
            for (i = 0; i < 16; i++) {
                float ringAngle = i * slice;
                float ringSin = (float)Sin(ringAngle);
                gRandom()->GetNonCriticalRandInt();
                for (int spoke = 0; spoke < 32; spoke++) {
                    if ((spoke & 1) == (i & 1)) {
                        float life = gRandom()->GetNonCriticalRandFloat(2.0f);
                        float angle = spoke * segment;
                        Vector direction((float)Sin(angle) * ringSin, -(float)Cos(ringAngle), -(float)Cos(angle) * ringSin);
                        direction.Normalise();
                        direction *= 1.0f;
                        (*p)->m_tint = colour;
                        (*p)->m_pos = m_rocketPos;
                        (*p)->m_vel = direction;
                        (*p)->m_f4c = life;
                        (*p)->m_live = 1;
                        (*p)->m_f54 = 0.5f;
                        (*p)->m_visible = 1;
                        p++;
                    }
                }
            }
            m_active++;
            }
            break;
        }
    case 5:
        p = m_trail;
        for (i = 0; i < 256; i++, p++) {
            if ((*p)->m_live != 0)
                break;
        }
        if (i == 256)
            m_active = 1;
        break;
    }

    if (m_active != 0 && m_active < 4) {
        Vector way = m_rocketPos;
        m_rocketVel.y -= 0.025f;
        m_rocketPos += m_rocketVel;
        Vector trail = m_rocketPos;
        x = gRandom()->GetNonCriticalRandFloat();
        x *= 0.3f;
        x += 0.2f;
        gTheGameManager.m_effectsMgr->dustPuffs->MakeDustParticle(trail, cBGRA(0x80, 0x80, 0x80, 0x80), 0.1f,
            x);
        way -= m_rocketPos;
        float length = way.GetLength();
        way.Normalise();
        for (float distance = 0.0f; distance < length; distance += length / 4.0f) {
            float x = gRandom()->GetNonCriticalRandFloat();
            float z = gRandom()->GetNonCriticalRandFloat();
            x *= 0.3f;
            x -= 0.15f;
            z *= 0.3f;
            z -= 0.15f;
            SetNextTrailParticle(trail);
            trail.x += x;
            trail.z += z;
            trail += way;
        }
        ((cSoundEffect *)m_sounds[0])->SetPosition(m_rocketPos.x, m_rocketPos.y, m_rocketPos.z);
        ((cSoundEffect *)m_sounds[1])->SetPosition(m_rocketPos.x, m_rocketPos.y, m_rocketPos.z);
        ((cSoundEffect *)m_sounds[2])->SetPosition(m_pos.x, m_pos.y, m_pos.z);
        ((cSoundEffect *)m_sounds[3])->SetPosition(m_pos.x, m_pos.y, m_pos.z);
        ((cSoundEffect *)m_sounds[4])->SetPosition(m_pos.x, m_pos.y, m_pos.z);
        ((cSoundEffect *)m_sounds[0])->SetVelocity(m_rocketVel.x, m_rocketVel.y, m_rocketVel.z);
        ((cSoundEffect *)m_sounds[1])->SetVelocity(m_rocketVel.x, m_rocketVel.y, m_rocketVel.z);
        ((cSoundEffect *)m_sounds[2])->SetVelocity(0.0f, 0.0f, 0.0f);
        ((cSoundEffect *)m_sounds[3])->SetVelocity(0.0f, 0.0f, 0.0f);
        ((cSoundEffect *)m_sounds[4])->SetVelocity(0.0f, 0.0f, 0.0f);
    }

    for (i = 0; i < 256; i++) {
        cParticle *particle = m_trail[i];
        if (particle != 0 && particle->m_live != 0) {
            int r = particle->m_tint.r;
            int g = particle->m_tint.g;
            int b = particle->m_tint.b;
            Vector pos = particle->m_pos;
            Vector velocity = particle->m_vel;
            pos += velocity;
            cBGRA &tint = particle->m_tint;
            unsigned int count;
            switch (particle->m_live) {
            case 1:
                count = 0;
                if (particle->m_visible == 0) {
                    g += 16;
                } else {
                    r += 4;
                    g += 4;
                    b += 4;
                }
                if (particle->m_f54 < 0.3f)
                    particle->m_f54 += 0.04f;
                if (r < 255)
                    count++;
                else
                    r = 255;
                if (g < 255)
                    count++;
                else
                    g = 255;
                if (b < 255)
                    count++;
                else
                    b = 255;
                if (count < 3)
                    particle->m_live++;
                break;
            case 2:
                count = 0;
                if (particle->m_visible == 0) {
                    r -= 16;
                    g -= 16;
                    b -= 16;
                } else {
                    r -= 2;
                    g -= 2;
                    b -= 2;
                }
                if (particle->m_f54 > 0.0f)
                    particle->m_f54 -= 0.001f;
                if (r > 0)
                    count++;
                else
                    r = 0;
                if (g > 0)
                    count++;
                else
                    g = 0;
                if (b > 0)
                    count++;
                else
                    b = 0;
                if (count == 0) {
                    particle->m_f4c -= cMobilePhysics::DeltaTime;
                    if (particle->m_f4c < 0.0f) {
                        if (m_f30 != 0 && particle->m_visible == 1 && (gRandom()->GetNonCriticalRandInt() & 3) == 0) {
                            r = g = b = 250;
                            particle->m_f54 = 2.0f;
                            particle->m_live++;
                            if (i & 1)
                                ((cSoundEffect *)m_sounds[4])->StartSound();
                            gTheGameManager.m_effectsMgr->dustPuffs->MakeDustParticle(particle->m_pos, cBGRA(0x40, 0x40, 0x40, 0x40), 1.0f, 1.0f);
                        } else {
                            particle->m_live = 0;
                        }
                        particle->m_f4c = 0.0f;
                    }
                }
                break;
            case 3:
                particle->m_f54 -= 0.2f;
                r -= 25;
                g -= 25;
                b -= 25;
                if (particle->m_f54 <= 0.0f)
                    particle->m_live = 0;
                break;
            }
            if (particle->m_visible == 0) {
                velocity.y -= 0.0005f;
            } else {
                velocity *= 0.975f;
                velocity.y -= 0.005f;
            }
            particle->SetSize(particle->m_f54, particle->m_f54);
            particle->m_pos = pos;
            particle->m_vel = velocity;
            tint.r = r;
            tint.g = g;
            tint.b = b;
        }
    }
    return 1;
}

// cFireWorkManager::MakeFireWork(const Vector &, float)  (OG 0x00475b40, 0x38 bytes; PS2
// `MakeFireWork__16cFireWorkManagerFRC6Vectorf`, FireWorks.cpp -- NAME AND SIGNATURE BOTH ORACLE-ATTESTED,
// including that the first parameter is a const REFERENCE, which the codegen alone could not tell us).
// Hand the first NOT-ACTIVE firework (+0x468 == 0, the same slot SwitchFireWorks writes) the scale at
// +0x46c and fire it at `pos`; if all four are active, do nothing.
//
// **SIZE: the terminator at 0x00475b59 is NOT the end.** `ret 8` there is the loop's fall-through exit and
// the `jz` at 0x00475b4d jumps PAST it, to 0x00475b5c. The real last terminator is the second `ret 8` at
// 0x00475b75, so the function is 0x00475b40..0x00475b77 == 0x38, followed by EIGHT `90` up to the rowed
// 0x00475b80. Stopping at the first `ret` would have sliced 0x1a and mis-scored the whole thing -- 37w's
// null-tail trap, in a plain non-factory function this time.
void cFireWorkManager::MakeFireWork(const Vector &pos, float scale)
{
    cFireWork **p = m_fireworks;
    for (int i = 0; i < 4; i++, p++) {
        if ((*p)->m_active == 0) {
            (*p)->m_field46c = scale;
            (*p)->GetParticles(pos);
            return;
        }
    }
}

// cFireWorkManager::SwitchFireWorks(int)  (OG 0x00475b80; PS2 0x349bf0) -- record the enable flag (m_running)
// then set each firework's m_active to bool(enable).
void cFireWorkManager::SwitchFireWorks(int enable)
{
    // Statement shape from the PS2 twin SwitchFireWorks__16cFireWorkManagerFi 0x349bf0: store the flag,
    // then walk the four slots with a pointer while an index counts up.
    cFireWork **p = m_fireworks;
    m_running = enable;
    for (int i = 0; i < 4; i++)
        (*p++)->m_active = (enable != 0);
}

// The registry entry of this file, constructed at start-up by 0x004742e0.
#include "ClassRegistration.h"

struct cRegisterFireWork : cClassRegistration {
    cRegisterFireWork() : cClassRegistration("cFireWork") {}
    void *MakeGameObj(int version, void *initData);   // slot 1, 0x00474300, 0x25
};

cRegisterFireWork RegisterFireWork;    // 0x00572180
cClassRegistration *pRegisterFireWork = &RegisterFireWork;   // 0x005475d0

// cRegisterFireWork::MakeGameObj(int, void *)  (OG 0x00474300, 0x25 bytes; terminator `c2 08 00` ret 8 at
// 0x00474322, then ELEVEN `90` of padding -- SIZE READ FROM THE BYTES, 0x00474300..0x00474325.)
// ORACLE: LR2.MAP 3055 MakeGameObj__17cRegisterFireWorkFiPv, FireWorks.cpp.
//
// **THIS CLOSES THE SHAPE 37s AND 37t FLAGGED AS UNCLASSIFIED.** Both this and the Geyser factory open with
// NO `push <sizeof>`, and the reason is now read from the bytes rather than guessed: **THIS MakeGameObj DOES
// NOT ALLOCATE AT ALL.** It forwards into the already-existing manager and returns a non-null token:
//   mov eax,[esp+8] / mov edx,[0x0055449c] / mov ecx,[eax+0x40] / add eax,0x34 / push ecx
//   / mov ecx,[edx+0x80] / push eax / call 0x00475b40 / mov eax,1 / ret 8
// `ret 8` confirms the two declared args and `mov eax,1` is the whole return value -- the caller only needs
// non-null. `version` is therefore a DEAD PARAMETER (35b, 36n): declared, never read, and `ret 8` needs it.
//
// **CORRECTED 2026-08-26 (38i/38j): THE CALLEE 0x00475b40 DOES HAVE AN ORACLE NAME --
// `MakeFireWork__16cFireWorkManagerFRC6Vectorf`.** The reasoning below was right about the evidence and
// wrong about the conclusion: LR2.MAP's FireWorks.cpp **.text** list runs ctor / dtor / Initialise /
// Shutdown / Update / Render / SwitchFireWorks / MakeGameObj with no two-argument manager method, and
// PS2's MakeGameObj is 0x68 against this 0x25 -- because **the PS2 build INLINED MakeFireWork, which is
// exactly why it has no .text row**. An absent .text row is not an absent symbol: MakeFireWork sits in the
// oracle's ADDRESS-LESS symbol class. `Fn475b40` in the view struct below is still our placeholder
// spelling, kept only because renaming it is pure churn (the call operand is a masked reloc).
// The address is clean either way: cFireWorkManager::Render (0x00475b20, renamed from Shutdown in 38j)
// is 0x20 long and ends exactly at 0x00475b40, so the call target is a real neighbour and not inside a
// rowed range (37c's check).
//
// 0x0055449c is `g_effectsManager`, class cEffectsManager attested in Effects Manager.cpp and already
// declared in src/mech/StomperMech.cpp and src/weapons/WeaponBloodhound.cpp. **THE +0x80 SLOT HOLDING THE
// FIREWORK MANAGER IS AN INFERENCE from this one call site -- the field is not otherwise attested.**
// Push order gives the argument order: `push ecx` then `push eax`, so arg1 is initData+0x34 and arg2 is
// the dword already loaded from initData+0x40 (36o).
//
// `cRegisterFireWork` is spelled out here as its own .cpp-local type so the method carries the ORACLE'S
// class name in its mangling; the registry OBJECT above needs the `: cClassRegistration` base and keeps the
// separate `cRegisterFireWorkReg` spelling. Two local types, one per job -- neither is in a header.
struct cFireWorkMgrView {
    void Fn475b40(void *initBlock, int handle);   // 0x00475b40 [OUR PLACEHOLDER; declared-only]
};

#include "EffectsManager.h"   // g_effectsManager @0x0055449c (cEffectsManager*)
#include "EffectsManager.h"   // cEffectsManager::firework @+0x80 (the Geyser.cpp spelling: cast the global, read the member)
#include "InitCObject.h"      // sInitCObject (0x34-byte spawn descriptor head)
#include "GameControl.h"   // gTheGameManager -- owns the sub-manager pointers (split-variable fix)

// The firework spawn descriptor [type name inferred: the PS2 MakeGameObj inlines MakeFireWork and the oracle
// names no sInit type for it]. The factory reads exactly two fields past the sInitCObject head.
struct sInitFireWork : sInitCObject {
    Vector pos;     // +0x34  launch position (MakeFireWork arg 1, by reference)
    float  scale;   // +0x40  MakeFireWork arg 2 (stamped into cFireWork::m_field46c)
};

void *cRegisterFireWork::MakeGameObj(int version, void *initData)
{
    cFireWorkManager *mgr = gTheGameManager.m_effectsMgr->firework;
    sInitFireWork *init = (sInitFireWork *)initData;
    mgr->MakeFireWork(init->pos, init->scale);
    return (void *)1;
}

// ================================================================================================
// cFireWork::Initialise()  (OG 0x00474350, 0x92d = 2349 bytes, 560 instructions; vtable SLOT 0 of the
// 5-slot table at 0x00532ee4, so it has ZERO direct `e8` call sites -- it is only ever reached through
// cFireWorkManager. PS2 oracle: `Initialise__9cFireWorkFv`, FireWorks.cpp).
//
// WHAT IT DOES: registers this firework's five sounds with the sound system (one launch, one squeal and
// three explosions/crackle), primes each returned effect at full volume / unit pitch / flag 0x80 /
// direction (1,0,0), loads the ember texture, and initialises the per-particle payload block at +0x450,
// the position Vector at +0x04 and the 256-slot trail ring.
//
// EXTENT IS READ FROM THE BYTES, NOT GUESSED: `sub esp,0B0h` opens it; the sole terminator is a bare
// `c3` at 0x00474c7c, and the 16-aligned `c3` at 0x00474c80 is the FIRST of the ten bare-ret atexit
// thunks this function's statics register, NOT part of this body. A loose pad scan over-sizes to 0x9d0.
// ZERO stack arguments (no `ret N`), no jump table, no FPU and no SSE anywhere in 560 instructions --
// every float here is a literal `mov dword ptr [...], imm32`. ff15/ff25/ff24 are all zero: the only
// indirect calls are 13 `ff 50` + 17 `ff 52` vtable calls (the `ff 6a` at 0x00474bc9 is a false positive
// straddling a `6a ff` push).
//
// TEN ONE-TIME STATIC, FIVE GUARD BITS EACH, PACKED INTO TWO BYTES. MSVC's one-time-init guard bits run
// in DECLARATION ORDER eight to a byte, so bits .01 .02 .04 .08 .10 .20 .40 .80 land in 0x00571ee1 and
// the ninth and tenth spill into the byte BELOW it, 0x00571ee0, as .01 and .02. Declaration order is
// therefore pinned by the object code: the five path statics first, then the five sound descriptors. Each
// of the ten also registers a bare-ret destructor thunk (0x00474c80..0x00474d10) through 0x00519f5e,
// which is what forces a non-trivial destructor on every one of these types (see the note on
// sInitSoundEffect below). The two guard BYTES are NOT part of the descriptor dword range
// 0x00572130..0x00572684 -- they are separate one-byte objects at 0x00571ee0/0x00571ee1.
//
// THE GUARD TEST ITSELF ALTERNATES SHAPE between the ten blocks (`mov al,[g] / test al,N` for .01 .02
// .10 .20 .80 versus `mov cl,[g] / mov al,N / test al,cl / or cl,al / mov [g],cl` for .04 .08 .40 .01
// .02). Both spellings compute the same thing; which one appears is residual register allocation, not a
// source fact.
//
// TWO STACK TEMPORARIES PER DESCRIPTOR BLOCK, AND THEIR SLOTS ALTERNATE. The "NON C OBJECT"
// String24 temporary takes slot [esp+0x60] in blocks 1/3/5 and [esp+0x48] in 2/4; the "Empty" temporary
// takes the other one. That alternation is the allocator's, not the source's.
//
// **THE "Empty" CONSTRUCTOR CALL IS SUNK BELOW ALL TWENTY FIELD STORES.** The `push 0x53ea54` and the
// `lea ecx,[esp+N]` that set it up appear immediately after the +0xd8/+0xdc stores, but the
// `call 0x004a2130` that actually runs the ctor is the LAST instruction of the block, after all 20
// scalar stores, because those stores consume ECX and EAX. So `m_group = String24("Empty")` has to be
// the LAST statement of the ctor body -- moving it up front would float the call with it.
//
// THE FIELD STORES ARE 14 REGISTER STORES AND 6 IMMEDIATE STORES, AND THAT IS WHY +0xd4 IS AN INT.
// VC6 keeps ECX=1 and EAX=0 live across the whole run: +0xd8/+0xdc come from ECX, +0xd4 and the eleven
// +0xec..+0x114 zeroes come from EAX, and only +0xc8/+0xcc/+0xd0 (1.0f), +0xe0 (5), +0xe4 (30.0f) and
// +0xe8 (150.0f) are 10-byte `c7 05` immediate stores. A `float m_d4 = 0.0f` would emit a 10-byte
// immediate store where the OG spends 5 bytes, so m_d4 is declared `int` HERE. (src/legobergracer/
// LegoBergRacer.cpp keeps its own local copy of this type with m_d4 as float on measured grounds that
// are specific to that TU -- the two spellings are per-TU views of one OG type, and only this one is
// adjudicated by this function's bytes.)
//
// THE TAIL IS THREE AGGREGATE WRITES, AND ITS STORE/RELOAD PAIRS ARE NAMED FLOAT LOCALS. The 20-byte
// block at +0x450 is `{texture, 0.0f, 1.0f, 1.0f, 0.0f}` (measured from the linked bytes), staged in
// five consecutive slots [esp+0x30..0x40] and copied with `rep movsd` ecx=5; the four floats reach it
// through four named locals (two pairs, at [esp+0x28]/[esp+0x2c] and [esp+0x10]/[esp+0x14]) whose
// stores the OG then reads back. The +0x04 Vector is a THREE-float local written 0.0f x3 at
// [esp+0x10/0x14/0x18] and copied with three plain `mov`s (not rep movsd -- VC6 only uses the string
// op for the 20-byte aggregate), and the three stores are INTERLEAVED with the rep movsd and its setup.
// `xor eax,eax` feeds BOTH the `rep stosd` that clears the 256-slot ring AND the final +0x468 store,
// so the +0x468 write must come after the memset in source.

#include "FileName.h"   // String24 (+0x00/+0x18/+0xb0 of the descriptor) and sFileName (+0x30)

#include <string.h>
#pragma intrinsic(memset)

#include "InitSoundEffect.h"   // sInitSoundEffect (LR2.MAP SfxAddSound(sInitSoundEffect*,void*,unsigned int);
                               // PAL ctor 0x002f2210) -- was a TU-local copy until 2026-12-10

// The sound handles are cSoundEffect (SoundEffect.h; slots attested by the PAL cPS2SoundEffect vtable),
// the system is cSoundInterface (SfxAddSound slot 13, SfxGetSound slot 17; LR2.MAP Sound Engine.cpp).
// The 20-byte payload stamped into every trail particle at +0x20 is cParticle's cTextureRect (Particles.h):
// Initialise builds it as {ember texture handle, u0 0.0f, v0 1.0f, u1 1.0f, v1 0.0f} (measured), staged in
// a local and copied whole into cFireWork::m_trailTex @+0x450.
void cFireWork::Initialise()
{
    cSoundInterface *sfx = cSoundInterface::GetSoundSystem(1);

    // The five sound LOOKUP KEYS. They are named locals rather than five inline literals because the
    // OG builds each one ONCE at the top of the frame (slots 0x30, 0x10, 0x78, 0x90, 0xa8, in this
    // declaration order) and then uses each twice -- once as the descriptor's +0x18 member and once as
    // the SfxGetSound argument. Five literals would have built five more temporaries.
    String24 launchName("Launch");
    String24 squealName("Squeal");
    String24 explode1Name("Explode1");
    String24 explode2Name("Explode2");
    String24 crackleName("Crackle");

    // DECLARATION ORDER IS ATTESTED BY THE GUARD BITS (.01 .02 .04 .08 .10 of 0x00571ee1) AND BY THE
    // THUNK ORDER; it is not a free choice. Note the file names are NOT alphabetically or positionally
    // ordered -- bang04 precedes bang03, and the pairing launch/squeal/bang04/bang03/bang02 is what the
    // descriptor blocks copy from (Launch<-launch01, Squeal<-squeal01, Explode1<-bang04,
    // Explode2<-bang03, Crackle<-bang02).
    static sFileName launchFile("Game Data\\sounds\\Firework\\launch01.vag");
    static sFileName squealFile("Game Data\\sounds\\Firework\\squeal01.vag");
    static sFileName bang04File("Game Data\\sounds\\Firework\\bang04.vag");
    static sFileName bang03File("Game Data\\sounds\\Firework\\bang03.vag");
    static sFileName bang02File("Game Data\\sounds\\Firework\\bang02.vag");

    // Guard bits .20 .40 .80 of 0x00571ee1, then .01 .02 of 0x00571ee0.
    static sInitSoundEffect launchInit(launchName, launchFile, String24("NON C OBJECT"), 1);
    static sInitSoundEffect squealInit(squealName, squealFile, String24("NON C OBJECT"), 1);
    static sInitSoundEffect explode1Init(explode1Name, bang04File, String24("NON C OBJECT"), 1);
    static sInitSoundEffect explode2Init(explode2Name, bang03File, String24("NON C OBJECT"), 1);
    static sInitSoundEffect crackleInit(crackleName, bang02File, String24("NON C OBJECT"), 1);

    // Five registrations, all AFTER all five descriptors are built -- the OG does not interleave them.
    sfx->SfxAddSound(&launchInit, this, 0);
    sfx->SfxAddSound(&squealInit, this, 0);
    sfx->SfxAddSound(&explode1Init, this, 0);
    sfx->SfxAddSound(&explode2Init, this, 0);
    sfx->SfxAddSound(&crackleInit, this, 0);

    // Five fetches and four priming calls each. THE HANDLE IS RE-LOADED FROM THE MEMBER BEFORE
    // SetPitch, SetFlags AND SetDirection (the OG does `mov ecx,[ebp+3Ch]` three times over), while
    // SetVol runs straight off the returned EAX -- so the first call uses the local and the last three
    // re-read m_sounds[n]. Do not "tidy" this into one local.
    //
    // SetVol takes TWO floats (both 1.0f) and SetDirection takes THREE (1.0f, 0.0f, 0.0f -- the push
    // sequence is `push 0 / push 0 / push 3f800000h`, measured, and it is the reason SetDirection rather
    // than SetPosition or SetVelocity is the better oracle match at arity three).
    cSoundEffect *h;

    h = sfx->SfxGetSound(this, &launchName);
    m_sounds[0] = (int)h;
    h->SetVol(1.0f, 1.0f);
    ((cSoundEffect *)m_sounds[0])->SetPitch(1.0f);
    ((cSoundEffect *)m_sounds[0])->SetFlags(0x80);
    ((cSoundEffect *)m_sounds[0])->SetDirection(1.0f, 0.0f, 0.0f);

    h = sfx->SfxGetSound(this, &squealName);
    m_sounds[1] = (int)h;
    h->SetVol(1.0f, 1.0f);
    ((cSoundEffect *)m_sounds[1])->SetPitch(1.0f);
    ((cSoundEffect *)m_sounds[1])->SetFlags(0x80);
    ((cSoundEffect *)m_sounds[1])->SetDirection(1.0f, 0.0f, 0.0f);

    h = sfx->SfxGetSound(this, &explode1Name);
    m_sounds[2] = (int)h;
    h->SetVol(1.0f, 1.0f);
    ((cSoundEffect *)m_sounds[2])->SetPitch(1.0f);
    ((cSoundEffect *)m_sounds[2])->SetFlags(0x80);
    ((cSoundEffect *)m_sounds[2])->SetDirection(1.0f, 0.0f, 0.0f);

    h = sfx->SfxGetSound(this, &explode2Name);
    m_sounds[3] = (int)h;
    h->SetVol(1.0f, 1.0f);
    ((cSoundEffect *)m_sounds[3])->SetPitch(1.0f);
    ((cSoundEffect *)m_sounds[3])->SetFlags(0x80);
    ((cSoundEffect *)m_sounds[3])->SetDirection(1.0f, 0.0f, 0.0f);

    h = sfx->SfxGetSound(this, &crackleName);
    m_sounds[4] = (int)h;
    h->SetVol(1.0f, 1.0f);
    ((cSoundEffect *)m_sounds[4])->SetPitch(1.0f);
    ((cSoundEffect *)m_sounds[4])->SetFlags(0x80);
    ((cSoundEffect *)m_sounds[4])->SetDirection(1.0f, 0.0f, 0.0f);

    // LoadTexture(path, mapType 0, -1, 1, 1) -- push order is 1, 1, 0FFh, 0, path. __thiscall with FIVE
    // args and CALLEE cleanup (no `add esp` follows), which is why the stack depth in this function
    // never moves around the call.
    m_texture = gpRenderer->LoadTexture("game data\\common\\textures\\Firework_ember.tga", 0, -1, 1, 1);

    // The four payload floats are NAMED LOCALS because the OG stores each one to its own slot and then
    // READS IT BACK into the staged block -- a literal would fold and the reload would disappear.
    m_trailTex = cTextureRect(m_texture, cTextureUV(0.0f, 1.0f), cTextureUV(1.0f, 0.0f));

    // The spawn position this firework was armed with, reset to the origin. THREE plain `mov`s, not a
    // string op -- VC6 only uses rep movsd for the 20-byte aggregate above.
    Vector origin(0.0f, 0.0f, 0.0f);
    m_pos = origin;

    memset(m_trail, 0, sizeof(m_trail));
    m_active = 0;      // after the memset on purpose -- the OG reuses the memset's EAX=0 here
}
