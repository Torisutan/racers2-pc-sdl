#ifndef LR2_WEAPONSMANAGER_H
#define LR2_WEAPONSMANAGER_H
#include "LayoutCheck.h"

#include "Object.h"   // cObject spine -- the real base teardown (cObject::ShutDownObject 0x004a2fe0)
#include "EffectRenderer.h"
#include "Maths.h"
#include "Lighting.h"        // sColour
#include "RenderGroup.h"

// Weapons Manager.cpp — cWeaponsManager: holds the active-weapon pair list and the pickup array.
// PS2 oracle: Weapons Manager.cpp. PC cluster 0x0048fdd0-0x00490820 (vtable 0x00534150). Anchored via
// "Weapons Manager" name @0x53e7a8 -> factory 0x408cxx -> ctor 0x48fdd0.
//
// Fields: +0x19c numActive; +0x1a0 sActiveWeapon m_active[] (stride 8: weapon@+0, racer@+4);
//         +0x394 numPickups; +0x398 cWeaponPickup* m_pickups[0x40].

struct cLegoWeapon;   // opaque; state field at +0x184 (==4 means dead/expired)
struct cLegoRacer;
struct cWeaponPickup;
struct sActiveWeapon { cLegoWeapon* weapon; cLegoRacer* racer; };  // 8 bytes

// ShutDownObject callees. The child weapons @+0x5c (count @+0x58) are shut down via cObject::ShutDownObject (slot 7);
// the two EMBEDDED sub-objects @+0x220 and @+0x2f8 are torn down via their vtable slot 4.

// The cWeaponsManager singleton pointer (@0x005544a4; the same slot LegoWeapon.h views as
// g_weaponsManager -- one god-object, two consumer views).
// PS2 ctor arg type, built in cGameManager::CreateInGameManagers 0x00408cdc like sInitEffectsManager: the sInitCObject part only.
struct sInitWeaponsManager : sInitCObject {
    sInitWeaponsManager(const sInitCObject &base) : sInitCObject(base) {}
};

struct cWeaponsManager;
// g_weaponsManager: storage is a cGameManager member -- reached as gTheGameManager.<member> (split-variable fix 2026-12-04)

struct cWeaponPickup;

// sLegoWeaponProbSpread (PS2 mangling R21sLegoWeaponProbSpread): one percentage per weapon kind, 7 kinds
// (FindProbabilitySpread clears and fills 7 floats; its caller walks them with a wrap at 7). Field [inferred].
struct sLegoWeaponProbSpread {
    float m_percent[7];
};

// The two EMBEDDED renderers (LAYOUT 02.12.2026, WeaponsManager.cpp raw cleanup). Both classes are
// ORACLE-ATTESTED by their vtables: the cWeaponsManager ctor stores 0x005341b8 (= PS2
// __vt__25cWeaponPickupBandRenderer, slot 0 0x00490830 = its Initialise) at +0x220 and 0x005341a4
// (slot 0 0x00491220 = cBonusPickupRenderer::Initialise) at +0x2f8. The ctor's -1/0 stores land
// exactly on the band renderer's material/texture pairs (+0x08/+0x0c, +0x70/+0x74) and render groups
// (+0x54, +0xbc). Both tables are cEffectRenderer's five slots; slot 2 (Render) is the shared empty stub.

