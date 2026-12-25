// Weapons Manager.cpp — cWeaponsManager active-list/pickup container methods (PC reconstruction).
// PS2 oracle: Weapons Manager.cpp. See include/WeaponsManager.h. Backend: base.

#include "WeaponsManager.h"
#include "PortableMaths.h"
#include "Renderer.h"     // cRenderer::UnloadTexture (0x4c0ee0) / UnloadMaterial (0x4c1050)
#include "MathsConstants.h"
#include "MiniFigConstants.h"
#include <string.h>
#include <math.h>
#include "Textures.h"           // cMaterial
#include "VertexBuffer.h"
#include "RenderObject.h"       // cRenderObject::m_fadeAmount
#include "WeaponPickups.h"
#include "WeaponNemesis.h"
#include "WeaponShockwave.h"
#include "WeaponThunderBall.h"
#include "WeaponCorkScrew.h"
#include "WeaponSlizer.h"
#include "WeaponBloodhound.h"
#include "WeaponStealth.h"
#include "WeaponOilslick.h"
#include "WeaponIcespikes.h"
#include "BonusGamePickups.h"   // cBonusPickup
#include "RenderContext.h"      // sRenderContext::DrawBatch

// cWeaponPickupBandRenderer — the pickup-band render effect (Weapons Manager.cpp). Two render groups (@+0x54,
// +0xbc) plus two texture/material pairs (@+0x08/+0x0c and +0x70/+0x74). Its Teardown helper is the shared
// render-primitive teardown (0x004a7cc0).
#include "PrimitiveBuffer.h"
#include "RenderGroup.h"   // cRenderGroup spine -- ~cRenderGroup() 0x004a7cc0 (shared prim teardown)
// cWeaponPickupBandRenderer is declared in WeaponsManager.h (embedded at cWeaponsManager+0x220).
#include "LegoWeapon.h"      // cLegoWeapon m_kind @+0x180 / state @+0x184 (array element type)

// cWeaponPickupBandRenderer::Shutdown()  (OG 0x00490dc0, 0x89; PS2 Shutdown__25cWeaponPickupBandRendererFv
// 0x2e2a00) -- tear down + free render group 1 (+0xbc), unload texture/material pair 2 (+0x74/+0x70) and pair 1
// (+0x0c/+0x08), then tear down + free render group 2 (+0x54).
void cWeaponPickupBandRenderer::Shutdown()
{
    if (m_shell.m_renderGroup != 0) {
        delete m_shell.m_renderGroup;
        m_shell.m_renderGroup = 0;
    }
    gpRenderer->UnloadTexture(m_shell.m_texture, 1);
    gpRenderer->UnloadMaterial(m_shell.m_material);
    gpRenderer->UnloadTexture(m_band.m_texture, 1);
    gpRenderer->UnloadMaterial(m_band.m_material);
    if (m_band.m_renderGroup != 0) {
        delete m_band.m_renderGroup;
        m_band.m_renderGroup = 0;
    }
}

// cWeaponPickupBandRenderer::Update()  (OG 0x00490e50, 0x1f0 bytes; PS2 0x002e2ab0) -- one physics step for the
// band and the shell: advance the hue, turn, and take the new colour. The two fade in and out a quarter turn
// apart.
int cWeaponPickupBandRenderer::Update()
{
    m_band.m_hue += m_band.m_hueStep;
    if (m_band.m_hue >= 360 << 16)
        m_band.m_hue -= 360 << 16;
    m_band.m_angles += m_band.m_angleStep;
    m_band.m_rotation.RotAnglesToMatrix(m_band.m_angles);
    m_band.m_colour = gpRenderer->ConvertHSVToBGR(m_band.m_hue >> 16, 0x3ff, 0x3ff);
    m_band.m_lightMaterial->SetLightColour(m_band.m_colour);

    m_shell.m_hue += m_shell.m_hueStep;
    if (m_shell.m_hue >= 360 << 16)
        m_shell.m_hue -= 360 << 16;
    m_shell.m_angles += m_shell.m_angleStep;
    m_shell.m_rotation.RotAnglesToMatrix(m_shell.m_angles);
    m_shell.m_colour = gpRenderer->ConvertHSVToBGR(m_shell.m_hue >> 16, 0x3ff, 0x3ff);
    m_shell.m_brightness = (float)Sin(m_shell.m_angles.y) * 0.25f + 0.75f;
    m_band.m_brightness = (float)Cos(m_shell.m_angles.y) * 0.25f + 0.75f;
    return 1;
}

// cWeaponPickupBandRenderer::RenderDirectly(void*)  (OG 0x00491040, 0x19a bytes; PS2 0x002e2e30) -- draw one
// weapon pickup's glow: the shell twice, once turned with each layer, then the band. Everything dims with the
// pickup's own fade.
void cWeaponPickupBandRenderer::RenderDirectly(void *ctx)
{
    cWeaponPickup *pickup = (cWeaponPickup *)ctx;
    float fade = pickup->m_renderObject->m_fadeAmount;
    float visible = 1.0f - fade;

    sColour colour = m_shell.m_colour;
    colour *= visible * m_shell.m_brightness;
    m_shell.m_lightMaterial->SetLightColour(colour);
    gpRenderer->SetWorldMatrix(&m_shell.m_rotation, pickup->GetPosition());
    gpRenderer->ProcessAndRenderGeometry(*m_shell.m_renderGroup);

    colour = m_band.m_colour;
    colour *= visible * m_band.m_brightness;
    m_shell.m_lightMaterial->SetLightColour(colour);
    gpRenderer->SetWorldMatrix(&m_band.m_rotation, pickup->GetPosition());
    gpRenderer->ProcessAndRenderGeometry(*m_shell.m_renderGroup);

    m_band.m_lightMaterial->props.m_unknown44 = fade;
    gpRenderer->ProcessAndRenderGeometry(*m_band.m_renderGroup);
}

