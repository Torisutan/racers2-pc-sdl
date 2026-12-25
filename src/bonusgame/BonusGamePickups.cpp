// Bonus Game Pickups.cpp — cBonusPickup (the collectible object). See include/BonusGamePickups.h for the PS2
// oracle map + field layout. Backend base. The manager (Bonus Games Common.cpp) drives these via ProcessPickup.

#include "BonusGamePickups.h"
#include "PortableMaths.h"
#include "WeaponsManager.h"   // g_weaponsManager @0x005544a4 -- Render's draw receiver
#include "GameControl.h"   // gTheGameManager -- owns the sub-manager pointers (split-variable fix)
#include "MathsConstants.h"
#include "MiniFigConstants.h"

// **NAME NOW ATTESTED 2026-08-13 -- this view is cObject::IsVisible().** The PS2 twin of
// cWeaponPickup::Render (Weapon Pickups.cpp) calls 0x004aa540 as `IsVisible__7cObjectFv`, so the guess
// below is resolved and the canonical declaration now lives in include/Object.h as `int IsVisible();`.
// The local `cBPVisGate` view is LEFT IN PLACE deliberately: renaming it here is byte-neutral but touches a
// byte-DONE golden's source for no gain, so it is recorded rather than churned. Use cObject::IsVisible in
// new work.
// 0x004aa540 [name was INFERRED when written -- the address was always certain]. cObject's per-frame
// visibility/LOD gate: it takes a distance through 0x004ba370, compares against the fade and cull
// thresholds, runs a frustum/occlusion test (0x004aa730), writes the resulting fade factor into the render
// object at +0x48 -> +0xc0, and returns 1 when the object should be drawn. 491 bytes of FP -- CALLED here,
// never reconstructed. It is a cObject method: it sits immediately after cObject::DeleteRenderObject
// 0x004aa530 in the same cluster. Cast-only TU view rather than a cObject spine change.

// cBonusPickup::Render()  (OG 0x00496140, 0x1a bytes) -- draw the pickup, but only when the shared cObject
// visibility/LOD gate says it is on screen; the actual draw is delegated to the weapons manager.
//
// SIZE VERIFIED before matching: the row carried a pc_size while ALSO saying "function end not determined",
// so it was re-derived -- the body ends on `ret` at 0x00496159 and 0x0049615a..0x0049615f is `90` padding,
// giving exactly 0x1a.
//
// BRANCH-ARM ORDER: the OG's `test eax,eax / jz` falls through into the draw, so the gate is written as a
// plain positive `if`.
void cBonusPickup::Render()
{
    if (IsVisible())
        gTheGameManager.m_weaponsMgr->RenderBonusPickup(this);
}

// cBonusPickup::UpdatePhysics()  (OG 0x004961b0, 0x95; vtable slot 11 via the @88@ thunk 0x004964b0)
// -- run the standard mobile-physics step, then KEEP THE PICKUP INSIDE THE TERRAIN with a 3.0f margin:
// clamp x against Pmin.x/Pmax.x and z against Pmin.z/Pmax.z. Returns whatever the base step returned.
//
// SIZE 0x95 MEASURED FROM THE BYTES: three separate `c3` exits, the last at 0x00496244, then eleven 90s
// before SetState at 0x00496250.
//
// **THE FIELD OFFSETS ARE CONFIRMED BY InitialiseObject ABOVE, NOT ASSUMED.** That function caches
// `*(Vector *)(tp + 0x1ac) = ter->GetPmin()` and `*(Vector *)(tp + 0x1b8) = ter->GetPmax()`, so +0x1ac
// and +0x1b4 are Pmin.x/.z and +0x1b8/+0x1c0 are Pmax.x/.z -- exactly the four the OG reads here. The
// clamped +0x78/+0x80 are .x and .z of the same Vector StateActive copies whole from this+0x78.
//
// TWO if/else-if PAIRS, not four ifs: each `fstp st(0)` on the not-taken side is the compiler dropping
// the computed bound, and the low test jumps straight past the high test. The x pair merges into the z
// block; the z pair has its own `ret` in each arm, which is why the OG has three epilogues.
//
// The base call is `cMobilePhysics::StandardUpdatePhysics()` 0x004a67b0 (attested, declared in
// MobilePhysics.h). Writing it as a qualified BASE call rather than a hand-built +0x58 view is what
// makes MSVC emit the OG's `lea ecx,[esi+0x58]` by itself.
int cBonusPickup::UpdatePhysics()
{
    int r = cMobilePhysics::StandardUpdatePhysics();

    if (m_terrainMin.x + 3.0f > pos.x)
        pos.x = m_terrainMin.x + 3.0f;
    else if (m_terrainMax.x - 3.0f < pos.x)
        pos.x = m_terrainMax.x - 3.0f;

    if (m_terrainMin.z + 3.0f > pos.z)
        pos.z = m_terrainMin.z + 3.0f;
    else if (m_terrainMax.z - 3.0f < pos.z)
        pos.z = m_terrainMax.z - 3.0f;

    return r;
}