// One spinning, hue-cycling layer around a weapon pickup: the band itself and the shell outside it. Update
// 0x00490e50 runs the same steps over both at stride 0x68. All names [inferred].
struct sPickupBandLayer {
    sPickupBandLayer() : m_material(-1), m_texture(-1), m_renderGroup(0) {}   // expanded in the manager's constructor 0x0048fdd0
    int           m_material;       // +0x00  (ctor -1)
    int           m_texture;        // +0x04  (ctor -1)
    int           m_hue;            // +0x08  degrees, 16.16; wraps at 360
    int           m_hueStep;        // +0x0c  added every physics step
    Vector        m_angles;         // +0x10
    Vector        m_angleStep;      // +0x1c  added every physics step
    Matrix        m_rotation;       // +0x28
    cRenderGroup *m_renderGroup;    // +0x4c  (ctor 0)
    struct cMaterial *m_lightMaterial;  // +0x50  the record of m_material
    sColour       m_colour;         // +0x54
    float         m_brightness;     // +0x64
};
struct cWeaponPickupBandRenderer : cEffectRenderer {
    virtual void Initialise();    // slot 0  0x00490830
    virtual int  Update();        // slot 1  0x00490e50
    virtual void Render() {}      // slot 2
    virtual void RenderDirectly(void *ctx);   // slot 3  0x00491040
    virtual void Shutdown();      // slot 4  0x00490dc0
    int              m_numSegments;   // +0x04  Initialise 32: segments round the band [inferred]
    sPickupBandLayer m_band;          // +0x08
    sPickupBandLayer m_shell;         // +0x70
};
struct cBonusPickupRenderer : cEffectRenderer {
    virtual void Initialise();    // slot 0  0x00491220
    virtual int  Update();        // slot 1  0x004914b0
    virtual void Render() {}      // slot 2
    virtual void RenderDirectly(void *ctx);   // slot 3  0x00491650
    virtual void Shutdown();      // slot 4  0x00491460
    cBonusPickupRenderer() : m_material(-1), m_texture(-1), m_renderGroup(0) {}   // expanded in the same constructor
    int           m_material;       // +0x04  (ctor -1)
    int           m_texture;        // +0x08  (ctor -1)
    // Names from here on [inferred]; the shell turns the other way and half the hue circle behind.
    int           m_hue;            // +0x0c  degrees, 16.16; wraps at 360
    int           m_hueStep;        // +0x10
    Vector        m_angles;         // +0x14
    Vector        m_angleStep;      // +0x20
    Matrix        m_rotation;       // +0x2c
    Matrix        m_backRotation;   // +0x50
    cRenderGroup *m_renderGroup;    // +0x74  (ctor 0)
    struct cMaterial *m_lightMaterial;  // +0x78  the record of m_material
    sColour       m_colour;         // +0x7c
    sColour       m_backColour;     // +0x8c
};

struct cWeaponsManager : cObject {
    // LAYOUT 02.12.2026 (WeaponsManager.cpp raw cleanup); sizeof 0x498 = GetObjectSize. Names [inferred].
    int            m_numWeapons;          // +0x058  every weapon created for this game
    cLegoWeapon   *m_weapons[0x50];       // +0x05c..+0x19b (80 = the fit up to +0x19c)
    int            m_numActive;           // +0x19c
#ifdef LR2_LAYOUT_CHECKS
    enum { MOST_ACTIVE = 16 };
#else
    enum { MOST_ACTIVE = 0x50 };          // the port: every weapon can be active, retail writes past the end
#endif
    sActiveWeapon  m_active[MOST_ACTIVE]; // +0x1a0  (InitialiseObject blanks 16)
    cWeaponPickupBandRenderer m_bandRenderer;   // +0x220
    cBonusPickupRenderer      m_bonusRenderer;  // +0x2f8
    int            m_numPickups;          // +0x394
    cWeaponPickup *m_pickups[0x40];       // +0x398

    cWeaponsManager(struct sInitWeaponsManager *init);   // 0x0048fdd0 (PS2 0x2e12d0)
    virtual ~cWeaponsManager();           // 0x0048fe90 (??_G 0x0048fe70 is compiler-emitted)
    // 0x004911e0. ORACLE-ATTESTED by the PS2 twin of cWeaponPickup::Render, which calls it as
    // RenderPickupBand__15cWeaponsManagerFP13cWeaponPickup -- the mangling also fixes the parameter type.
    // Draws the rotating band/halo around a weapon pickup. Declared-only (masked reloc at its call site).
    void         RenderPickupBand(cWeaponPickup *p);
    void         RenderBonusPickup(struct cBonusPickup *p);          // 0x004917c0
    void         InitialiseObject();                                 // 0x0048fea0 (slot 4; PS2 0x2e1410) re-init the 2 embedded renderers, base init, init children, blank the active table
    int          UpdateObject(float dt);                             // 0x0048ff80 (slot 6; PS2 0x2e1590) tick the 2 embedded renderers (slot 1), return 1; ignores dt
    void         ShutDownObject();                                   // 0x0048ff30 (slot 7) shut down child array + base + destroy weapons + 2 embedded sub-objs
    void         DestroyAllWeaponsForThisGame();                     // 0x00490570 [DONE base]
    virtual int          GetObjectSize() { return 0x498; }                                    // 0x0048fe60 (vtable 0x534150 slot 20) return 0x498
    void         RegisterPickup(cWeaponPickup* pickup);               // 0x004900a0
    void         WeaponIsActive(cLegoWeapon* weapon, cLegoRacer* racer); // 0x00490170
    cLegoWeapon* DoesRacerHaveAWeapon(cLegoRacer* racer);             // 0x00490130
    void         CreateAllWeaponsForThisGame();                      // 0x00490290 (PS2 0x002e1a00)
    void         WeaponIsStolen(cLegoWeapon* weapon, cLegoRacer* racer); // 0x00490210
    void         GiveRacerStolenWeapon(cLegoWeapon* weapon, cLegoRacer* racer); // 0x00490250
    void         WeaponIsInactive(cLegoWeapon* weapon, cLegoRacer* racer); // 0x004901b0
    int          GiveRacerAWeapon(cLegoRacer* racer);                // 0x004900d0
    int          RacerDemandsAWeapon(cLegoRacer* racer, int type);   // 0x00490100
    // 0x0048ffb0 (slot 5; PS2 ProcessMessage__15cWeaponsManagerFR8String24Pv 0x2e17e0). ORACLE-ATTESTED
    // name AND signature, and the PC position is bracketed by two rowed cWeaponsManager rows in this
    // same TU (UpdateObject 0x0048ff80, RegisterPickup 0x004900a0), matching the roster order exactly.
    // Dispatches three messages: "PLAYER WANTS WEAPON", "PLAYER DEMANDS WEAPON", "PLAYER FIRES WEAPON".
    void         ProcessMessage(struct String24& msg, void* param);  // 0x0048ffb0