// cWeaponsManager::UpdateObject(float)  (OG 0x0048ff80, 0x2a bytes; PS2 UpdateObject__15cWeaponsManagerFf
// 0x002e1590, vtable slot 6) — tick the two EMBEDDED renderer sub-objects @+0x220 and @+0x2f8 via their own
// vtable slot 1, then return 1. The dt argument is ignored (matches the OG: no forward). PS2 calls the subs'
// slot 3; PC slot 1 (the PS2=PC+8 vtable-byte rule). Body-confirmed vs PS2 0x2e1590.
int cWeaponsManager::UpdateObject(float dt)
{
    m_bandRenderer.Update();
    m_bonusRenderer.Update();
    return 1;
}

// cWeaponsManager::ShutDownObject()  (OG 0x0048ff30, 0x4f bytes; PS2 0x002e14f0, vtable slot 7) — shut down each
// child object in the array @+0x5c (count @+0x58, walked BACKWARD, vtable slot 7); run the cObject base teardown;
// destroy every weapon owned this game; then tear down the two EMBEDDED sub-objects @+0x2f8 and @+0x220 (vtable
// slot 4). The child-array guard is the count-1/trip-count form (dec+js guard, trip = count).
void cWeaponsManager::ShutDownObject()
{
    int i = m_numWeapons - 1;
    if (i >= 0) {
        cLegoWeapon **p = &m_weapons[i];
        int n = i + 1;
        do {
            (*p)->ShutDownObject();
            p--;
            n--;
        } while (n != 0);
    }
    cObject::ShutDownObject();            // cObject::ShutDownObject 0x004a2fe0 (real base teardown)
    DestroyAllWeaponsForThisGame();
    m_bonusRenderer.Shutdown();
    m_bandRenderer.Shutdown();
}

#include "RaceData.h"     // gpRaceData (game mode, racer count)
#include "LegoRacer.h"    // cLegoRacer m_checkPointInfo / m_racerControl
#include "CheckPoint.h"   // cCheckPointObjectInfo race position (m_i3c)
#include "Random.h"       // cRandomWrapper (a0 stream, m_randomEnabled)
#include "LegoWeapon.h"   // cLegoWeapon m_kind / state / ActivateWeapon

// cWeaponsManager::WeaponBlackBoxAllocator(cLegoRacer*)  (OG 0x004905a0, PS2 0x002e1e40) -- roll 0..100 and
// walk the racer's percentage spread from the rolled kind on (wrapping at 7), taking the first idle weapon of
// a kind whose share exceeds what is left of the roll; gives up after 21 steps.
int cWeaponsManager::WeaponBlackBoxAllocator(cLegoRacer *racer)
{
    sLegoWeaponProbSpread spread;
    FindProbabilitySpread(spread, racer);

    cRandomWrapper *rnd = cRandomWrapper::GetRandomWrapper();
    float roll = (rnd->m_randomEnabled == 0) ? 0.0f : rnd->a0.GetScaledRand(100.0f);

    int kind = 0;
    cLegoWeapon *weapon = 0;
    int tries = 0;
    while (1) {
        if (roll < spread.m_percent[kind] && spread.m_percent[kind] != 0.0f) {
            int weaponKind = kind + 1;
            for (int i = 0; i < m_numWeapons; i++) {
                cLegoWeapon *w = m_weapons[i];
                if (w->m_kind == weaponKind && w->state == 0) {
                    weapon = w;
                    break;
                }
            }
        }
        roll -= spread.m_percent[kind];
        if (weapon)
            break;
        if (++kind >= 7)
            kind = 0;
        if (++tries > 20)
            return 0;
    }
    weapon->ActivateWeapon(racer);
    return 1;
}

