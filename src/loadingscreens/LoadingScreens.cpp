// Loading Screens.cpp — cLoadingScreensManager (loading-screen overlay/brick animation manager). PS2 twin
// Loading Screens.cpp / cLoadingScreensManager. Backend base. See include/LoadingScreens.h for the anchor.

#include "FloatBits.h"
#include "Timing.h"
#include "LoadingScreens.h"
#include "Overlay.h"          // cOverlay::Free (0x4b2e00) — the overlay array elements
#include "OverlayTextures.h"  // cOverlayTextureManager::RemoveLoadingScreenTextures (0x437770)

// The cOverlayTextureManager singleton End releases its loading-screen textures through. Loaded as
// `mov ecx,[0x554488]`. (Aliased at other TUs as g_overlayTexMgr / g_overlayTexMgr — same slot.)
#include "OverlayTextures.h"   // cOverlayTextureManager + g_overlayTexMgr @0x00554488
#include "GameControl.h"   // gTheGameManager -- owns the sub-manager pointers (split-variable fix)
#include "SecondaryEffectsManager.h"
#include "ScreenFades.h"
#include "MathsConstants.h"
#include "Point.h"   // sPoint { float x, y; } -- the argument type of cOverlay::SetPosition / SetSize
#include "Random.h"
#include "StateHash.h"

// Where the loading bar and the equaliser bricks sit and how big they are, as fractions of the screen.
// LoadingTop moves them all up or down; its name is [inferred].
static const float LoadingTop = 0.0f;                                              // 0x005309b8
static const sPoint LoadingBarPosLeft(0.029296875f, LoadingTop + 0.848958313f);    // 0x0056be80
static const sPoint LoadingBarSizeSides(0.044921875f, 0.125f);                     // 0x0056be60
static const sPoint FirstEqualiserBrickPosition(0.60546875f, LoadingTop + 0.677083313f);   // 0x0056be78
static const sPoint EqualiserBrickSize(0.0625f, 0.0651041642f);                    // 0x0056be68
static const sPoint LoadingWordSize(0.25f, 0.0416666679f);                         // 0x0056be58

// cLoadingScreensManager::cLoadingScreensManager()  (OG 0x004338c0, 0x22 bytes; PS2 0x0036db90) — zero the
// header (@+0=0, @+8/@+0xc=0), set the mode/handle @+4 = -1, and clear the 18-entry cOverlay* array @+0x50
// (a rep-stosd memset). Body-confirmed vs PS2 0x36db90.
cLoadingScreensManager::cLoadingScreensManager()
{
    m_active = 0;
    m_screen = -1;
    m_progress = 0.0f;
    m_elapsed = 0.0f;
    for (int i = 0; i < 18; i++)
        m_overlays[i] = 0;
}

// Empty (LR2.MAP); the linker folded them into 0x00479030.
cLoadingScreensManager::~cLoadingScreensManager()
{
}
void cLoadingScreensManager::Initialise()
{
}
void cLoadingScreensManager::ShutDown()
{
}

// cLoadingScreensManager::End()  (OG 0x004339a0, 0x40 bytes; PS2 0x0036dd40) — reset the state @+0, free
// each live cOverlay in the 18-entry array (walked DOWN from @+0x94, guarded !=0, then cleared), and release
// this loading screen's textures via the cOverlayTextureManager singleton. Body-confirmed vs PS2 0x36dd40.
void cLoadingScreensManager::End()
{
    m_active = 0;
    for (int i = 17; i >= 0; i--) {
        if (m_overlays[i] != 0) {
            m_overlays[i]->Free();
            m_overlays[i] = 0;
        }
    }
    gTheGameManager.m_overlayTextureMgr->RemoveLoadingScreenTextures(m_screen);
}

