// Geyser.cpp -- cEffectGeyser, the geyser-effect subsystem (LR2, PC). PS2 oracle: Geyser.cpp.
// The manager owns 8 cGeyserObject instances (0x298 bytes each) as a pointer array @+0x04..+0x20, with a
// running flag @+0x00, and drives their lifecycle by iterating and calling the matching virtual on each.
// Identified via the geyser texture string ("game data\common\textures\geyser01.tga") that
// cGeyserObject::Initialise (vtable[0] @0x4775a0) loads. cGeyserObject here is a placeholder for the
// vtable slot layout only (its own methods live elsewhere in this .obj). Backend base.

#include "Geyser.h"      // cEffectGeyser (promoted 10.12.2026 so EffectsManager reaches it)
#include "Particles.h"   // cParticleManager + gParticleManager (FreeParticle / UnregisterRenderer)
#include "Renderer.h"    // cRenderer::UnloadTexture (0x4c0ee0)
#include "Maths.h"       // Vector (the spawn position copied into +0xc)
#include "Overlay.h"     // cBGRA (the particle tint stored at +0x24)
#include "EffectRenderer.h"   // cEffectRenderer, the vtable-only base
#include "EffectsManager.h"
#include "GameControl.h"
#include "MathsConstants.h"
#include "DebugHandling.h"
// The starvation message. Our text was
// "Not enough Particals to generate a Geyser\n" (0 occurrences in the whole image); the OG pushes
// 0x0054788c at 0x00477ed0, i.e. "...the Geyser effect\r\n" -- a CR+LF terminator, not a bare LF.

struct cGeyserObject : cEffectRenderer {
    cGeyserObject();
    // ROTATION FIXED t539. The declaration now matches the REAL vtable at .rdata 0x00532f80, which was
    // read TWICE this tick by independent routes -- Ghidra (`memory read` / `listing`) and a direct
    // PE-section decode of `docs/reference/LR2/LEGO Racers 2.exe` -- and both agree slot for slot:
    //   [0] 0x004775a0 Initialise   [1] 0x00477830 Update   [2] 0x00477f20 Render
    //   [3] 0x00477f50 RenderDirectly                       [4] 0x004777a0 Shutdown
    // (Slot 5 onward is not vtable: 0x3c872b02 / 0x3e924925 are floats, so the table is 5 slots.)
    // The vtable ORIGIN is anchored independently of the byte read: cEffectGeyser::Initialise
    // (0x00478030), a row whose name is not in dispute, dispatches slot +0x00 to each child -- so slot 0
    // is Initialise on the undisputed row's authority alone. That is the second anchor the layout rule
    // requires. Everything else follows, and the result is self-checking: each cEffectGeyser forwarder
    // now dispatches the SAME-NAMED cGeyserObject method.
    //
    // WHY THIS SURVIVED A GREEN BYTE GATE FOR SO LONG -- the defect was a COMPENSATING PAIR. The old
    // declaration was rotated AND the cEffectGeyser forwarders below were misnamed by the same rotation,
    // so `Update()` resolving to the wrong slot index produced exactly the OG's `call [eax+0x10]`. Two
    // naming errors composed to correct codegen; the golden validates codegen, so it stayed green. The
    // v1 goldens could not have caught it either way -- they mask the immediate in
    // `call dword ptr [eax+#]` and in `lea esi,[ecx+#]`, i.e. precisely the slot index and the start
    // offset that distinguish these four bodies.
    virtual void Initialise();                // slot 0 = 0x004775a0
    virtual int  Update();                    // slot 1 = 0x00477830
    virtual void Render();                    // slot 2 = 0x00477f20
    virtual void RenderDirectly(void *ctx);   // slot 3 = 0x00477f50 -- VTABLE-ATTESTED (was `V3`)
    virtual void Shutdown();                  // slot 4 = 0x004777a0

    void GetParticles(const Vector &pos, cBGRA colour, float t);   // 0x00477e70 (PS2 0x0032e9f0)