// Weapon percentages by race position (row) and weapon kind (column), for eight, six and four racers.
static const float gWeaponPercentages[8][7] = {   // 0x00533f58
    { 0.0f, 0.0f, 20.0f, 7.0f, 45.0f, 5.0f, 23.0f },
    { 0.0f, 0.0f, 20.0f, 10.0f, 40.0f, 5.0f, 25.0f },
    { 18.0f, 6.0f, 11.0f, 11.0f, 26.0f, 22.0f, 6.0f },
    { 17.0f, 11.0f, 11.0f, 11.0f, 22.0f, 17.0f, 11.0f },
    { 10.0f, 15.0f, 15.0f, 15.0f, 20.0f, 15.0f, 10.0f },
    { 5.0f, 18.0f, 18.0f, 15.0f, 15.0f, 15.0f, 14.0f },
    { 4.0f, 22.0f, 22.0f, 17.0f, 13.0f, 9.0f, 13.0f },
    { 0.0f, 27.0f, 24.0f, 18.0f, 13.0f, 5.0f, 13.0f }
};
static const float gWeaponPercentagesSixRacers[6][7] = {   // 0x00534038
    { 0.0f, 0.0f, 20.0f, 7.0f, 45.0f, 5.0f, 23.0f },
    { 0.0f, 0.0f, 20.0f, 10.0f, 40.0f, 5.0f, 25.0f },
    { 18.0f, 6.0f, 11.0f, 11.0f, 26.0f, 22.0f, 6.0f },
    { 10.0f, 15.0f, 15.0f, 15.0f, 20.0f, 15.0f, 10.0f },
    { 5.0f, 18.0f, 18.0f, 15.0f, 15.0f, 15.0f, 14.0f },
    { 0.0f, 27.0f, 24.0f, 18.0f, 13.0f, 5.0f, 13.0f }
};
static const float gWeaponPercentagesFourRacers[4][7] = {   // 0x005340e0
    { 0.0f, 0.0f, 20.0f, 7.0f, 45.0f, 5.0f, 23.0f },
    { 18.0f, 6.0f, 11.0f, 11.0f, 26.0f, 22.0f, 6.0f },
    { 10.0f, 15.0f, 15.0f, 15.0f, 20.0f, 15.0f, 10.0f },
    { 4.0f, 20.0f, 25.0f, 20.0f, 13.0f, 5.0f, 13.0f }
};

// cWeaponsManager::FindProbabilitySpread(sLegoWeaponProbSpread&, cLegoRacer*)  (OG 0x004906f0, PS2 0x002e2040)
// -- the weapon percentages for a racer: fixed spreads in game modes 3 and 5, otherwise the row for the
// racer's race position in the table for this racer count; AI racers get kind 1's share moved onto kind 3.
void cWeaponsManager::FindProbabilitySpread(sLegoWeaponProbSpread &spread, cLegoRacer *racer)
{
    for (int i = 0; i < 7; i++)
        spread.m_percent[i] = 0.0f;

    switch (gpRaceData->m_gameMode) {
    default: {
        int row = racer->m_checkPointInfo->m_i3c - 1;
        for (int j = 0; j < 7; j++) {
            if (gpRaceData->m_numRacers <= 4)
                spread.m_percent[j] = gWeaponPercentagesFourRacers[row][j];
            else if (gpRaceData->m_numRacers <= 6)
                spread.m_percent[j] = gWeaponPercentagesSixRacers[row][j];
            else
                spread.m_percent[j] = gWeaponPercentages[row][j];
        }
        if (racer->m_racerControl == 2) {
            spread.m_percent[3] = spread.m_percent[3] + spread.m_percent[1];
            spread.m_percent[1] = 0.0f;
        }
        break;
    }
    case 3:
        spread.m_percent[0] = 20.0f;
        spread.m_percent[1] = 0.0f;
        spread.m_percent[4] = 30.0f;
        spread.m_percent[5] = 15.0f;
        spread.m_percent[3] = 25.0f;
        spread.m_percent[2] = 0.0f;
        spread.m_percent[6] = 10.0f;
        break;
    case 5:
        spread.m_percent[0] = 0.0f;
        spread.m_percent[1] = 0.0f;
        spread.m_percent[4] = 0.0f;
        spread.m_percent[5] = 0.0f;
        spread.m_percent[3] = 100.0f;
        spread.m_percent[2] = 0.0f;
        spread.m_percent[6] = 0.0f;
        break;
    }
}



// cWeaponsManager::DeActivateAllWeapons()  (OG 0x004907f0, 0x31 bytes, BARE `ret` at 0x00490820 -- nullary
// thiscall -- then FIFTEEN `90`; PS2 0x002e21f0) -- walk the live-weapon array @+0x5c (count @+0x58) FRONT
// to back and, for every weapon whose state field @+0x184 is non-zero, call its vtable slot 24.
//
// **THE HEADER CALLED THIS ONE "float/RNG-heavy, not reconstructed here". IT IS NOT.** The bytes are a
// clean 0x31 integer loop with no x87 and no RNG at all -- that note belongs to its two neighbours
// WeaponBlackBoxAllocator and WeaponInstantAllocator, not to this function. Another header claim that
// only survived because nobody had read the listing. (And the neighbour was misnamed too -- it was
// declared `GiveRacerRandomWeapon`, an invented name; see the tick-216 note in WeaponsManager.h.)
//
// **THE COUNT IS RE-READ FROM +0x58 AT THE BOTTOM OF EVERY ITERATION** (`mov eax,[ebx+0x58]`), so the
// condition is a bare member read, exactly as InitialiseObject's child loop above spells it. Hoisting it
// into a local would diverge (34u).
//
// Note this walks FORWARD (esi starts at +0x5c and advances by 4), unlike DestroyAllWeaponsForThisGame
// below, which walks the same array BACK to front.
void cWeaponsManager::DeActivateAllWeapons()
{
    int i;
    for (i = 0; i < m_numWeapons; i++) {
        cLegoWeapon **p = &m_weapons[i];
        if ((*p)->state != 0)
            (*p)->DeactivateWeapon();
    }
}