// cLoadingScreensManager::SetLoadingProgress(float)  (OG 0x00502a10, 0xa bytes, `ret 4` at 0x00502a17 then
// SIX `90`) -- post the 0..1 loading fraction into the field at +8. ORACLE-ATTESTED:
// `SetLoadingProgress__22cLoadingScreensManagerFf` (Loading Screens.cpp), and `Ff` = one float, which
// agrees with `ret 4`.
//
// **THE STORE IS AN INTEGER `mov`, NOT `fld`/`fstp`, AND THAT IS NOT EVIDENCE OF AN INT PARAMETER.** VC6
// at /O2 moves a float through a GP register when the value is only copied and never computed on; the
// oracle's `Ff` is what settles the type. Writing it as a plain float assignment reproduces the pair.
//
// **THIS FUNCTION SITS FAR FROM THE REST OF THE CLASS** (0x00502a10 vs the 0x433640-0x434150 cluster the
// header documents), so it is a different .obj. That does not affect matching -- the matcher resolves by
// symbol -- and the header already declares it here.
void cLoadingScreensManager::SetLoadingProgress(float fraction)
{
    m_progress = fraction;
}

// ---------------------------------------------------------------------------------------------------
// Placed LAST so nothing above this line is affected by the two includes it needs.
#include "Random.h"   // cRandomWrapper -- Begin INLINES the LCG draw rather than calling a Next()
#include "Foyer.h"    // cFadeHost *g_fadeHost @0x005544a0 (fader @+0x58) and char *gpRaceData @0x0053e3c0

// cLoadingScreensManager::Begin(int)  (OG 0x004338f0, 0xa3; PS2 cLoadingScreensManager::Begin(int)) --
// start a loading screen: mark the manager live (@+0 = 1), choose which screen to show, blank the display,
// reset the progress pair and seed the falling-brick animation, then load the screen's textures.
//
// The screen id is -1 ("no session screen") unless the caller opts in, in which case it comes from the
// jump-point session block gpRaceData+0xc -- the same +0xc this tree's foyer code already reads.
//
// **THE FADE IS REACHED THROUGH THE EXISTING cFader/DoFade SPELLING, NOT A NEW ONE.** 0x00478dd0 is
// carried under TWO names in this tree already (include/ScreenFades.h documents the advisory:
// cEffectScreenFades::ScreenFade is the oracle name, cFader::DoFade the older one, and the rename is
// deliberately deferred). Foyer.h already models exactly this access path -- a host pointer at 0x005544a0
// with the fader at +0x58 -- so reusing it adds no third name; inventing a local host view would have
// minted a second symbol for the same global (the type is part of the mangling).
//
// The five-element loop fills THREE parallel arrays -- @+0x14 and @+0x28 both get the random value, @+0x3c
// is zeroed -- through ONE induction variable, which is why the OG addresses them as [esi-0x18], [esi-4]
// and [esi+0x10] off a single pointer. VC6 also flips the counter to count DOWN because the index is used
// for nothing but addressing.
//
// The draw itself is the tree's established inlined-LCG shape (see Random.h and the byte-matched
// cScriptActor::SetNextExpression): state = state*mult + inc, then (mask & state) | bias reinterpreted as
// a float in [1,2), minus 1.0f. The wrapper is re-fetched EVERY iteration -- the OG calls
// GetRandomWrapper inside the loop, so it is not hoisted here either.
void cLoadingScreensManager::Begin(int mode)
{
    m_active = 1;
    // FALL-THROUGH IS THE `!= 0` ARM: the OG emits `cmp eax,ebp / jz <session>`, so a NON-zero argument
    // selects the -1 sentinel and ZERO selects the session screen -- the opposite of the obvious reading.
    if (mode != 0)
        m_screen = -1;
    else
        m_screen = gpRaceData->m_world;

    gTheGameManager.m_secondaryFxMgr->m_effect->ScreenFade(0, 0.0f);

    m_progress = 0.0f;
    m_elapsed = 0.0f;

    // Plain indexed stores: VC6 strength-reduces the three arrays onto ONE pointer itself (the OG's
    // [esi-0x18] / [esi-4] / [esi+0x10]); no hand-written cross-member walk is needed (measured 03.12.2026).
    for (int i = 0; i < 5; i++) {
        float f = cRandomWrapper::GetRandomWrapper()->GetNonCriticalRandFloat();
        m_brickRand[i] = f;
        m_brickPhase[i] = f;
        m_brick3c[i] = 0;
    }

    gTheGameManager.m_overlayTextureMgr->LoadLoadingScreenTextures(m_screen);
    InitialiseOverlays();
}