    // DATA (03.12.2026, from GetParticles/Shutdown/Render/RenderDirectly; size 0x298 = the ctor's malloc).
    // Names [inferred] from the writes in GetParticles unless noted.
    float      m_04;                // +0x004  4.0f: how long a particle lives, in seconds
    int        m_active;            // +0x008  0 waiting, 1 building up, 2 blowing, 3 dying down
    Vector     m_pos;               // +0x00c  spawn position (Render hands &m_pos to cRenderer::GetZOrder)
    char       _unk18[0x24 - 0x18]; // +0x018  not touched by any reconstructed body (TODO)
    cBGRA      m_tint;              // +0x024  particle tint
    float      m_life;              // +0x028  lifetime argument
    float      m_strength;          // +0x02c  0..1, how hard the jet blows (Update 0x00477830)
    float      m_rateA;             // +0x030  seconds left to blow, from 30.0f
    float      m_rateB;             // +0x034  seconds left to wait, from 10.0f
    cParticle *m_particles[0x80];   // +0x038  the 128 claimed water particles
    cTextureRect m_frames[4];       // +0x238  one per texture
    int        m_textures[4];       // +0x288  texture handles (Shutdown unloads them back to front)
};
LR2_CHECK((unsigned)&((cGeyserObject *)0)->m_particles == 0x38);
LR2_CHECK(sizeof(cGeyserObject) == 0x298);


// cGeyserObject::cGeyserObject()  (OG 0x00477550, 0x4e bytes)
cGeyserObject::cGeyserObject()
    : m_04(4.0f)
{
}

// cGeyserObject::Initialise()  (OG 0x004775a0, 0x200 bytes; PS2 0x0032dd80) -- load the four water textures, each
// used upside down or mirrored in its own way, and start with no particles.
void cGeyserObject::Initialise()
{
    cParticle **slot = m_particles;
    m_life = 0.0f;
    m_strength = 0.0f;
    m_textures[0] = gpRenderer->LoadTexture("game data\\common\\textures\\geyser01.tga", 0, -1, 1, 1);
    m_frames[0] = cTextureRect(m_textures[0], cTextureUV(0.0f, 1.0f), cTextureUV(1.0f, 0.0f));
    m_textures[1] = gpRenderer->LoadTexture("game data\\common\\textures\\geyser02.tga", 0, -1, 1, 1);
    m_frames[1] = cTextureRect(m_textures[1], cTextureUV(0.0f, 1.0f), cTextureUV(1.0f, 0.0f));
    m_textures[2] = gpRenderer->LoadTexture("game data\\common\\textures\\geyser03.tga", 0, -1, 1, 1);
    m_frames[2] = cTextureRect(m_textures[2], cTextureUV(0.0f, 1.0f), cTextureUV(1.0f, 0.0f));
    m_textures[3] = gpRenderer->LoadTexture("game data\\common\\textures\\geyser04.tga", 0, -1, 1, 1);
    m_frames[3] = cTextureRect(m_textures[3], cTextureUV(0.0f, 1.0f), cTextureUV(1.0f, 0.0f));
    for (int i = 0; i < 0x80; i++)
        slot[i] = 0;
    m_active = 0;
    gParticleManager.RegisterRenderer(this);
}

#include "DustPuffs.h"
#include "MobilePhysics.h"    // DeltaTime
#include "Random.h"
#include "Wind.h"