// cBonusPickup::ShutDownObject()  (OG 0x00495e80, 0x25; slot 7) -- run the cGeneralMobile base teardown, stop
// the effect sub-object (@+0x184, slot 7), then scalar-delete it if present.
void cBonusPickup::ShutDownObject()
{
    cGeneralMobile::ShutDownObject();   // cGeneralMobile::ShutDownObject PC 0x004bcef0 / PS2 0x00303760
    m_spawn->ShutDownObject();   // cObject slot 7 = ShutDownObject
    if (m_spawn != 0)
        delete m_spawn;     // virtual: `push 1; call [vt+0]`
}

// The two getters in this .obj are the header accessors StateInAir calls: 0x00496120 (+0xa4, folded with
// cMobilePhysics::GetpParentPhysics) and 0x00496130 (+0x64).

// cBonusPickup::IgnoreRacerCollision()  (OG 0x00496430, 0x1c; PS2 IgnoreRacerCollision__12cBonusPickupFv
// @0x003135B0, 0x28) -- true while the just-dropped pickup is still in its grace window, i.e. while the
// +0x190 timer SetState primed to 2.0f is above zero. Compares against the shared 0.0f pool constant.
//
// ⛔⛔ **RENAMED FROM THE INVENTED `CanCollect` AT t320.** The row carried the tag
// `[inferred: not in LR2.MAP]` and the .cpp said "Local name (inlined on PS2)" -- BOTH FALSE. The name is
// in LR2.MAP, in this very compiland, and this header's own line 5 already listed it; it had simply never
// been joined to an address. **AN "IT IS NOT IN THE ORACLE" VERDICT EXPIRES** [[ours-name-is-a-search-claim]].
//
// FOUR AGREEING SIGNALS: (1) PS2 orders SetState 0x003130F0 -> IgnoreRacerCollision 0x003135B0 ->
// MakeGameObj 0x003135E0 and PC orders SetState 0x00496250 -> THIS 0x00496430 -> MakeGameObj 0x00496450 --
// exact positional correspondence. (2) After t319 banked PreventCollisionImpulse this was the ONLY unrowed
// real function in the compiland's PS2 size table, and this was the only row in it carrying an invented
// name -- an elimination over a closed set. (3) PS2 0x28 -> PC 0x1c is ratio 0.7, in band. (4) **THE CALL
// SITES' POLARITY**: every caller writes `if (pickup->IgnoreRacerCollision() == 0) { ...collect... }`,
// which reads correctly as "if we are not ignoring racer collisions, collect it" and reads backwards as
// "if it cannot be collected, collect it". The old name made every call site say the opposite of itself.
int cBonusPickup::IgnoreRacerCollision()
{
    if (collectTimer > 0.0f) {
        return 1;
    }
    return 0;
}