// ---------------------------------------------------------------------------------------------------
#include "NetworkManager.h"
#include "PS2Network.h"
#include "Renderer.h"        // cRenderer + gpRenderer @0x00549dfc [name oracle-attested]
#include "Camera.h"          // cCamera::Use 0x004ba280
#include "Secondaries.h"     // cSecondaryManager + g_secondaryManager @0x00554470

// Named constants of this file: retail keeps each at an address of its own, plain numbers are shared. Names [inferred].
static const float g_pt68000001_5309bc = 0.68f;   // 0x005309bc
static const float g_pt015625_5309c0 = 0.015625f;   // 0x005309c0
static const float g_pt01171875_5309c4 = 0.01171875f;   // 0x005309c4

// The overlay manager is an OBJECT at 0x00655228, not a pointer to one (the OG sets its receiver with
// `mov ecx,0x655228`, the immediate itself). Re-declared here with the SAME name and type that
// BuilderCommon.h / DemoMode.h already use, so it resolves to the SAME symbol rather than a second one.


// cLoadingScreensManager::Update(int)  (OG 0x004339e0, 0xb2; PS2 Update__22cLoadingScreensManagerFi) --
// pump one frame of the loading screen: advance the brick animation by the elapsed time and, if the
// renderer will take a frame, draw the overlays through it.
//
// **THE FRAME IS THROTTLED TO 1/30 s** -- the literal at 0x005309d0, and a
// gap SHORTER than that returns immediately without advancing anything. Reading the constant's VALUE is
// what identifies the test as a throttle rather than an arbitrary comparison.
//
// **THE ARGUMENT'S ARMS ARE INVERTED FROM THE OBVIOUS READING** (the 41b trap again): `test eax,eax / jz
// <compute>` means a NON-zero argument forces the elapsed time to ZERO -- a "first frame, do not throttle
// and do not advance" flag -- while zero takes the normal timed path.
//
// `now` is duplicated on the x87 stack (`fld st(0)`) because it is used twice: once for the subtraction
// and once for the timestamp store. On the throttled path the surviving copy is popped by a bare
// `fstp st(0)` -- COMPILER STACK CLEANUP, not a source statement.
void cLoadingScreensManager::Update(int noElapsed)
{
    gpNetworkManager->KeepAlive();      // port: DirectPlay had a thread of its own for this
    if (m_active == 0)
        return;

    float now = GetCurrentTimeInSeconds();
    float dt;
    if (noElapsed != 0) {
        dt = 0;
    } else {
        dt = now - m_lastTime;
        if (dt <= 1.0f / 30.0f)
            return;
    }
    m_lastTime = now;
    m_elapsed = dt + m_elapsed;

    UpdateBricks(dt);
    SetOverlayPositions();

    if (gpRenderer->BeginRendering() == 1) {
        gTheGameManager.m_secondaryMgr->m_camera->Use();
        gOverlayManager.RenderOverlay(0);
        gpRenderer->FinishRendering();
        gpRenderer->DisplayBackSurface();
        gpRenderer->EraseBackSurface(7);
    }
}

// ---------------------------------------------------------------------------------------------------

// [inferred] A number between `low` and `high`; both draws of UpdateBricks need it for the operand order.
static inline float RandomRange(float low, float high)
{
    return low + cRandomWrapper::GetRandomWrapper()->GetNonCriticalRandFloat(high - low);
}

// [inferred] fabs on the bits of the float, as the OG does it (`and reg,7fffffffh`).
static inline float BitAbs(float v)
{
    unsigned int bits = (unsigned int)(FloatBits(v)) & 0x7fffffff;
    return BitsToFloat((int32_t)bits);
}