// cGeyserObject::Update()  (OG 0x00477830, 0x635 bytes; PS2 0x0032e110) -- one step of the jet. It waits, builds up to
// full strength, blows for a while with random dips, dies down and waits again. At most one particle starts per step;
// those in the air fade, stretch along their way, drift with the wind and spread out at the top.
// OPEN (99.6): only the operand order in the sum for pos.z is left (0x00477a46).
int cGeyserObject::Update()
{
    static int TextureIndex = 0;   // 0x005726c4  PS2 TextureIndex$1686

    cParticle **slot = m_particles;
    float dip = gRandom()->GetNonCriticalRandFloat(0.7f, 1.0f);
    int chance = (int)(gRandom()->GetNonCriticalRandInt() & 0x7f);
    Vector jet(0.0f, m_life * m_strength, 0.0f);
    int started = 0;
    if (slot[0] == 0)
        return 0;
    TextureIndex++;

    switch (m_active) {
    default:
        m_rateB -= cMobilePhysics::DeltaTime;
        if (m_rateB <= 0.0f)
            m_active = 1;
        break;
    case 3:
        if (m_strength > 0.0f)
            m_strength -= 0.005f;
        else {
            m_active = 0;
            m_strength = 0.0f;
        }
        break;
    case 2:
        m_rateA -= cMobilePhysics::DeltaTime;
        if (chance > 0x78)
            m_strength = m_strength > dip ? dip : m_strength;
        if (m_rateA <= 0.0f) {
            m_rateA = 30.0f;
            m_rateB = 10.0f;
            m_active = 3;
            break;
        }
        // fall through
    case 1:
        if (m_strength < 1.0f)
            m_strength += 0.01f;
        else {
            m_active = 2;
            m_strength = 1.0f;
        }
        break;
    }

    for (int i = 0; i < 0x80; i++, slot++) {
        cParticle *p = *slot;
        if (p->m_fade > 0.0f) {
            p->m_f4c += cMobilePhysics::DeltaTime;
            if (p->m_f4c < m_04) {
                cBGRA tint = p->m_tint;
                if (tint.r > 0)
                    tint.r--;
                if (tint.g > 0)
                    tint.g--;
                if (tint.b > 0)
                    tint.b--;
                p->m_tint = tint;

                Vector &vel = p->m_vel;   // [inferred, known only from the bytes (owner OK 24.12.2026)]
                Vector old = p->m_pos;
                Vector &pos = p->m_pos;
                pos += vel;
                Vector way = pos;
                way -= old;
                p->m_pos = pos;
                float length = way.GetLength();
                p->SetSize((4.0f - p->m_f4c) / 3.5f, length * 3.0f);

                Vector lastWind = gTheGameManager.GetEffectsManager()->wind->m_lastWind;
                lastWind *= 30.0f;
                Vector wind = gTheGameManager.GetEffectsManager()->wind->m_wind;
                wind *= 30.0f;
                vel -= lastWind;
                vel += wind;

                if (p->m_vel.y > 0.5f && (gRandom()->GetNonCriticalRandInt() & 0x7f) > 0x78) {
                    float size = gRandom()->GetNonCriticalRandFloat(0.5f);
                    size += 0.5f;
                    gTheGameManager.GetEffectsManager()->dustPuffs->MakeDustParticle(pos, cBGRA(0x40, 0x40, 0x40, 0), size + 1.0f, size);
                }
                if ((m_active != 3 ? p->m_f5c : 1.0f) * 0.8f > p->m_vel.y) {
                    if (p->m_fade <= 1.0f)
                        p->m_fade += 0.05f;
                    p->m_vel.x = p->m_f54 * p->m_fade;
                    p->m_vel.z = p->m_user58 * p->m_fade;
                }
                p->m_vel.y -= 0.0165f;
            } else
                p->m_fade = 0.0f;
        } else if (started == 0 && m_active != 0) {
            Vector pos = m_pos;
            pos.y -= p->m_user58;
            p->m_pos = pos;
            gParticleManager.StartAnew(p);     // port
            cBGRA tint = p->m_colour;
            tint.b = (gRandom()->GetNonCriticalRandInt() & 0x7f) + 0x80;
            p->m_tint = tint;
            if ((i & 0xf) == 0) {
                float size = gRandom()->GetNonCriticalRandFloat(0.5f);
                size += 0.5f;
                gTheGameManager.GetEffectsManager()->dustPuffs->MakeDustParticle(pos, cBGRA(0x40, 0x40, 0x40, 0), size + 2.0f, size);
            }
            p->m_vel = jet;
            p->m_tex = m_frames[TextureIndex & 3];
            p->m_f4c = 0.0f;
            p->m_fade = 0.1f;
            p->m_f54 = gRandom()->GetNonCriticalRandFloat(0.2f) - 0.1f;
            p->m_user58 = gRandom()->GetNonCriticalRandFloat(0.2f) - 0.1f;
            p->m_f5c = m_strength;
            started = 1;
        }
    }
    return 1;
}

// cGeyserObject::Render()  (OG 0x00477f20, 0x2e bytes; vtable slot 2 of the cEffectRenderer family) -- when the
// geyser owns particles (@+0x38), dispatch the batch through the renderer context (cRenderer+0x7c) vtable slot 0,
// passing the value the renderer derives from this geyser's spawn position (@+0xc).
void cGeyserObject::Render()
{
    if (m_particles[0] != 0) {
        // NAMED LOCAL, not a nested call: the OG evaluates the renderer helper FIRST and only then reloads
        // gpRenderer for the DrawBatch dispatch. Written as one nested expression MSVC hoists the
        // `device`/vtable load above the inner call (13 control-flow diffs).
        int v = gpRenderer->GetZOrder(&m_pos);
        gpRenderer->AddSorted(RENDER_TYPE_4, 0, this, v);
    }
}