// cBonusPickup::~cBonusPickup()  (OG 0x00495b70, 0x12 bytes) — restore both vtables (primary 0x005344e0
// @+0, secondary 0x00534490 @+0x58) then tail-call (jmp) the cGeneralMobile base dtor 0x004bcea0.
// VC6 keeps it out-of-line so the ??_G thunk emits a real masked-reloc CALL.
// The body is EMPTY on purpose: MSVC generates both vptr restores (0x005344e0 @+0, 0x00534490 @+0x58) and
// the tail-jmp to ~cGeneralMobile 0x004bcea0 from the class shape, and derives ??_G (0x00495b50) plus the
// adjustor{88} thunk (0x004964c0) from this one definition. VC6 keeps it out-of-line so ??_G
// emits a real masked-reloc CALL.
cBonusPickup::~cBonusPickup()
{
}

// cBonusPickup::cBonusPickup(sInitGeneralMobile *)  (OG 0x00495b10, 0x3a) -- NAME ATTESTED by LR2.MAP
// (`__ct__12cBonusPickupFP18sInitGeneralMobile`, Bonus Game Pickups.cpp), which also corrected the
// header's invented `sInitBonusPickup &`. Extent from the bytes: `c2 04 00` ends at 0x00495b49, then
// six 90s before ??_G at 0x00495b50.
//
// Category 0xa is the eObjType tag, built into a stack temp and passed BY VALUE:
// `push ecx` reserves the outgoing slot, `mov ecx,esp` points at it, `push 0xa`, `call 0x00401410`.
// That idiom is reachable here ONLY because include/Object.h already carries eObjType's DECLARED-ONLY
// copy constructor (added at 20d and gated tree-wide).
//
// `mov eax,esi` before the ret is the constructor returning `this` (the t281 tell), not a value.
cBonusPickup::cBonusPickup(sInitGeneralMobile *init)
    : cGeneralMobile(0xa, init)
{
    state = 0;
    m_spawn = 0;
}

// cBonusPickup::~cBonusPickup() [scalar deleting destructor]  (OG 0x00495b50, 0x1e bytes) — MSVC ??_G thunk
// (vtable slot 0): run ~cBonusPickup() (RealDtor 0x00495b70), then operator delete(this) iff the deleting
// flag (hidden arg bit0) is set.

// cBonusPickup::UpdateObject(float)  (OG 0x00495eb0, 0x3a bytes; PS2 0x00312c50) -- vtable slot 6: run the
// state handler for the pickup's current state and report whether it did anything.
//
// A SWITCH, not an if-chain: the OG dispatches with `dec eax / jz`, `sub eax,2 / jz`, `dec eax / jz` --
// the documented decrement-and-test signature MSVC emits for a switch over small values. States 1 and 4
// share one target and state 3 has its own, so the source shares a case label rather than duplicating.
//
// SIZE RE-DERIVED: the last `ret 4` ends at 0x00495eea, padding 0x00495eea..0x00495eef, next function at
// 0x00495ef0 -- exactly 0x3a.
int cBonusPickup::UpdateObject(float dt)
{
    switch (state) {
    case 1:
    case 4:
        StateActive(dt);
        return 1;
    case 3:
        StateInAir(dt);
        return 1;
    }
    return 0;
}

#include "FileName.h"            // sFileName (0x80 = the rep movsd count of 32 dwords)
#include "InitGeneralMobile.h"   // sInitGeneralMobile -- myGenMobInit's type
#include "CollisionSystem.h"      // cCollisionSystem::DisableCollisions 0x004b9830
#include "GenMobile.h"            // cGeneralMobile::InitialiseObject 0x004bced0 (the base)
#include "BonusGames.h"           // cBonusGameManager::modelPath (+0xdc)
#include "RaceData.h"             // gpRaceData @0x0053e3c0 -> m_terrain (+0x48)
#include "Terrain2.h"             // cTerrain2::GetPmin 0x004c4140 / GetPmax 0x004c41a0

// g_bonusOwner5544b4: storage is a cGameManager member -- reached as gTheGameManager.<member> (split-variable fix 2026-12-04)