// cWeaponsManager::CreateAllWeaponsForThisGame()  (OG 0x00490290, 0x2e0 bytes; PS2 0x002e1a00) -- the 42 weapon
// objects of the nine classes, each flagged persistent (0x400000). Five classes share DefaultWeaponInit. The two
// corkscrews are named "CorkScrew1" and "CorkScrew2" in their descriptor before each is made.
void cWeaponsManager::CreateAllWeaponsForThisGame()
{
    int i;
    for (i = 0; i < 2; i++)
    {
        cLegoWeapon *weapon = new cWeaponNemesis(&DefaultWeaponInit);
        weapon->m_State.SetFlag22(1);
        m_weapons[m_numWeapons] = weapon;
        m_numWeapons++;
    }
    for (i = 0; i < 2; i++)
    {
        cLegoWeapon *weapon = new cWeaponShockwave(&DefaultWeaponInit);
        weapon->m_State.SetFlag22(1);
        m_weapons[m_numWeapons] = weapon;
        m_numWeapons++;
    }
    for (i = 0; i < 4; i++)
    {
        cLegoWeapon *weapon = new cWeaponThunderBall(&DefaultWeaponInit);
        weapon->m_State.SetFlag22(1);
        m_weapons[m_numWeapons] = weapon;
        m_numWeapons++;
    }

    char *numbers[2] = { "1", "2" };
    for (i = 0; i < 2; i++)
    {
        strcpy(DefaultLWCorkScrewInit.name.d, "CorkScrew");
        strcat(DefaultLWCorkScrewInit.name.d, numbers[i]);
        cLegoWeapon *weapon = new cWeaponCorkScrew(&DefaultLWCorkScrewInit);
        weapon->m_State.SetFlag22(1);
        m_weapons[m_numWeapons] = weapon;
        m_numWeapons++;
    }

    for (i = 0; i < 8; i++)
    {
        cLegoWeapon *weapon = new cWeaponSlizer(&DefaultLWSlizerInit);
        weapon->m_State.SetFlag22(1);
        m_weapons[m_numWeapons] = weapon;
        m_numWeapons++;
    }
    for (i = 0; i < 4; i++)
    {
        cLegoWeapon *weapon = new cWeaponBloodhound(&DefaultLWBloodhoundInit);
        weapon->m_State.SetFlag22(1);
        m_weapons[m_numWeapons] = weapon;
        m_numWeapons++;
    }
    for (i = 0; i < 4; i++)
    {
        cLegoWeapon *weapon = new cWeaponStealth(&DefaultWeaponInit);
        weapon->m_State.SetFlag22(1);
        m_weapons[m_numWeapons] = weapon;
        m_numWeapons++;
    }
    for (i = 0; i < 8; i++)
    {
        cLegoWeapon *weapon = new cWeaponOilslick(&DefaultWeaponInit);
        weapon->m_State.SetFlag22(1);
        m_weapons[m_numWeapons] = weapon;
        m_numWeapons++;
    }
    for (i = 0; i < 8; i++)
    {
        cLegoWeapon *weapon = new cWeaponIcespikes(&DefaultLWIcespikesInit);
        weapon->m_State.SetFlag22(1);
        m_weapons[m_numWeapons] = weapon;
        m_numWeapons++;
    }
}

// cWeaponsManager::DestroyAllWeaponsForThisGame()  (OG 0x00490570, 0x24 bytes) — delete every live weapon in
// the active list @+0x5c (count @+0x58, walked back-to-front) via its scalar-deleting dtor (vtable slot 0,
// flag 1); null slots are skipped.
void cWeaponsManager::DestroyAllWeaponsForThisGame()
{
    int i = m_numWeapons - 1;
    if (i >= 0) {
        cLegoWeapon **p = &m_weapons[i];
        int cnt = i + 1;
        do {
            delete *p;
            p--;
        } while (--cnt != 0);
    }
}

// cWeaponsManager::RegisterPickup(cWeaponPickup*)  (OG 0x004900a0, 0x25 bytes)
void cWeaponsManager::RegisterPickup(cWeaponPickup* pickup)
{
    if (m_numPickups < 0x40) {
        m_pickups[m_numPickups] = pickup;
        m_numPickups++;
    }
}

// cWeaponsManager::WeaponIsActive(cLegoWeapon*, cLegoRacer*)  (OG 0x00490170, 0x31 bytes)
void cWeaponsManager::WeaponIsActive(cLegoWeapon* weapon, cLegoRacer* racer)
{
    m_active[m_numActive].racer = racer;
    m_active[m_numActive].weapon = weapon;
    m_numActive++;
}

// cWeaponsManager::DoesRacerHaveAWeapon(cLegoRacer*)  (OG 0x00490130, 0x36 bytes)
cLegoWeapon* cWeaponsManager::DoesRacerHaveAWeapon(cLegoRacer* racer)
{
    int n = m_numActive;
    int i = 0;
    if (n > 0) {
        cLegoRacer** p = &m_active[0].racer;
        do {
            cLegoWeapon* w = ((cLegoWeapon**)p)[-1];
            if (w->state != 4 && *p == racer)
                return w;
            i++;
            p += 2;
        } while (i < n);
    }
    return 0;
}

// cWeaponsManager::WeaponIsStolen(cLegoWeapon*, cLegoRacer*)  (OG 0x00490210, 0x39 bytes; PS2 0x002e1960)
// Find the weapon in the active list and clear its racer slot. Statement shape from the PS2 twin: a plain
// counted for over m_numActive, indexed compare, store + return on the hit (the earlier hand-rotated do-while
// with a pointer walk was the 65% 'regalloc floor'; the PS2 form is byte-identical).
void cWeaponsManager::WeaponIsStolen(cLegoWeapon* weapon, cLegoRacer* racer)
{
    for (int i = 0; i < m_numActive; i++) {
        if (m_active[i].weapon == weapon) {
            m_active[i].racer = 0;
            return;
        }
    }
}