// cGeyserObject::RenderDirectly(void *)  (OG 0x00477f50, 0x76 bytes; vtable slot 3 -- VTABLE-ATTESTED at
// 0x00532f8c; PS2 `RenderDirectly__13cGeyserObjectFPv` 0x32eb90, 0xdc) -- draw the geyser's 128 water
// particles (@+0x38). Nothing happens at all unless the first slot is occupied. Open the batch (mode 5),
// then walk all 128 slots: skip an empty slot, and skip a particle whose float at +0x50 is not strictly
// greater than zero. The FIRST particle that survives both tests BINDS the batch through slot 83; every
// later survivor is drawn through DrawItem. Close the batch (mode 6).
//
// Same family as cEffectDustPuffs::RenderDirectly 0x00470a00 and cEffectFlameTrails::RenderDirectly, and
// the same bind-once-then-draw shape -- but this one carries the "have I bound yet" state in a FLAG rather
// than in a separate scan loop, so it is a single pass, not two.
//
// EXTENT: `c2 04 00` at +0x73, then 10 bytes of 0x90 filler before cEffectGeyser::cEffectGeyser at
// 0x00477fd0. Two bytes of 0x90 filler precede the entry, so the function starts at 0x00477f50, NOT at
// 0x00477f4e where cGeyserObject::Render ends. No trailing jump table.
//
// SHAPE: ebx is pushed INSIDE the guarded branch (the `jz` at +0x0c lands on `pop edi`, past `pop ebx`),
// the same shrink-wrap the FireWork pair shows. The float test is `fld`/`fcomp`/`fnstsw`/`test ah,0x41`,
// i.e. a `>` against the shared zero constant in MEMORY -- an immediate 0.0f would not emit the fcomp.
void cGeyserObject::RenderDirectly(void * /*ctx*/)
{
    cParticle **slot = m_particles;
    int bound = 0;

    if (slot[0] != 0) {
        gpRenderer->SetRenderPipeline(RENDER_PIPELINE_BEGIN_PARTICLES);

        int n = 0x80;
        do {
            cParticle *q = *slot;
            if (q != 0 && q->m_fade > 0.0f) {
                if (bound == 0) {
                    gpRenderer->RenderParticleSetup(*q)    /* slot 83 */;
                    bound = 1;
                } else {
                    gpRenderer->RenderParticle(*q);
                }
            }
            slot++;
            n--;
        } while (n != 0);

        gpRenderer->SetRenderPipeline(RENDER_PIPELINE_END_PARTICLES);
    }
}

// cGeyserObject::Shutdown()  (OG 0x004777a0, 0x85; PS2 0x32e060, vtable slot 2) -- return the 128 owned water
// particles (@+0x38) to the global manager (zeroing each slot), unload the 4 geyser textures (+0x294..+0x288),
// then unregister as a particle renderer.
void cGeyserObject::Shutdown()
{
    for (int i = 0; i < 0x80; i++) {
        gParticleManager.FreeParticle(m_particles[i]);
        m_particles[i] = 0;
    }
    gpRenderer->UnloadTexture(m_textures[3], 1);
    gpRenderer->UnloadTexture(m_textures[2], 1);
    gpRenderer->UnloadTexture(m_textures[1], 1);
    gpRenderer->UnloadTexture(m_textures[0], 1);
    gParticleManager.UnregisterRenderer((cEffectRenderer *)this);
}


// FUN_00477fd0 -- construct the 8 geyser objects (0x298 bytes each).
cEffectGeyser::cEffectGeyser()
{
    for (int i = 0; i < 8; i++)
        m_geysers[i] = new cGeyserObject;
}

// FUN_00478010 -- free the 8 geyser objects (back to front).
cEffectGeyser::~cEffectGeyser()
{
    for (int i = 7; i >= 0; i--)
        delete m_geysers[i];
}

// FUN_00478030 -- clear the running flag, then Initialise() each geyser.
// NEAR-FLOOR (92.9%): the extra m_running=0 store defers the loop's callee-saved push vs OG (same
// 2-instruction scheduling as cFireWorkManager::Initialise). Behaviourally exact.
void cEffectGeyser::Initialise()
{
    cGeyserObject **p = m_geysers;
    m_running = 0;
    for (int i = 0; i < 8; i++)
        p[i]->Initialise();
}