// myGenMobInit (LR2.MAP: object, local, Bonus Game Pickups.cpp; 0xf0 bytes) -- the descriptor of the
// pickup's visible spawn mobile. InitialiseObject fills in the model file before each use. The compiler
// emits its start-up initializer 0x00495ba0 (jump thunk 0x00495b90); the values are read off that body.
static sInitGeneralMobile myGenMobInit(   // 0x005780e0
    sInitCObject(2),
    sInitMobilePhysics(
        sInitAtomPhysics(Vector(0.0f, 0.0f, 0.0f), Quaternion(Vector(0.0f, 0.0f, 0.0f), 1.0f), 0.5f, 0.5f, 0),
        1.0f, MatDiag(1.0f, 1.0f, 1.0f)),
    "");


// cBonusPickup::InitialiseObject()  (OG 0x00495d30, 0x150 bytes) -- when the 0x800000 object flag is
// CLEAR, publish the pickup's directory name into a global, allocate and construct the spawn object,
// flag it, and place it from this+0x58's reported position raised by 0.5. Then, unconditionally, disable
// the spawn's collisions, clear the four state fields, run the cGeneralMobile base, and cache the
// terrain's Pmin/Pmax into +0x1ac/+0x1b8.
//
// SIZE 0x150 CONFIRMED 16v (bare `c3` at 0x00495e7f, `add esp,0x8c` balancing the head). The `jnz` at
// 0x00495d46 targets 0x00495de8, so the GATE covers only the first block.
//
// sFileName is 0x80 bytes, which is exactly the `mov ecx,32; rep movsd` count -- the struct size
// confirms the copy rather than being assumed. The local's type is [inferred]: sFileName(const char*) and
// sDirectoryName(const char*) are one folded body (0x004a2320); sFileName is the member's type.
void cBonusPickup::InitialiseObject()
{
    if (!m_State.flag23) {
        sFileName file(gTheGameManager.m_bonusGameMgr->modelPath);
        myGenMobInit.modelFile = file;

        // 0x004bce10 = cGeneralMobile(eObjType, sInitGeneralMobile*) (PS2 __ct__14cGeneralMobileF8eObjTypeP18sInitGeneralMobile);
        // the old "0x004cce10" stand-in address was a typo (that is mid-function). The argument is
        // &myGenMobInit (0x005780e0), the object's base.
        m_spawn = new cGeneralMobile(8, &myGenMobInit);

        m_spawn->m_State.SetFlag22(1);

        // The node is spelled INLINE at both call sites, not held in a local: the OG re-establishes
        // `mov ecx,esi` AND re-reads the vtable `mov edx,[esi]` before each of the two vcalls.
        Vector v = *GetPosition();     // THREE INTEGER MOVS in the OG -- a struct copy, not component-wise
        v.y = v.y + 0.5f;
        SetPosition(v);
    }

    m_spawn->InitialiseObject();   // cObject slot 4 = InitialiseObject
    cCollisionSystem::DisableCollisions(m_spawn->m_collObj);

    m_stateTimer = 0;
    collectTimer = 0;
    m_bobPhase = 0;
    state = 0;

    cGeneralMobile::InitialiseObject();

    cTerrain2 *ter = (cTerrain2 *)gpRaceData->m_terrain;   // the cLegoTerrain registers itself there
    // Both returns go through ONE reused sret temp, as the OG does (`lea eax,[esp+0x10]; push eax`).
    m_terrainMin = ter->GetPmin();
    m_terrainMax = ter->GetPmax();
}

