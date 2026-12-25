// Weapon Nemesis.cpp — cWeaponNemesis. PS2 twin Weapon Nemesis.cpp / cWeaponNemesis. Stringless cLegoWeapon subclass anchored by GetObjectSize
// = `mov eax,0x45a8; ret` (unique @0x00486c30). See [[legoweapons-subsystem]].

#ifndef WEAPONNEMESIS_H
#define WEAPONNEMESIS_H
#include "LayoutCheck.h"

#include "Renderer.h"   // cRenderer spine + the attested singleton gpRenderer (0x00549dfc)

#include "LegoWeapon.h"   // cLegoWeapon base -- ShutDownObject PC 0x00451be0 (5-byte tail-jump to the folded base body 0x004bcef0), PS2 0x002e7a40

#include "RenderQuad.h"   // sRenderQuad -- the 0x70 quad records (both banks)
#include "SoundInterface.h"   // cSoundInterface::GetSoundSystem + StopSound (slot 15) — ShutDownObject stops 4 sounds
#include "SoundEffect.h"   // cSoundEffect -- the four handles @+0x4598 (PAL cPS2SoundEffect slots)

// What the Nemesis passes to cLegoRacer::HitRacerWithWeapon: its blast (0x00487a6f, m_direct 1) or a push away
// from it (PreparePhysics 0x00487f82, m_direct 0). [inferred] names.
struct sNemesisHit {
    int    m_direct;      // +0x00
    float  m_strength;    // +0x04
    Vector m_direction;   // +0x08
};

// **`cWeaponNemesis : cLegoWeapon`, attested 2026-08-07 from .rdata.** Primary vtable 0x00533898, anchored
// by slot 20 = 0x00486c30 = cWeaponNemesis::GetObjectSize (byte-matched); slot 4 = 0x00486c60, slot 6 =
// 0x004878b0, slot 7 = 0x00487690, slot 12 = 0x004882e0 all already rowed to this class. Secondary vtable
// 0x00533848, slot 0 = 0x0042f210 IsMobile. It had NO fields, so deriving shifts nothing.
struct cWeaponNemesis : cLegoWeapon {
    // ⚠ PreparePhysics ONLY -- the MIRROR of cWeaponIcespikes, and the reason a singleton thunk must never
    // be assumed to be slot 11. Secondary slot 12 -> `@88@` thunk 0x00488890 (target 0x00487e20, which also
    // occupies PRIMARY slot 9). UpdatePhysics is NOT overridden: primary slot 8 = 0x004bcf10 and secondary
    // slot 11 = 0x00433480 are both INHERITED. Thunk occurs ONCE in .rdata -> unambiguous.
    virtual int PreparePhysics();    // secondary slot 12 -> @88@ thunk 0x00488890
    // The effect phases. LR2.MAP .rodata order m_GrowTime, m_ReleaseTime, m_FadeTime (PS2 0x0038b6c8/d0/d8 =
    // 2.0/6.0/3.0) == PC .rdata 0x00533834/38/3c = 2.0/6.0/3.0. (Grow/Release were swapped before 16.12.2026.)
    static const float m_EffectRadius;         // 0x00533830  this and the names below: LR2.MAP, unused
    static float m_OneOverEffectRadius;        // 0x005753f8
    static const float m_GrowTime;      // 0x00533834
    static const float m_ReleaseTime;   // 0x00533838
    static const float m_FadeTime;      // 0x0053383c
    static const float m_WhorlMaxSize;          // 0x00533840
    static const float m_WhorlMaxSizeAttached;  // 0x00533844
    static float m_WhorlCircleAngle;            // 0x00575260
    cWeaponNemesis(sInitLegoWeapon *init);   // 0x00486b90 (PS2 0x002ddf10)
    // 0x00486c60 (PS2 cWeaponNemesis::InitialiseObject() 0x002de080). Overrides cLegoWeapon's
    // slot 4 -- the pointer dword at .rdata 0x005338a8 (vtable base 0x00533898 + 0x10) is the ONLY
    // file-backed dword in the image equal to 0x00486c60, i.e. the vtable is its sole entry.
    void  InitialiseObject();           // 0x00486c60
    int   UpdateObject(float dt);       // 0x004878b0
    void  Render();                     // 0x004882e0
    void  ShutDownObject();            // 0x00487690 (slot 7) base + stop 4 sounds + unload 6+16 textures
    virtual void ActivateWeapon(cLegoRacer *racer);   // slot 22, 0x0048e020 (folded)
    virtual int ReInitialisable() { return 0; }   // slot 5, 0x00403910 (folded)
    // 0x00487860 (PS2 DeactivateWeapon__14cWeaponNemesisFv 0x002df360). RE-ATTRIBUTED 2026-08-13 (tick 13x):
    // this address was filed as `src/unknown/tu_00487860.cpp` under an invented `cUnk487860::Activate`, on
    // the premise that it was an anonymous data-table callback. It is a plain cWeaponNemesis method --
    // LR2.MAP names it, and it sits between this class's ShutDownObject (0x00487690) and UpdateObject
    // (0x004878b0). Note it HIDES cLegoWeapon::DeactivateWeapon, which the body calls through a base cast.
    void  UseWeapon();                 // 0x00487730 (PS2 0x002df170)
    void  DeactivateWeapon();          // 0x00487860
    virtual int   GetObjectSize() { return 0x45a8; }              // 0x00486c30 (PS2 cWeaponNemesis::GetObjectSize) -- return 0x45a8
    float GetTotalWeaponEffectTime();   // 0x00486c40 (PS2 cWeaponNemesis::GetTotalWeaponEffectTime) sum of 3 static float(s)