// FUN_00478050 -- Shutdown() each geyser, BACK TO FRONT (0x1a; PS2 0x0032ee20, 0x50).
//
// NAME CORRECTED t539 (was `Update`). The three forwarders below are nullary and all end in a bare `c3`,
// so ARITY CANNOT DISCRIMINATE THEM; four other signals do, and all four agree:
//   1. VTABLE SLOT -- `ff 50 10` = child slot 4 = cGeyserObject::Shutdown (vtable read, see above).
//   2. DIRECTION   -- `lea esi,[ecx+0x20]` starts at m_geysers[7] and `sub esi,4` walks BACKWARD. This is
//      the only one of the four that runs in reverse, and it exactly mirrors Initialise walking forward.
//      Reverse-order teardown is what a Shutdown does; a per-frame Update has no reason to.
//   3. RETURN TYPE -- void, where the real Update returns 1.
//   4. LINK ORDER  -- Geyser.cpp preserves PS2 order across its first nine rowed entries, and entry 9
//      (Initialise, 0x1f) ends at 0x0047804f with 0x00478050 starting immediately: no gap for Shutdown
//      anywhere else, so entries 10/11/12 must be Shutdown/Update/Render in address order.
// Established over t394/t395/t457 and re-derived independently at t539; t457's one open item (read the
// child vtable directly rather than infer the slot map) is what t539 closed.
void cEffectGeyser::Shutdown()
{
    for (int i = 7; i >= 0; i--)
        m_geysers[i]->Shutdown();
}

// FUN_00478070 -- Update() each geyser, front to back; always returns 1 (0x1f; PS2 0x0032ee70, 0x54).
// NAME CORRECTED t539 (was `Render`). `ff 50 04` = child slot 1 = cGeyserObject::Update, forward, and the
// trailing `b8 01 00 00 00` MOV EAX,1 is a bool return -- a Render in this codebase returns void.
int cEffectGeyser::Update()
{
    for (int i = 0; i < 8; i++)
        m_geysers[i]->Update();
    return 1;
}

// FUN_00478090 -- Render() each geyser, front to back (0x1a; PS2 0x0032eed0, 0x50).
// NEW AT t539: this body had no ledger row at all. It was invisible to the segmenter because
// cEffectGeyser::Update ends `c3` at 0x0047808e followed by a SINGLE 0x90 pad byte at 0x0047808f, which a
// three-byte `90 90 90` pad search cannot see (the t455 trap) -- so the two bodies looked like one 0x3a
// body. EXTENT: ends `5e c3` at 0x004780a9, then six 0x90 pad bytes before cEffectGeyser::MakeGeyser at
// 0x004780b0. `ff 50 08` = child slot 2 = cGeyserObject::Render; forward; returns void.
void cEffectGeyser::Render()
{
    for (int i = 0; i < 8; i++)
        m_geysers[i]->Render();
}

// cEffectGeyser::MakeGeyser(const Vector &, const cBGRA &, float)  (PC 0x004780b0) -- start the next geyser. The
// count goes up before the test, so the eighth one already reports an error.
void cEffectGeyser::MakeGeyser(const Vector &pos, const cBGRA &colour, float t)
{
    cGeyserObject *geyser = m_geysers[m_running];
    m_running++;
    if (m_running == 8)
        Fatal("Trying to allocate Too many Geysers\r\n");
    geyser->GetParticles(pos, colour, t);
}

// cGeyserObject::GetParticles(const Vector&, cBGRA, float)  (OG 0x00477e70, 0xa8 bytes; PS2 0x0032e9f0)
// -- arm the geyser and claim its 128 water particles. Store the spawn position @+0xc, the tint @+0x24
// and the lifetime @+0x28; mark it running (@+8 = 1), clear the age @+0x2c and set the two rate constants
// (@+0x30 = 30.0f, @+0x34 = 10.0f). Then take 128 particles from the global manager into the slot array
// @+0x38 -- fatal if the pool runs dry -- resetting each particle's velocity/accumulator block
// (+0x4c..+0x5c), its mode (+0x48 = 2) and size (+0x34 = 5.0f), and tinting it from @+0x24.
// Body-confirmed vs PS2 0x32e9f0 (which writes the tint as four byte stores where the PC moves one dword).
void cGeyserObject::GetParticles(const Vector &pos, cBGRA colour, float t)
{
    m_pos = pos;
    m_tint = colour;
    m_life = t;
    m_active = 1;
    m_strength = 0.0f;
    m_rateA = 30.0f;
    m_rateB = 10.0f;

    for (int i = 0; i < 0x80; i++) {
        cParticle *p = gParticleManager.GetParticle();
        if (p == 0)
            Fatal("Not enough Particals to generate the Geyser effect\r\n");
        m_particles[i] = p;
        p->m_age = 0;
        p->m_live = 0;
        p->m_frame = 0;
        p->m_user58 = 0.0f;
        p->m_f5c = 0.0f;
        p->m_mode = (eTransparencyType)2;
        p->m_size = 5.0f;
        cBGRA tint = m_tint;
        p->m_colour = tint;
    }
}