// cWeaponsManager::GiveRacerStolenWeapon(cLegoWeapon*, cLegoRacer*)  (OG 0x00490250, 0x38 bytes)
void cWeaponsManager::GiveRacerStolenWeapon(cLegoWeapon* weapon, cLegoRacer* racer)
{
    for (int i = 0; i < m_numActive; i++) {
        if (m_active[i].weapon == weapon) {
            m_active[i].racer = racer;
            return;
        }
    }
}

// cWeaponsManager::WeaponIsInactive(cLegoWeapon*, cLegoRacer*)  (OG 0x004901b0, 0x54 bytes; PS2 0x002e18f0)
// Find the weapon, swap-remove it (copy the last pair into its slot), decrement the count. Statement shape from
// the PS2 twin: the count read once into n, a plain counted for, the field-by-field copy, then the decrement.
void cWeaponsManager::WeaponIsInactive(cLegoWeapon* weapon, cLegoRacer* racer)
{
    int n = m_numActive;
    for (int i = 0; i < n; i++) {
        if (m_active[i].weapon == weapon) {
            if (i != n) {
                m_active[i].weapon = m_active[n - 1].weapon;
                m_active[i].racer = m_active[n - 1].racer;
            }
            m_numActive--;
            return;
        }
    }
}

// cWeaponsManager::GiveRacerAWeapon(cLegoRacer*)  (OG 0x004900d0, 0x2b bytes)
int cWeaponsManager::GiveRacerAWeapon(cLegoRacer* racer)
{
    if (DoesRacerHaveAWeapon(racer))
        return 0;
    return WeaponBlackBoxAllocator(racer) == 1;
}

// cWeaponsManager::RacerDemandsAWeapon(cLegoRacer*, int)  (OG 0x00490100, 0x2f bytes)
int cWeaponsManager::RacerDemandsAWeapon(cLegoRacer* racer, int type)
{
    if (DoesRacerHaveAWeapon(racer))
        return 0;
    WeaponInstantAllocator(racer, type);
    return 1;
}

// cWeaponsManager::cWeaponsManager(sInitWeaponsManager*)  (OG 0x0048fdd0, 0x86 bytes; PS2 0x2e12d0) -- the two embedded
// renderers set their own handles to -1 and their render groups to 0.
cWeaponsManager::cWeaponsManager(sInitWeaponsManager *init)
    : cObject(7, (sInitCObject *)init, 0), m_numWeapons(0), m_numActive(0), m_numPickups(0)
{
}

// cWeaponsManager::~cWeaponsManager()  (OG 0x0048fe90, 0x0b bytes) — restore the vtable (0x00534150) @+0
// then tail-call (jmp) the cObject base dtor 0x004a2ed0. VC6 keeps the body out-of-line so
// the ??_G thunk emits a real masked-reloc CALL.
// Since 02.12.2026 the empty body on the real cObject subclass: MSVC emits the vtable 0x00534150 store and the
// tail jump to ~cObject 0x004a2ed0 itself (cRaceManager precedent, RaceControl.cpp).
cWeaponsManager::~cWeaponsManager()
{
}

// cWeaponsManager::~cWeaponsManager() [scalar deleting destructor]  (OG 0x0048fe70, 0x1e bytes) — MSVC
// ??_G thunk (vtable slot 0): run ~cWeaponsManager() (RealDtor 0x0048fe90), then operator delete(this)
// iff the deleting flag (hidden arg bit0) is set.
// (compiler-generated from the virtual destructor since 02.12.2026)



// ---------------------------------------------------------------------------------------------------
// cWeaponsManager::InitialiseObject()  (OG 0x0048fea0, 0x83 bytes; vtable 0x00534150 slot 4) -- bring the
// manager up: unless the "already initialised" flag is set, re-init the two embedded renderers and clear
// the child count; then run the cObject base init, clear both counters, init every child, and blank the
// 16-entry active-weapon table.
//
// SIZE VERIFIED THIS TICK: `ret` at 0x0048ff22, `90` padding from 0x0048ff23, so 0x83 is exact. The row
// carried pc_size 0x83 with its PROVENANCE UNRECORDED and an explicit warning to treat it as unverified;
// it is now confirmed off the listing rather than trusted.
//
// Children are reached through their real cObject virtual InitialiseObject (slot 4); the PS2/LR2.MAP-attested
// CreateAllWeaponsForThisGame (0x00490290) is declared on cWeaponsManager.
void cWeaponsManager::InitialiseObject()
{
    if (!m_State.flag23) {
        m_bandRenderer.Initialise();
        m_bonusRenderer.Initialise();
        m_numWeapons = 0;
        CreateAllWeaponsForThisGame();
    }
    cObject::InitialiseObject();          // cObject::InitialiseObject 0x004a2f10
    m_numPickups = 0;
    m_numActive = 0;
    int i;
    for (i = 0; i < m_numWeapons; i++) {
        m_weapons[i]->InitialiseObject();
    }
    for (i = 0; i < 16; i++) {
        m_active[i].racer = 0;
        m_active[i].weapon = 0;
    }
}

