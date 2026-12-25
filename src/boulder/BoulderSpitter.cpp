// Boulder Spitter.cpp — cBoulderSpitter object-registry factory. PS2 twin Boulder Spitter.cpp. Backend base.

#include "BoulderSpitter.h"
#include "PortableMaths.h"
#include "GameControl.h"
#include "EffectsManager.h"
#include "Explosion.h"
#include "Random.h"
#include "MobilePhysics.h"
#include <math.h>
#include "MathsConstants.h"

extern void *operator new(unsigned int size);                  // engine op-new wrapper (OG 0x004a4190)

// cBoulderSpitter::cBoulderSpitter(sInitBoulderSpitter &)  (PC 0x0046f740) -- the copy is built empty first.
cBoulderSpitter::cBoulderSpitter(sInitBoulderSpitter &init) : cObject(9, &init, 0)
{
    m_init = init;
}

// cRegisterBoulderSpitter::MakeGameObj(int, void*)  (OG 0x46fa80, 0x25 bytes) — allocate a cBoulderSpitter (0xc4) and construct it from
// the init data; null on allocation failure. Correlated to PS2 cRegisterBoulderSpitter::MakeGameObj by unique object size 0xc4.
void *cRegisterBoulderSpitter::MakeGameObj(int version, void *initData)
{
    return new cBoulderSpitter(*(sInitBoulderSpitter *)initData);
}
#include "Renderer.h"        // cRenderer -- the +0x4d0 counter the spawn rate scales against

// cBoulderSpitter::InitialiseObject()  (OG 0x0046f7d0, 0x6e bytes; PS2 0x36c600, vtable slot 4) -- unless the
// object is flagged out (+0x8 bit 23), cache the rock model at +0xc0 and, when the renderer's +0x4d0 counter
// is under 5, scale the spawn interval at +0xb4 by 5/n. Then the cObject base init, then zero +0xb8/+0xbc.
//
// SIZE 0x6e RE-DERIVED AND CONFIRMED CORRECT: `ret` at 0x0046f83d, two `90` bytes, next function at the
// 16-byte-aligned 0x0046f840.
//
// THE x87 IS FOUR STRAIGHT-LINE INSTRUCTIONS, NOT A CONVERSION CHAIN. `fild [esp+4]` / `fdivr 5.0f` /
// `fmul [esi+0xb4]` / `fstp [esi+0xb4]` is exactly `field * (5.0f / (float)n)` with the complex
// sub-expression evaluated first -- VC6's normal order, and the twin writes it the same way round.
//
// `n` IS A LOCAL, NOT A RE-READ. The OG loads the renderer counter ONCE (`mov eax,[eax+4d0h]`), compares
// it, and stores it to the stack slot that the entry `push ecx` allocated -- one 4-byte local, which is
// also what the int-to-float conversion needs in memory. (The twin's decompile shows two reads; the PC
// listing shows one load, and the listing is what governs.)
//
// 5.0f is the POOLED constant g_five530930 @0x00530930, not a fresh literal -- the OG's `fdivr` takes a
// memory operand and PoolConstants.h already owns that address.
void cBoulderSpitter::InitialiseObject()
{
    if (!m_State.flag23) {
        m_model = cModel::Read("game data\\common\\effects\\explosions\\models\\rock2.md2", 1, 0, 0);
        int n = gpRenderer->m_detailLevel;
        if (n < 5)
            m_init.m_spawnInterval = m_init.m_spawnInterval * (5.0f / (float)n);
    }
    cObject::InitialiseObject();   // 0x004a2f10
    m_timer = 0;
    m_nextSpawn = 0;
}

// [inferred] The whole-number twin of cRandomWrapper::GetCriticalRandFloat: 0 while the race's random stream is off.
static inline unsigned int CriticalRandInt(cRandomWrapper *random)
{
    if (random->m_randomEnabled == 0)
        return 0;
    return random->b0.Rand();
}

// [inferred] 0 up to `scale`, 0 while the stream is off. PS2 UpdateObject 0x36c6a0 loads the scale before it tests the
// switch, at all three draws. Kept here: as a cRandomWrapper member it changes the code of an unrelated Minifigs.cpp row.
static inline float CriticalRandFloat(float scale, cRandomWrapper *random)
{
    if (random->m_randomEnabled == 0)
        return 0.0f;
    return random->a0.GetScaledRand(scale);
}