// The registry entry of this file, constructed at start-up by 0x00477500.
#include "ClassRegistration.h"

struct cRegisterGeyser : cClassRegistration {
    cRegisterGeyser() : cClassRegistration("cGeyser") {}
    void *MakeGameObj(int version, void *initData);   // slot 1, 0x00477520, 0x25
};

cRegisterGeyser RegisterGeyser;    // 0x005726a8
cClassRegistration *pRegisterGeyser = &RegisterGeyser;   // 0x005477e0

// cRegisterGeyser::MakeGameObj(int, void *)  (OG 0x00477520, 0x25 bytes; terminator `c2 08 00` at
// 0x00477542, then ELEVEN `90` to the next function at 0x00477550 -- READ FROM THE BYTES.)
//
// **THIS DOES NOT ALLOCATE.** No `operator new`, no sizeof, no placement-new: it unpacks the initData block
// into three arguments, forwards them to the already-existing geyser manager, and returns literal 1 as a
// non-null token. Second confirmed case of that shape after cRegisterFireWork::MakeGameObj (0x00474300),
// which it also happens to match in SIZE (0x25) while differing in body -- twelve instructions here against
// ten there, in tighter encodings.
//
// `ret 8` confirms the two declared arguments, and `version` is a DEAD PARAMETER: declared, never read.
//
// **ARGUMENT ORDER FROM PUSH ORDER (36o), and it pins the initData layout:** `push ecx` (the dword at
// +0x40) is pushed FIRST so it is the LAST argument; then `push edx` (`lea edx,[eax+0x44]`); then
// `push eax` (`add eax,0x34`). So arg1 = &initData[0x34], arg2 = &initData[0x44], arg3 = initData[0x40] by
// value. That agrees exactly with the oracle signature (const Vector&, const cBGRA&, float): a 12-byte
// Vector occupies 0x34..0x3f, the float sits at 0x40 and the cBGRA at 0x44.
//
// **THE CALLEE 0x004780b0 IS ORACLE-NAMED**, unlike its FireWork counterpart 0x00475b40 which had no name
// at all. It is reached with ecx = *(g_effectsManager + 0x7c) -- note +0x7c here against the FireWork
// manager's +0x80; **both slots are inferences from a single call site each** and the masked reloc cannot
// confirm either. The last rowed address below it is cEffectGeyser::Render (0x00478070, 0x1f) ending at
// 0x0047808f, so 0x004780b0 is a genuine unrowed neighbour and not an arithmetic error landing inside a
// rowed body (37c).
//
// PS2's cRegisterGeyser::MakeGameObj is 0x88 bytes (LR2.MAP 18474) against this 0x25 -- the PS2 build
// inlined MakeGeyser, which is why LR2.MAP carries it in the `.mwcats_` list as well as as a plain symbol.
#include "EffectsManager.h"   // g_effectsManager @0x0055449c (cEffectsManager*)

// The geyser spawn descriptor: the shared sInitCObject header (0x34) + the three MakeGeyser arguments,
// laid out exactly as the factory unpacks them (Vector @+0x34, float @+0x40, cBGRA @+0x44). Name ours.
#include "InitCObject.h"
#include "EffectsManager.h"   // cEffectsManager::geyser @+0x7c
#include "GameControl.h"   // gTheGameManager -- owns the sub-manager pointers (split-variable fix)
struct sInitGeyser : sInitCObject {
    Vector pos;      // +0x34
    float  life;     // +0x40
    cBGRA  colour;   // +0x44
};
LR2_CHECK((unsigned)&((sInitGeyser *)0)->colour == 0x44);

void *cRegisterGeyser::MakeGameObj(int /*version*/, void *initData)
{
    cEffectGeyser *mgr = gTheGameManager.m_effectsMgr->geyser;   // +0x7c
    sInitGeyser *init = (sInitGeyser *)initData;
    mgr->MakeGeyser(init->pos, init->colour, init->life);
    return (void *)1;
}