    // helpers (declared-only; float/RNG-heavy, not reconstructed here)
    void DeActivateAllWeapons();  // 0x004907f0 (PS2 0x002e21f0) -- was `cBattleWeaponsMgr` in
                                  // BattleManager.h and `cWeaponsMgrDeact` in RaceControl.cpp.

    // 0x004905a0 (PS2 WeaponBlackBoxAllocator__15cWeaponsManagerFP10cLegoRacer 0x002e1e40, 0x188).
    //   [2026-09-02 tick 216 CORRECTION] This was declared as `GiveRacerRandomWeapon`, an INVENTED name
    //   that does not occur in LR2.MAP at all. The oracle CALL TREE settles it outright, three levels
    //   deep, and the PC bytes reproduce that chain exactly:
    //       12] GiveRacerAWeapon        <- PC 0x004900d0 (rowed), calls 0x004905a0 at 0x004900ec
    //        13] WeaponBlackBoxAllocator   <- PC 0x004905a0, calls 0x004906f0 at +0x15
    //         14] FindProbabilitySpread     <- PC 0x004906f0
    //   Position agrees independently: the PS2 roster runs DestroyAllWeaponsForThisGame,
    //   WeaponBlackBoxAllocator, WeaponInstantAllocator, FindProbabilitySpread, DeActivateAllWeapons,
    //   and the PC addresses 0x00490570 / 0x004905a0 / 0x004906a0 / 0x004906f0 / 0x004907f0 sit in that
    //   exact order with the two unrowed holes in the two unassigned slots.
    int  WeaponBlackBoxAllocator(cLegoRacer* racer);                 // 0x004905a0
    // 0x004906f0 (PS2 FindProbabilitySpread__15cWeaponsManagerFR21sLegoWeaponProbSpreadP10cLegoRacer
    // 0x002e2040, 0x1a8). Never declared before tick 216. The out-param is a 7-float bucket table: its
    // caller allocates 0x24 of frame, hands &spread at [esp+0x18], then indexes [esp+ecx*4+0x18] with
    // ecx wrapping at 7.
    void FindProbabilitySpread(struct sLegoWeaponProbSpread& spread, cLegoRacer* racer); // 0x004906f0
    void WeaponInstantAllocator(cLegoRacer* racer, int type);        // 0x004906a0

    void RemoveWeaponFromActiveList(cLegoWeapon *);                     // LR2.MAP, unused; return type [inferred]
};
LR2_CHECK(offsetof(cWeaponsManager, m_active) == 0x1a0);
LR2_CHECK(offsetof(cWeaponsManager, m_bandRenderer) == 0x220);
LR2_CHECK(offsetof(cWeaponsManager, m_bonusRenderer) == 0x2f8);
LR2_CHECK(offsetof(cWeaponsManager, m_numPickups) == 0x394);
LR2_CHECK(sizeof(cWeaponsManager) == 0x498);


#endif // LR2_WEAPONSMANAGER_H