#include "String24.h"        // String24 + its INLINED operator== -- the whole ProcessMessage compare
#include "LegoWeapon.h"      // cLegoWeapon::SelectWeapon (0x004814f0) + the state word @+0x184
#include "WeaponPickups.h"   // cWeaponPickup::PlayPickupSound / SetStatus (both byte-DONE this session)

// ---------------------------------------------------------------------------------------------------
// cWeaponsManager::ProcessMessage(String24&, void*)  (OG 0x0048ffb0, 0xe1, ends `c2 08 00` at 0x0049008e
// then FIFTEEN `90`; PS2 ProcessMessage__15cWeaponsManagerFR8String24Pv 0x2e17e0, 416 bytes; vtable
// slot 5) -- the manager's message handler. THREE message names, all three read out of the image:
//
//   "PLAYER WANTS WEAPON"   @0x00576f80  (ctor at 0x004918b0 from the literal @0x0054903c)
//   "PLAYER DEMANDS WEAPON" @0x00576ff8  (ctor at 0x004918d0 from the literal @0x00549050)
//   "PLAYER FIRES WEAPON"   @0x00577010  (ctor at 0x004918f0)
//
// They are String24 globals in BSS (past .data's raw size), built by dynamic initializers -- which is
// why the strings had to be read from the CTOR's literal rather than from the global itself.
//
// The whole body is String24::operator== INLINED THREE TIMES -- the delta-pointer compare
// (`sub ebx,esi` then `cmp [ebx+eax],dl`) that String24.h documents, with `msg` as the left operand
// exactly as cWeaponStealth::ProcessMessage in this same dir already has it.
//
// `this` IS FORWARDED UNTOUCHED: ecx is never reloaded before the three member calls, which is the
// standing "a call with ecx not reloaded is a same-this member forward" lever.
//
// THE PARAM BLOCK IS TYPED PER MESSAGE. WANTS and DEMANDS pass a two-dword block; FIRES passes the
// racer pointer directly (the OG pushes [esp+0x14] itself, not [[esp+0x14]]).
struct sWmMsgParam {
    cLegoRacer *racer;   // +0x00
    int         extra;   // +0x04  the touched cWeaponPickup (WANTS) or the weapon type (DEMANDS)
};


#include "LegoObjectMessages.h"   // LRMSG_* message-name globals

void cWeaponsManager::ProcessMessage(String24 &msg, void *param)
{
    if (msg == LRMSG_PlayerWantsWeapon) {
        sWmMsgParam *p = (sWmMsgParam *)param;
        // The pickup is RE-FETCHED for the second call (the OG loads [esi+4] twice), so it is spelled
        // out twice rather than cached in a local.
        if (this->GiveRacerAWeapon(p->racer) == 1 && p->extra != 0) {
            ((cWeaponPickup *)p->extra)->PlayPickupSound();
            ((cWeaponPickup *)p->extra)->SetStatus(3);
        }
    } else if (msg == LRMSG_PlayerDemandsWeapon) {
        sWmMsgParam *p = (sWmMsgParam *)param;
        this->RacerDemandsAWeapon(p->racer, p->extra);
    } else if (msg == LRMSG_PlayerFiresWeapon) {
        cLegoWeapon *w = this->DoesRacerHaveAWeapon((cLegoRacer *)param);
        if (w != 0) {
            // Loaded ONCE into a register and compared twice -- a named local, per the standing lever.
            int state = w->state;
            if (state == 2)
                w->SelectWeapon();
            else if (state == 3)
                w->UseWeapon();
        }
    }
}


// cWeaponsManager::WeaponInstantAllocator(cLegoRacer*, int)  (OG 0x004906a0, 0x45) -- hand the racer the
// first weapon of the requested type that is not already in use.
//
// Walks the live-weapon array @+0x5c (count @+0x58) FRONT to back, matching the type word @+0x180 and
// requiring the state field @+0x184 to be ZERO. That is the same +0x184 flag DeActivateAllWeapons above
// tests for NON-zero, which is what fixes its sense: +0x184 is the in-use marker, so this routine is
// looking for an idle weapon of that type. On the first hit it calls vtable slot 22 with the racer and
// returns immediately; if the scan finds nothing it simply returns.
//
// The early-out is the loop's own guard, not a separate test: `test esi,esi / jle` skips straight to the
// return when the count is zero or negative, which is what a for-loop with a signed count compiles to.
void cWeaponsManager::WeaponInstantAllocator(cLegoRacer *racer, int type)
{
    // PS2 0x2e1fd0 shape: count re-read per pass, the weapon loaded once; slot 22 = ActivateWeapon.
    for (int i = 0; i < m_numWeapons; i++) {
        cLegoWeapon *w = m_weapons[i];
        if (w->m_kind == type && w->state == 0) {
            w->ActivateWeapon(racer);
            return;
        }
    }
}

// cBonusPickupRenderer::Shutdown()  (OG 0x00491460, 0x45 bytes) -- free the render group, the texture and the
// material.
void cBonusPickupRenderer::Shutdown()
{
    if (m_renderGroup != 0) {
        delete m_renderGroup;
        m_renderGroup = 0;
    }
    gpRenderer->UnloadTexture(m_texture, 1);
    gpRenderer->UnloadMaterial(m_material);
}