// Port: with "/seed" the race after it gets the same numbers, however many pictures there was time for.
struct cKeepRandom {
    unsigned int seed;
    const int    keep;
    const cRandqfloat  a1;
    const cRandqUINT32 b1;

    cKeepRandom() : seed(0), keep(StateHash_GetSeed(seed)), a1(cRandomWrapper::GetRandomWrapper()->a1), b1(cRandomWrapper::GetRandomWrapper()->b1) {}
    ~cKeepRandom()
    {
        if (keep) {
            cRandomWrapper::GetRandomWrapper()->a1.m_state = a1.m_state;
            cRandomWrapper::GetRandomWrapper()->b1.m_state = b1.m_state;
        }
    }
    cKeepRandom(const cKeepRandom &) = delete;
    cKeepRandom &operator=(const cKeepRandom &) = delete;
};

// cLoadingScreensManager::UpdateBricks(float)  (OG 0x00433aa0, 0x1a9; PS2 0x0036def0) -- a brick that has reached its target
// gets a new one 5 to 20 percent up or down (inwards at the ends) and a speed; the others move towards theirs.
void cLoadingScreensManager::UpdateBricks(float dt)
{
    const cKeepRandom keep;
    for (int i = 0; i < 5; i++) {
        if (m_brickPhase[i] == m_brickRand[i]) {
            float step = RandomRange(0.05f, 0.2f);
            float sign;
            if (m_brickRand[i] > 0.99f)
                sign = -1.0f;
            else if (m_brickRand[i] >= 0.01f && (cRandomWrapper::GetRandomWrapper()->b1.Rand() & 0x1000000))
                sign = -1.0f;
            else
                sign = 1.0f;
            step *= sign;
            m_brickRand[i] += step;
            if (m_brickRand[i] > 1.0f) {
                step += 1.0f - m_brickRand[i];
                m_brickRand[i] = 1.0f;
            } else if (m_brickRand[i] < 0.0f) {
                step -= m_brickRand[i];
                m_brickRand[i] = 0.0f;
            }
            m_brick3c[i] = step / RandomRange(0.05f, 0.2f);
        }
        float move = m_brick3c[i] * dt;
        if (BitAbs(m_brickRand[i] - m_brickPhase[i]) < BitAbs(move))
            m_brickPhase[i] = m_brickRand[i];
        else
            m_brickPhase[i] += move;
    }
}

// cLoadingScreensManager::SetOverlayPositions()  (OG 0x00433fc0, 0xa0; PS2
// cLoadingScreensManager::SetOverlayPositions()) -- lay out the loading bar and its five bricks.
//
// The three overlays at +0x60/+0x64/+0x68 are the bar's left cap, the fill, and the right cap: all three
// share one y, the fill starts a fixed gap to the right of the cap, and the right cap sits at the END of
// the fill -- so the running x is advanced twice, once by the gap and once by the fill's own width.
//
// **THE FILL'S WIDTH IS 0.68f * this->fraction** -- +0x08 is exactly where SetLoadingProgress(float)
// stores the 0..1 loading fraction, so this is the progress bar. Then the five bricks are placed from the
// +0x28 array, **the same array Begin() seeds with random values**.
//
// ONE sPoint IS REUSED AND MUTATED for the three positions (the OG keeps writing the same two stack
// slots), and a second holds the fill's size.
void cLoadingScreensManager::SetOverlayPositions()
{
    sPoint pos = LoadingBarPosLeft;
    m_overlays[4]->SetPosition(pos);

    pos.x += LoadingBarSizeSides.x;
    sPoint size(g_pt68000001_5309bc * m_progress, LoadingBarSizeSides.y);
    m_overlays[5]->SetPosition(pos);
    m_overlays[5]->SetSize(size);

    pos.x += size.x;
    m_overlays[6]->SetPosition(pos);

    for (int i = 0; i < 5; i++)
        SetBrickPositionAndSize(i, m_brickPhase[i]);
}