// ---------------------------------------------------------------------------------------------------
// cBonusPickup::StateActive(float)  (OG 0x00495ef0, 0xfa; PS2 StateActive @0x00312cc0) -- the per-frame
// behaviour of a pickup lying in the world waiting to be picked up: run the collect window down, advance
// two independent wrap-around phases, and bob the spawn object on the second of them.
//
// SIZE 0xfa VERIFIED FROM THE BYTES: `ret 4` (c2 04 00) ends at 0x00495fe9, 0x00495fea..0x00495fef is
// `90` padding, next function (StateInAir) at 0x00495ff0. The `ret 4` also confirms the single float
// argument, matching the vtable-slot-6 dispatcher UpdateObject above that calls it.
//
// THE TWIN IS cWeaponPickup::UpdateFloatingBrick (src/weapons/WeaponPickups.cpp, 92.5%): same bob shape --
// phase += dt, sin(phase * rate) * 0.2f added to a position's y, then pushed into the spawn sub-object
// through ITS +0x58 node, slot 8. Everything below that is shared with that twin was taken from it
// rather than re-derived: `dt + member` (not `member + dt`) for the phase sums, `sin(...) * k + pos.y`
// for the bob, and a whole-Vector copy (THREE INTEGER MOVS in the OG) rather than component-wise.
//
// THE SINE ARGUMENT IS SELF-CONFIRMING. 0x005781f0 is a file-scope float with exactly two references in
// the whole binary: a dynamic initializer at 0x00495ac0 that computes `1.0f / 0.75f` (fld [0x0052f2d0]
// = 1.0f; fdiv [0x00534480] = 0.75f; fstp), and the read here. 0.75f is the SAME constant the +0x18c
// phase wraps against three lines earlier, so the argument is 2 * PI * phase / period -- exactly one
// sine cycle per wrap. That agreement is what makes the reconstruction of this expression evidence
// rather than a plausible arrangement of three constants.
//
// CONSTANTS READ FROM .rdata this tick: 0x00534470 = 3.14159274f (PI), 0x00534480 = 0.75f,
// 0x00534484 = 0.2f -- all three in this TU's own pool immediately before its vtable at 0x00534490;
// 0x0052fae0 = 0.05f is the shared pool object already named g_pt05_52fae0 elsewhere.
//
// *** NEW LEVER, MEASURED HERE -- fcom/fst ORDER TELLS A LITERAL FROM A NAMED extern const. ***
// The OG's two wrap blocks are the SAME source shape yet emit in different orders:
//     +0x188 block:  fadd ; fcom K ; fst member      (compare hoisted ABOVE the store)
//     +0x18c block:  fadd ; fst member ; fcom K      (compare PINNED BELOW the store)
// Written with literals both blocks come out compare-first and the body parks at 98.5% with the ONE
// fcom misplaced. Writing the +0x18c constant as a NAMED `extern const float` -- a memory operand whose
// value VC6 cannot see -- pins its load after the store to the member and the body goes BYTE-IDENTICAL.
// So the ordering is not scheduler noise: it is a readable signal that one constant was a literal in the
// source and the other was a named object. `extern float` (non-const) scores identically, but const is
// the model kept, because 0x00534480 lives in .rdata (read-only) and because it is what explains the
// dynamic initializer: `1.0f / 0.75f` written with two literals folds at compile time, whereas
// `1.0f / g_bpBobPeriod` against a declared-elsewhere const cannot -- which is exactly why 0x00495ac0
// exists as a RUNTIME divide at all. The literal/named split is corroborated a third way: the compare
// constants are pool-shared 0.05f versus TU-local 0.75f.
//
// `collectTimer = 0.0f` is the counter-example that keeps the lever honest -- the OG stores it with
// `mov dword ptr [esi+0x190],0`, the fold only a LITERAL produces, so that one is written as a literal.
//
// `fadd st0,st0` is VC6's fold of `* 2.0f`; `fsin` is the /Oi intrinsic, one instruction with no
// argument reduction, exactly as in the byte-matched cSea/cTriggerManager/cWeaponStealth bodies.
//
// THE `rate` LOCAL IS LOAD-BEARING, worth 92.4% -> 98.5%. VC6 canonicalises a flat three-term product:
// `PI * g * phase` and `PI * phase * g` BOTH emit `fld PI ; fmul [esi+0x18c] ; fmul [g]`, putting the
// reg-based operand second no matter how the source is spelled, so the OG's `fld PI ; fmul [g] ; fmul
// [esi+0x18c]` is NOT reachable from any one-expression form. Splitting the constant-times-global pair
// into its own local reproduces it exactly. Likewise `ang + ang`, not `* 2.0f`: VC6 reassociates the
// flat product and folds PI * 2.0f into a single pooled constant, losing the OG's `fadd st0,st0`.
#include <math.h>