// cWeaponPickupBandRenderer::Initialise()  (OG 0x00490830, 0x58a bytes; PS2 0x002e2270) -- set the hues and the spins
// going, half the hue circle apart and turning opposite ways, then build the two layers: the band, a ring of quads as
// one strip, and the shell, a sphere.
// Open (journal pickup-band-blends-ctor): the original calls the constructor of cTextureBlends, here it is expanded.
void cWeaponPickupBandRenderer::Initialise()
{
    cMaterialProps material;

    m_band.m_hue = 0;
    m_band.m_angles = Vector(0.0f, 0.0f, 0.0f);
    m_band.m_hueStep = (360 << 16) / (cAtomPhysics::PhysicsFPS * 5);
    m_band.m_angleStep = Vector(PI, PI * -2.0f, 0.0f);
    m_band.m_angleStep *= 1.0f / (cAtomPhysics::PhysicsFPS * 2.0f);
    m_numSegments = 32;

    m_shell.m_hue = 180 << 16;
    m_shell.m_angles = Vector(0.0f, 0.0f, 0.0f);
    m_shell.m_brightness = 0.0f;
    m_shell.m_hueStep = (360 << 16) / (cAtomPhysics::PhysicsFPS * 5);
    m_shell.m_angleStep = Vector(-PI, PI * 2.0f, 0.0f);
    m_shell.m_angleStep *= 1.0f / (cAtomPhysics::PhysicsFPS * 2.0f);

    material.props.m_colour0     = sColour(0.0f, 0.0f, 0.0f, 0.0f);
    material.props.m_colour10    = sColour(0.6f, 0.6f, 0.6f, 0.0f);
    material.props.m_colour20    = sColour(0.0f, 0.0f, 0.0f, 0.0f);
    material.props.m_lightColour = sColour(0.0f, 0.0f, 0.0f, 0.0f);
    material.props.m_unknown40   = 0.0f;
    material.props.m_unknown44   = 0.0f;
    material.props.m_blendMode   = 1;
    m_band.m_material = gpRenderer->LoadMaterial(&material, 0);
    m_band.m_lightMaterial = gpRenderer->GetMaterial(m_band.m_material);
    m_band.m_texture = gpRenderer->LoadTexture("game data\\common\\textures\\pickup band.tga", 0, -1, 1, 1);

    m_band.m_renderGroup = new cRenderGroup;
    int numVertices = m_numSegments * 2;
    m_band.m_renderGroup->SetMaterial(m_band.m_material);
    m_band.m_renderGroup->SetNumPrimitives(numVertices - 2);
    m_band.m_renderGroup->SetNumVertices(numVertices);
    m_band.m_renderGroup->SetVertexBuffer(gpRenderer->CreateVertexBuffer(0xb, numVertices, 1, 0));
    m_band.m_renderGroup->SetPrimitiveBuffer(gpRenderer->CreatePrimitiveBuffer(PRIMITIVE_TYPE_1, numVertices));
    m_band.m_renderGroup->m_textureBlends.Clear();
    m_band.m_renderGroup->m_textureBlends.AddBlend(0, m_band.m_texture, 0, 3);

    cVertexBuffer *vertices = m_band.m_renderGroup->GetVertexBuffer();
    if (vertices->Open(0, 0, 1, 0) == 1) {
        float angle = 0.0f;
        float angleStep = PI * 2.0f / m_numSegments;
        float v = 1.0f;
        float vStep = -2.0f / m_numSegments;
        vertices->SetVertex(0);
        for (int i = 0; i < m_numSegments; i++) {
            Vector normal;
            normal = Vector(-(float)Cos(angle), 0.0f, (float)Sin(angle));
            vertices->SetVector(Vector(-(float)Cos(angle) * 0.95f, 0.15f, (float)Sin(angle) * 0.95f));
            vertices->SetNormal(normal);
            vertices->SetTextureCoord(0, cTextureUV(0.0f, v));
            vertices->SetNextVertex();
            vertices->SetVector(Vector(-(float)Cos(angle) * 0.95f, -0.15f, (float)Sin(angle) * 0.95f));
            vertices->SetNormal(normal);
            vertices->SetTextureCoord(0, cTextureUV(1.0f, v));
            vertices->SetNextVertex();
            v += vStep;
            angle += angleStep;
        }
        vertices->Close(1);
    }
    cPrimitiveBuffer *primitives = m_band.m_renderGroup->GetPrimitiveBuffer();
    if (primitives->Open(0, 0, 1) == 1) {
        unsigned short *indices = (unsigned short *)cMemorySystem::GetMemorySys()->GetMemory(numVertices * sizeof(unsigned short), "Temp indices");
        unsigned short *index = indices;
        for (int i = 0; i < numVertices; i++)
            *index++ = i;
        primitives->AddIndices(indices, numVertices);
        cMemorySystem::GetMemorySys()->FreeMemory(indices);
        primitives->Close(1, 1);
    }
    gpRenderer->FinaliseRenderGroup(*m_band.m_renderGroup);

    material.props.m_blendMode = 2;
    m_shell.m_material = gpRenderer->LoadMaterial(&material, 0);
    m_shell.m_lightMaterial = gpRenderer->GetMaterial(m_shell.m_material);
    m_shell.m_texture = gpRenderer->LoadTexture("game data\\common\\textures\\pickup shell.tga", 0, -1, 1, 1);
    gpRenderer->MakeSphere(m_shell.m_renderGroup, m_shell.m_material, m_shell.m_texture, gpRenderer->m_detailLevel < 5 ? 6 : 8, 1.34f, 2.0f);
    Update();
}