// Pooled .rdata constants, defined in src/data/PoolConstants.cpp and declared HERE because this TU cannot
// reach a spine declaration for them (include/ is out of scope for this batch).

// cLoadingScreensManager::SetBrickPositionAndSize(int,float)  (OG 0x00434060, 0xe1, `ret 8`; PS2
// cLoadingScreensManager::SetBrickPositionAndSize(int,float)  (OG 0x00434060, 0xe1, `ret 8`; PS2
// cLoadingScreensManager::SetBrickPositionAndSize(int,float) 0x0036e690 size 0x150, ratio 0.670) -- place
// ONE equaliser brick and the glow strip under it.
//
// THE ARITHMETIC IS AN EQUALISER BAR: the column x advances by (size.x + 0.01171875f) per index from
// FirstEqualiserBrickPosition.x, and the brick's HEIGHT is (size.y - oneBrickHeight) * phase with phase =
// the per-brick random from the +0x28 array, so the bar height oscillates per brick. The brick is then
// lifted by its own height off the baseline y. 0x005309c4 is bits 0x3c400000 = 0.01171875f = 3/256 -- the
// evidence packet's "0.0078125f (1/128)" is WRONG; its own PS2 note (`lui` 0x3c40) says 3/256.
//
// THE OVERLAY INDICES ARE LITERAL, NOT RENUMBERED (evidence TODO#4: the roster names neither): the brick is
// overlay[2*index+9] @+0x50 (0x004340be `lea edi,[ecx+ecx+9] / mov ebx,[esi+edi*4+0x50]`) and the glow is
// overlay[2*index+8] (@+0x4c with the SAME edi = one entry earlier, 0x00434104). PS2 agrees exactly.
//
// THE GLOW IS THE SAME COLUMN, ONE BRICK HEIGHT BELOW THE BRICK AND ONE BRICK WIDE: a second pair of
// sPoints -- size = (EqualiserBrickSize.x, 0.015625f) and position = the brick position with
// y -= 0.015625f:  0x004340ec `fld [0x0056be68]` / `fstp [esp+0x24]`, 0x004340f6 `fld [0x005309c0]` /
// `fstp [esp+0x28]`, then 0x00434110 `fld [pos.y]` / `fsub [esp+0x28]` / `fstp [esp+0x20]`. **THERE IS NO
// DEAD STORE IN THIS FUNCTION** -- an earlier reading of the first pair as one was wrong: the last `fstp`
// lands on glowPos.y (the same slot SetPosition is handed), not on a discarded size.x.
//
// The frame is exactly four sPoints (`sub esp,0x20` / `add esp,0x20`): brick pos, brick size, glow pos,
// glow size. SetPosition/SetSize take the sPoint BY REFERENCE, which is why every one of them is addressed
// `lea ..., [esp+K]`.
//
// TWO CODEGEN SHAPES ARE REQUIRED FOR THE BYTE MATCH (both measured, both counter-intuitive):
//   (a) the x pitch add must be written `0.01171875f + size.x`, NOT `size.x + 0.01171875f` -- VC6 commutes
//       the FP add, and retail loads the WIDTH first (0x004340a5 `fld [0x0056be68]` then 0x004340ab
//       `fadd [0x005309c4]`); the commuted spelling passes the skeleton but FAILS the reloc-addend layer.
//   (b) the glow's two size fields must be assigned from NAMED FLOAT LOCALS: that is what makes VC6 route
//       them through the x87 stack (`fld`/`fstp`, 0x004340ec/0x004340f6) where a direct field assignment
//       emits a GP `mov eax,[g] / mov [esp+K],eax` pair instead.
void cLoadingScreensManager::SetBrickPositionAndSize(int index, float phase)
{
    sPoint size = EqualiserBrickSize;
    sPoint pos = FirstEqualiserBrickPosition;

    size.y = (EqualiserBrickSize.y - g_pt015625_5309c0) * phase;
    pos.x = (g_pt01171875_5309c4 + EqualiserBrickSize.x) * (float)index + FirstEqualiserBrickPosition.x;
    pos.y = pos.y - size.y;

    int slot = 2 * index + 9;
    cOverlay *brick = m_overlays[slot];
    brick->SetPosition(pos);
    brick->SetSize(size);

    float w = EqualiserBrickSize.x;
    float h = g_pt015625_5309c0;
    sPoint glowSize;
    glowSize.x = w;
    glowSize.y = h;
    sPoint glowPos = pos;
    cOverlay *glow = m_overlays[slot - 1];
    glowPos.y = pos.y - glowSize.y;
    glow->SetPosition(glowPos);
    glow->SetSize(glowSize);
}