    // Own data (04.12.2026), from ShutDownObject's two unload loops and the four StopSound calls.
    // The two quad banks (08.12.2026): the PS2 ctor __ct__14cWeaponNemesisFP15sInitLegoWeapon 0x002ddf10
    // runs the sRenderQuad construction loop over EXACTLY +0x1dc..+0x32dc and +0x331c..+0x457c, and
    // InitialiseObject (PS2 0x002de080) fills them as 7 rows x 16 and 7 rows x 6 (row strides 0x700 /
    // 0x2a0). Dimensions from those loops; names [inferred].
    // +0x194..+0x1d8: what UseWeapon 0x00487730 sets up. Names [inferred].
    float          m_stateTime;           // +0x194  seconds in the present state (f188); UseWeapon 0 [inferred]
    Vector         m_origin;              // +0x198  UseWeapon: the racer's position, raised 2.0 in y
    float          m_f1a4;                // +0x1a4  UseWeapon 0
    float          m_growRate;            // +0x1a8  UseWeapon 0.4f / m_GrowTime
    float          m_f1ac;                // +0x1ac  UseWeapon 0
    int            m_firstPicture;        // +0x1b0  Render 0x00488705 adds it to the column of the ring picture; UseWeapon 0 [inferred]
    float          m_f1b4;                // +0x1b4  UseWeapon 0
    float          m_f1b8;                // +0x1b8  UseWeapon 0
    float          m_f1bc;                // +0x1bc  UseWeapon 0
    float          m_angles[7];           // +0x1c0  UseWeapon: one random angle in [0, 2pi) per ring row
    sRenderQuad    m_ringQuads[7][16];    // +0x1dc   material m_textures[0]
    int            m_textures[16];        // +0x32dc  texture bank (ShutDownObject unloads high index first)
    sRenderQuad    m_whispQuads[7][6];    // +0x331c  material m_whispTextures[col]
    int            m_whispTextures[6];    // +0x457c  second texture bank (unloaded high index first)
    int            _unk4594;              // +0x4594
    cSoundEffect *m_sounds[4];           // +0x4598  tracking sound handles (StopSound on each at ShutDown)
};
LR2_CHECK(sizeof(cWeaponNemesis) == 0x45a8);

#endif // WEAPONNEMESIS_H