// cBonusPickupRenderer::Initialise()  (OG 0x00491220, 0x23d bytes; PS2 0x002e3090) -- set the hue and the spin
// going (five seconds round the hue circle, two for the spin), load the material and texture, and make the
// glow: a sphere squashed to an ellipsoid.
void cBonusPickupRenderer::Initialise()
{
    cMaterialProps material;

    m_hue = 180 << 16;
    m_angles = Vector(0.0f, 0.0f, 0.0f);
    m_hueStep = (360 << 16) / (cAtomPhysics::PhysicsFPS * 5);
    m_angleStep = Vector(0.0f, PI * 2.0f, PI);
    m_angleStep *= 1.0f / (cAtomPhysics::PhysicsFPS * 2.0f);

    material.props.m_colour0     = sColour(0.0f, 0.0f, 0.0f, 0.0f);
    material.props.m_colour10    = sColour(0.0f, 0.0f, 0.0f, 0.0f);
    material.props.m_colour20    = sColour(0.0f, 0.0f, 0.0f, 0.0f);
    material.props.m_lightColour = sColour(0.0f, 0.0f, 0.0f, 0.0f);
    material.props.m_unknown40   = 0.0f;
    material.props.m_unknown44   = 0.5f;
    material.props.m_blendMode   = 2;
    m_material = gpRenderer->LoadMaterial(&material, 0);
    m_lightMaterial = gpRenderer->GetMaterial(m_material);
    m_texture = gpRenderer->LoadTexture("game data\\common\\textures\\bonus game pickup.tga", 0, -1, 1, 1);

    gpRenderer->MakeSphere(m_renderGroup, m_material, m_texture, gpRenderer->m_detailLevel < 5 ? 6 : 8, 1.34f, 2.5f);
    cVertexBuffer *buffer = m_renderGroup->fc;
    if (buffer->Open(0, 0, 0, 0) == 1) {
        buffer->SetVertex(0);
        int count = buffer->GetNumVertices();
        for (int i = 0; i < count; i++) {
            buffer->GetVector()->x *= 1.5f;
            buffer->GetVector()->y *= 0.8f;
            buffer->GetVector()->z *= 1.5f;
            buffer->SetNextVertex();
        }
        buffer->Close(1);
    }
    gpRenderer->FinaliseRenderGroup(*m_renderGroup);
    Update();
}

// cBonusPickupRenderer::Update()  (OG 0x004914b0, 0x192 bytes; PS2 0x002e33d0) -- one physics step: advance the
// hue, turn, and take the colours of the front and the back, which is half the hue circle on and turns the
// other way.
int cBonusPickupRenderer::Update()
{
    m_hue += m_hueStep;
    if (m_hue >= 360 << 16)
        m_hue -= 360 << 16;
    int backHue = m_hue + (180 << 16);
    if (backHue >= 360 << 16)
        backHue -= 360 << 16;
    m_angles += m_angleStep;
    m_rotation.RotAnglesToMatrix(m_angles);
    m_backRotation.RotAnglesToMatrix(Vector(m_angles.x, -m_angles.y, m_angles.z));
    m_colour = gpRenderer->ConvertHSVToBGR(m_hue >> 16, 0x3ff, 0x3ff);
    m_backColour = gpRenderer->ConvertHSVToBGR(backHue >> 16, 0x3ff, 0x3ff);
    return 1;
}

// cBonusPickupRenderer::RenderDirectly(void*)  (OG 0x00491650, 0x167 bytes; PS2 0x002e3720) -- draw one bonus
// pickup's glow, dimmed by the pickup's own fade.
void cBonusPickupRenderer::RenderDirectly(void *ctx)
{
    cBonusPickup *pickup = (cBonusPickup *)ctx;
    float fade = pickup->m_renderObject->m_fadeAmount;
    float visible = 1.0f - fade;

    sColour colour = m_colour;
    colour *= visible;
    m_lightMaterial->SetLightColour(colour);
    gpRenderer->SetWorldMatrix(&m_rotation, pickup->GetPosition());
    gpRenderer->ProcessAndRenderGeometry(*m_renderGroup);

    colour = m_backColour;
    colour *= visible;
    m_lightMaterial->SetLightColour(colour);
    gpRenderer->SetWorldMatrix(&m_backRotation, pickup->GetPosition());
    gpRenderer->ProcessAndRenderGeometry(*m_renderGroup);
}

// cWeaponsManager::RenderBonusPickup(cBonusPickup*)  (OG 0x004917c0, 0x3a bytes) -- queue the pickup with the
// bonus renderer, sorted by its distance.
void cWeaponsManager::RenderBonusPickup(cBonusPickup *p)
{
    int z = gpRenderer->GetZOrder(p->GetPosition());
    gpRenderer->AddSorted(4, (int)p, &m_bonusRenderer, z);
}

// cWeaponsManager::RenderPickupBand(cWeaponPickup*)  (OG 0x004911e0, 0x3a; PS2 0x002e2fe0)
void cWeaponsManager::RenderPickupBand(cWeaponPickup *p)
{
    int z = gpRenderer->GetZOrder(p->GetPosition());
    gpRenderer->AddSorted(4, (int)p, &m_bandRenderer, z);
}