// 0x005781f0 = 1.0f / 0.75f, produced by the dynamic initializer at 0x00495ac0 (thunk 0x00495ab0) and
// read only here -- two references in the entire binary. [LOCAL NAMES -- no oracle symbols; the two
// initializers at 0x00495ac0/0x00495af0 are not reconstructed yet.]
// DEFINED here, not declared. The oracle carries `__sinit_Bonus Game Pickups.cpp`, so this TU really
// does have dynamic initializers, and 0x00495ac0 is the first of them: `fld [1.0f]; fdiv [0x00534480];
// fstp [0x005781f0]`. A `const float` object is what makes that a RUNTIME divide -- between two
// literals VC6 would fold it and no initializer would exist. The declaration order below is the
// initializer order in .text (bob 0x00495ac0 before air 0x00495af0).
const float g_bpBobPeriod = 0.75f;                    // 0x00534480
float g_bpInvBobPeriod = 1.0f / g_bpBobPeriod;        // 0x005781f0, dynamic init 0x00495ac0
const float g_bpBobHeight = 0.2f;                     // 0x00534484  [inferred]
// CORRECTED 03.12.2026 by reloc_target_check: the OG's `rate` is `fld [0x00534470] (PI); fmul
// [0x005781f0]`. The old `3.141593f * g_bpInvBobPeriod` was byte-identical under the masked relocs but put
// the operands SWAPPED (fld inv; fmul PI). A literal always goes second in VC6, so the PI loaded FIRST is a
// named object (this TU's pool copy), and VC6 emits `a * b` as `fld b; fmul a` here -- hence the order.
// g_pi_534470 (0x00534470 = 3.14159274f, this TU's .rdata) is declared in BonusGamePickups.h.

void cBonusPickup::StateActive(float dt)
{
    if (collectTimer > 0.0f) {
        collectTimer = collectTimer - dt;
        if (collectTimer < 0.0f) {
            collectTimer = 0.0f;
            SetState(1, 0, 0);
        }
    }

    m_stateTimer = dt + m_stateTimer;
    if (m_stateTimer > 0.05f)
        m_stateTimer = m_stateTimer - 0.05f;

    m_bobPhase = dt + m_bobPhase;
    if (m_bobPhase > g_bpBobPeriod)
        m_bobPhase = m_bobPhase - g_bpBobPeriod;

    Vector bobPos = pos;
    float rate = g_bpInvBobPeriod * PI;
    float ang = rate * m_bobPhase;
    bobPos.y = (float)Sin(ang + ang) * g_bpBobHeight + bobPos.y;
    m_spawn->SetPosition(bobPos);
}

// ---------------------------------------------------------------------------------------------------
// cBonusPickup::StateInAir(float)  (OG 0x00495ff0, 0x126; PS2 StateInAir @0x00312e10) -- the sibling of
// StateActive above and the other half of UpdateObject's dispatch: state 3, the launched state that
// SetState(3) seeds with spawnPos/spawnVel. Fly the pickup along a lobbed arc for one air-time, then
// land it: drop back to state 0 and burst hot fragments where it hit.
//
// SIZE 0x126 VERIFIED FROM THE BYTES: two epilogues, and the later `c2 04 00` ends at 0x00496115 with
// `90` padding 0x00496116..0x0049611f before the folded getter at 0x00496120. `ret 4` on both arms
// confirms the single float argument.
//
// THE PROGRESS VARIABLE IS SELF-CONFIRMING, THE SAME WAY StateActive's BOB RATE WAS. 0x005780d0 has
// exactly two references in the binary: the dynamic initializer at 0x00495af0 computing
// `1.0f / [0x00534488]`, and the read here. 0x00534488 is the SAME constant this body compares the
// air timer against, so `t = timer * g_bpInvAirTime` is the timer NORMALISED to 0..1 over the air time
// -- which is exactly what makes `sin(t * PI)` a half-sine, i.e. a lob that starts and ends at zero
// height. Reading the constants alone would not have shown that; the shared object does.
//
// THE t283 LEVER PREDICTED THIS BODY'S FIRST BLOCK. The OG emits `fadd ; fst member ; fcom K` -- store
// BEFORE compare -- which is the signature of a NAMED `extern const float`, not a literal, so the air
// time is written as `g_bpAirTime` and not as `1.0f`. (StateActive's 0.05f block, a literal, emits
// compare-first.) Second independent confirmation: `1.0f / 1.0f` between two literals would fold at
// compile time and the dynamic initializer at 0x00495af0 would not exist at all.
//
// ARGUMENT ORDER IS THE IDENTIFICATION. The landed arm's pushes are, right-to-left, 1.0f / a 4-byte
// in-place-constructed temp / 0x50 / 3.0f / 0.75f / a Vector* -- exactly
// `InitiateHotFragments(const Vector &, float, float, int, cBGRA, float)`, whose PC address
// 0x00473fb0 is already byte-DONE in src/explosion. The colour is written as a plain 0xffff00: the implicit
// conversion calls cBGRA(int) 0x00474280 straight on the outgoing argument (`push ecx; mov ecx,esp`), as in
// cExplosionManager::Initiate 0x004741d0.
#include "Explosion.h"
#include "GameControl.h"   // cGameManager + gTheGameManager @0x005543f8 (OBJECT, not a pointer)