// ---------------------------------------------------------------------------------------------------

// cLoadingScreensManager::InitialiseOverlays()  (OG 0x00433c50, 0x365 bytes; PS2 0x0036e120) -- make the overlays: the
// background in four quarters, the bar's two ends and its fill, the word over the bar, and the glow and the brick of each of
// the five equaliser columns.
void cLoadingScreensManager::InitialiseOverlays()
{
    cOverlayTextureManager *textures = gTheGameManager.m_overlayTextureMgr;
    sOverlayProps props;
    props.layer = 6;
    sPoint half(0.5f, 0.5f);
    sPoint pos;
    int i;

    cOverlay **slot = &m_overlays[0];
    for (i = 0; i < 4; i++, slot++) {
        *slot = gOverlayManager.GetOverlay(props);
        cOverlay *overlay = *slot;
        overlay->SetTexture(textures->GetTexture(270 + i));
        pos.x = (float)(i & 1) * half.x;
        pos.y = (float)((i >> 1) & 1) * half.y;
        overlay->SetPosition(pos);
        overlay->SetSize(half);
        overlay->SetScreenHold(SCREEN_HOLD_EDGES);     // port
        overlay->SetVisibility(1);
    }

    props.layer = 7;
    slot = &m_overlays[4];
    for (i = 0; i < 3; i++, slot++) {
        *slot = gOverlayManager.GetOverlay(props);
        cOverlay *overlay = *slot;
        overlay->SetTexture(textures->GetTexture(274 + i));
        overlay->SetPosition(sPoint(0.0f, 0.0f));
        overlay->SetSize(LoadingBarSizeSides);
        overlay->SetVisibility(1);
    }

    props.layer = 8;
    m_overlays[7] = gOverlayManager.GetOverlay(props);
    cOverlay *word = m_overlays[7];
    word->SetTexture(textures->GetTexture(277));
    // Centred over the fill, which starts behind the left end.
    float barCentre = g_pt68000001_5309bc * 0.5f;
    barCentre += LoadingBarSizeSides.x;
    pos = LoadingBarPosLeft;
    pos.x += barCentre;
    pos.y += LoadingBarSizeSides.y * 0.5f;
    pos.x -= LoadingWordSize.x * 0.5f;
    pos.y -= LoadingWordSize.y * 0.5f;
    word->SetPosition(pos);
    word->SetSize(LoadingWordSize);
    word->SetVisibility(1);

    props.layer = 7;
    slot = &m_overlays[8];
    for (i = 0; i < 5; i++) {
        *slot = gOverlayManager.GetOverlay(props);
        cOverlay *overlay = *slot;
        overlay->SetTexture(textures->GetTexture(278));
        overlay->SetVisibility(1);
        slot++;
        *slot = gOverlayManager.GetOverlay(props);
        overlay = *slot;
        overlay->SetTexture(textures->GetTexture(279));
        overlay->SetVisibility(1);
        slot++;
        SetBrickPositionAndSize(i, m_brickPhase[i]);
    }
}

// PS2 0x0036e7e0. The same code as cLegoCheatDetector::GetCurrentTimeInSeconds, both are at 0x00434150.
float cLoadingScreensManager::GetCurrentTimeInSeconds()
{
    unsigned int sec, usec;
    gpTimer()->GetTimeInMicroSeconds(&sec, &usec);
    return (float)((int)(sec * 1000000 + usec)) / 1000000.0f;
}