// cBoulderSpitter::UpdateObject(float)  (OG 0x0046f840, 0x1d8; PS2 0x0036c6a0) -- when the time is up, throw a boulder at a
// random spot in the circle around the target and draw the time to the next one (one in four follows after half a second).
// Residual: the operand order of one multiplication in a random draw.
int cBoulderSpitter::UpdateObject(float dt)
{
    m_timer += cAtomPhysics::PhysicsDeltaMS;
    if (m_timer >= m_nextSpawn && cRandomWrapper::GetRandomWrapper()->m_randomEnabled) {
        m_timer -= m_nextSpawn;
        if ((CriticalRandInt(cRandomWrapper::GetRandomWrapper()) & 3) == 0) {
            m_nextSpawn = 500.0f;
        } else {
            m_nextSpawn = (CriticalRandFloat(m_init.m_spawnInterval, cRandomWrapper::GetRandomWrapper()) + m_init.m_spawnInterval * 0.5f) * 1000.0f;
        }
        float angle = CriticalRandFloat(PI + PI, cRandomWrapper::GetRandomWrapper());
        float radius = CriticalRandFloat(m_init.m_unk50[0], cRandomWrapper::GetRandomWrapper());
        Vector pos = m_init.m_direction;
        pos.x += radius * (float)Sin(angle);
        pos.z += radius * (float)Cos(angle);
        gTheGameManager.m_effectsMgr->explosion->InitiateVolanicBoulder(pos, m_init.m_unk50[1], m_init.m_unk50[2], m_model);
    }
    return 0;
}

// cBoulderSpitter::ShutDownObject()  (OG 0x0046fa20, 0x25 bytes; slot 7; PS2 0x0036c950) — run the cObject
// base teardown, then delete the spitter's cached model (@+0xc0) via the model tracker and null the slot.
void cBoulderSpitter::ShutDownObject()
{
    cObject::ShutDownObject();   // 0x004a2fe0 (real base teardown)
    gModelTracker.DeleteModel(m_model);
    m_model = 0;
}

// cRegisterBoulderSpitter::cRegisterBoulderSpitter()  (OG 0x0046fa60, 0x1a bytes; `ret` at 0x0046fa79,
// then SIX `90` before cRegisterBoulderSpitter::MakeGameObj at 0x0046fa80 -- the +0x20 spacing.)
// ORACLE: LR2.MAP 8786 places gRegisterBoulderSpitter in `Boulder Spitter.cpp`, this TU; the .bss line at
// 24190 gives the object 0x1c bytes, exactly sizeof(cClassRegistration).
//
// The thirteenth instance of the 0x1a registration idiom, and the FOURTH in the absolute-addressing
// encoding: `b9 <imm32>` receiver (5B) + `c7 05 <abs32> <imm32>` store (10B). 5+5+5+10+1 == 0x1a, the same
// total as the `c7 06` register-form variants.
//
// The pushed literal is at 0x00547394 and READS "cBoulderSpitter".
// **The match cannot confirm the string: the push operand is a masked reloc.**
//
// **PUSH-ENCODING CORRECTION (this tick): the factory at +0x20 pushes the 0xc4 object size as
// `68 c4 00 00 00` -- the FULL imm32 form -- not `6a c4`. The short `6a imm8` form sign-extends, so it only
// encodes 0x00..0x7f; 0xc4 would become 0xffffffc4. The vein's note "6a imm8 when it fits a byte" is wrong
// as written: the cut-off is the SIGNED byte range, which is why cSkyBox's 0x5c got `6a 5c` and both this
// 0xc4 and cThePits' 0xb4 did not.**

inline cRegisterBoulderSpitter::cRegisterBoulderSpitter()
    : cClassRegistration((char *)"cBoulderSpitter")
{
}

cRegisterBoulderSpitter gRegisterBoulderSpitter;    // 0x00571c40
cClassRegistration *pRegisterBoulderSpitter = &gRegisterBoulderSpitter;   // 0x00547358