#include "EffectsManager.h"

// The landed arm reaches the explosion manager through two header accessors, which retail calls out of line
// (0x00496120, 0x00496130: the copies behind this function). Their names are [inferred].

// 0x00534488 = 1.0f, the air time; 0x005780d0 = 1.0f / it, from the dynamic initializer at 0x00495af0
// (thunk 0x00495ae0). [LOCAL NAMES -- no oracle symbols.]
const float g_bpAirTime = 1.0f;                  // 0x00534488
float g_bpInvAirTime = 1.0f / g_bpAirTime;       // 0x005780d0, dynamic init 0x00495af0
const float g_bpAirHeight = 3.0f;                // 0x0053448c  [inferred]

void cBonusPickup::StateInAir(float dt)
{
    m_stateTimer += dt;
    if (m_stateTimer > g_bpAirTime) {
        SetState(0, 0, 0);
        gTheGameManager.GetEffectsManager()->GetExplosionManager()
            ->InitiateHotFragments(
                *m_spawn->GetPosition(),
                0.75f, 3.0f, 0x50, 0xffff00, 1.0f);
        return;
    }

    float t = m_stateTimer * g_bpInvAirTime;

    Vector position = spawnPos;
    Vector vel = spawnVel;
    vel *= t;
    vel.y += (float)Sin(t * PI) * g_bpAirHeight;
    position += vel;

    m_spawn->SetPosition(position);
}

// ---------------------------------------------------------------------------------------------------
// cBonusPickup::SetState(int, Vector *, Vector *)  (OG 0x00496250, 0x1c8; PS2
// SetState__12cBonusPickupFiP6VectorP6Vector) -- the state machine every other method in this file
// drives. Each arm moves the visibility flag on the pickup AND on its spawn sub-object, toggles the
// collision object, and state 3 additionally seeds the launch vectors.
//
// SIZE 0x1c8 MEASURED FROM THE BYTES: the second `ret 0xc` ends at 0x00496417, and 0x00496418 is DATA
// -- the five-entry JUMP TABLE, which is why the gap map showed a hole there. The table is NOT part of
// the function extent. `ret 0xc` confirms three dword arguments.
//
// **A REAL JUMP-TABLE SWITCH, and the table decides the case labels, not guesswork**:
//   0x00496418: 0x00496268, 0x004962c4, 0x00496268, 0x004962f6, 0x004963af
// so cases 0 and 2 SHARE an arm, and `cmp edi,4 / ja` sends everything above 4 to the bare tail.
//
// THE FLAG BLOCK IS THE 32e REDUNDANT CONSTRUCT, and the spellings are TRANSPLANTED from the
// byte-matched cWeaponPickup::SetStatus (src/weapons/WeaponPickups.cpp) rather than re-derived:
// the outer tests are opposite (`!= 8` to set, `!= 0` to clear) but **the inner re-test is `== 0` in
// BOTH forms**, so the dead `or 0x2000000` is always the "bit came out CLEAR" branch.
//
// ⚠ THE COLLISION OBJECT IS **NOT** HOISTED HERE. The OG re-loads [esi+0x60] inside each arm
// (0x00496298, 0x004962e8, 0x0049637a, 0x004963d9), which is what an inline expression produces; the
// weapon twin's note records the opposite tell -- a `mov ebp,[esi+0x60]` above the dispatch is what a
// local declared before the switch produces. Same family, opposite evidence, so read it per function.
//
// The 0x2 flag has NO inner re-test in either direction, and 0x00496403 stores 2.0f to the collect
// timer as a folded immediate (`c7 86 90 01 00 00 00 00 00 40`), the literal tell.
void cBonusPickup::SetState(int newState, Vector *origin, Vector *target)
{
    switch (newState) {
    case 0:
    case 2: {
        m_State.SetSleepingRender(1);
        m_State.SetFlag1(1);
        cCollisionSystem::DisableCollisions(m_collObj);
        m_spawn->m_State.SetSleepingRender(1);
        break;
    }

    case 1: {
        m_State.SetSleepingRender(0);
        m_State.SetFlag1(0);
        cCollisionSystem::EnableCollisions(m_collObj);
        m_spawn->m_State.SetSleepingRender(0);
        break;
    }

    case 3: {
        spawnPos = *origin;
        spawnVel = *target;
        Vector *position = &spawnPos;
        Vector *vel = &spawnVel;
        vel->x = vel->x - position->x;
        vel->y = vel->y - position->y;
        vel->z = vel->z - position->z;
        m_State.SetSleepingRender(1);
        m_State.SetFlag1(1);
        cCollisionSystem::DisableCollisions(m_collObj);
        m_spawn->m_State.SetSleepingRender(0);
        break;
    }

    case 4: {
        m_State.SetSleepingRender(1);
        m_State.SetFlag1(0);
        cCollisionSystem::EnableCollisions(m_collObj);
        m_spawn->m_State.SetSleepingRender(0);
        collectTimer = 2.0f;
        break;
    }
    }

    state = newState;
}

// ---------------------------------------------------------------------------------------------------
#include "String24.h"
#include "LegoObjectMessages.h"   // LRMSG_* message-name globals

// cBonusPickup::PreventCollisionImpulse(cCollisionInfo*)
//   (OG 0x00496160, 0x49; PS2 PreventCollisionImpulse__12cBonusPickupFP14cCollisionInfo @0x00312FB0, 0x80)
//
// IDENTIFIED t319 by four agreeing signals: `ret 4` = ONE stack arg, matching the oracle signature; two
// explicit return arms (`mov eax,1` / `xor eax,eax`) so the return is int; the `-0x58` secondary-base
// adjustment that this class's MI layout implies; and it sits between Render 0x00496140 and UpdatePhysics
// 0x004961b0 exactly as LR2.MAP orders the PS2 bodies. PS2 0x80 -> PC 0x49 is ratio 0.57, this TU's band.
//
// SIZE 0x49 MEASURED FROM THE BYTES: the second `ret 4` ends at 0x004961a9, then 90-padding.
//
// Of the two colliding bodies take the owner that is NOT this pickup; only if that owner's physics body
// is mobile (cAtomPhysics slot 0 IsMobile on cObject::m_physics), send it HIT A BONUS PICKUP and refuse the
// impulse. `this` is the +0x58 subobject (slot-13 override), so the retail `-0x58`s are `this` as the pickup.
//
// ⚠⚠ **ORDER DIFFERS FROM THE CORKSCREW TWIN, WHICH NOTIFIES FIRST AND GATES SECOND.** This one gates
// first (the Icespikes order). Read off the operands -- `call [edx]` precedes `call [eax+0x3c]` -- not
// assumed from whichever sibling was nearest.
//
int cBonusPickup::PreventCollisionImpulse(cCollisionInfo *info)
{
    cObject *other = info->bodyA->m_owner;
    if (this == other)
        other = info->bodyB->m_owner;

    if (other->m_physics->IsMobile(0)) {
        other->ProcessMessage(LRMSG_HitBonusPickup, this);
        return 1;
    }
    return 0;
}
