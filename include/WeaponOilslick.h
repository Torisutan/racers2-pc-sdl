// Weapon Oilslick.cpp — cWeaponOilslick. PS2 twin Weapon Oilslick.cpp / cWeaponOilslick. Stringless cLegoWeapon subclass anchored by GetObjectSize
// = `mov eax,0x220; ret` (unique @0x004889e0). See [[legoweapons-subsystem]].

#ifndef WEAPONOILSLICK_H
#define WEAPONOILSLICK_H
#include "LayoutCheck.h"

#include "Renderer.h"   // cRenderer spine + the attested singleton gpRenderer (0x00549dfc)

#include "LegoWeapon.h"   // cLegoWeapon base -- ShutDownObject PC 0x00451be0 (5-byte tail-jump to the folded base body 0x004bcef0), PS2 0x002e7a40

// ShutDownObject callees (declared-only, reloc-masked): the cLegoWeapon base teardown (ICF-folded to the shared
// `jmp cGeneralMobile::ShutDownObject` at 0x451be0) and the renderer (unloads the oilslick texture @+0x194).

#include "RenderQuad.h"      // sRenderPolyHeader
#include "PolygonVertex.h"   // cPolygonVertex

// The slick decal handed to DrawBatch(3). Unlike the weapons' quad arrays its vertices are cPolygonVertex: the
// ctor 0x00488970 builds each vertex's one-entry UV array on its own, as the clouds' quad does [inferred name].
struct sOilslickQuad : sRenderPolyHeader {
    sOilslickQuad() : sRenderPolyHeader(2) {}
    cPolygonVertex v[4];      // +0x10

    // [inferred] names and inline form; the store order is PS2 cWeaponOilslick::InitialiseObject's.
    void SetTexture(const cTextureRect &rect)
    {
        m_material = rect.m_handle;
        v[0].m_uv[0].u = rect.m_uv[0].u;
        v[1].m_uv[0].u = rect.m_uv[1].u;
        v[2].m_uv[0].u = rect.m_uv[0].u;
        v[3].m_uv[0].u = rect.m_uv[1].u;
        v[0].m_uv[0].v = rect.m_uv[0].v;
        v[1].m_uv[0].v = rect.m_uv[0].v;
        v[2].m_uv[0].v = rect.m_uv[1].v;
        v[3].m_uv[0].v = rect.m_uv[1].v;
    }
    void SetColour(cBGRA colour)
    {
        v[0].m_colour = colour;
        v[1].m_colour = colour;
        v[2].m_colour = colour;
        v[3].m_colour = colour;
    }
};

// 04.12.2026: a real cLegoWeapon subclass (base 0x194, as cWeaponStealth). Own data from InitialiseObject /
// Render / ShutDownObject; names [inferred]. Size 0x220 = GetObjectSize.
struct cWeaponOilslick : cLegoWeapon {
    static const float m_MaxOilTime;     // 0x00533910  these four: LR2.MAP, unused
    static const float m_FadeDownTime;   // 0x00533914
    static const float m_SplatSize;      // 0x00533918
    static const float m_SplatSizeSQ;    // 0x005758d8
    int         m_texture;      // +0x194  oilslick.tga handle (loaded once; unloaded by ShutDownObject)
    sOilslickQuad m_decal;      // +0x198  the slick quad: m_mode 5, m_material = m_texture, UVs (0,0)(1,0)(0,1)(1,1)
    Vector      m_position;     // +0x208  the middle of the slick, a little above the ground [inferred]
    Vector      m_normal;       // +0x214  of the ground there [inferred]

    cWeaponOilslick(sInitLegoWeapon *init);   // 0x00488970 (PS2 __ct__15cWeaponOilslickFP15sInitLegoWeapon)
    void UseWeapon();               // 0x00488b20 (PS2 0x003613a0)
    int  DropASplat();              // 0x00488d90 [declared-only]
    void DeactivateWeapon();        // 0x00488b70
    int  UpdateObject(float dt);    // 0x00488bb0 (PS2 0x00361530) slot 6
    virtual int GetObjectSize() { return 0x220; }   // 0x004889e0 (PS2 cWeaponOilslick::GetObjectSize) -- return 0x220
    // 0x004889f0 (slot 4; PS2 InitialiseObject__15cWeaponOilslickFv 0x3610e0) -- load the slick texture the
    // first time through, chain cLegoWeapon::InitialiseObject, then fill the four decal-corner records
    // (colour + two scales each) and raise three render-flag bits on the flags word @+8.
    void InitialiseObject();        // 0x004889f0
    // 0x00485f90 (slot 7) base teardown + unload the oilslick texture. **0x1e bytes, not the 0x18 recorded
    // until 38l.** An ICF FOLD shared with cWeaponIcespikes::ShutDownObject -- both classes' vtables point
    // slot 7 here and LR2.MAP attests both symbols, so this row has TWO correct owners.
    void ShutDownObject();          // 0x00485f90
    virtual float GetTotalWeaponEffectTime() { return 1.0f; }   // slot 21, 0x00485d30 (folded)
    virtual void ActivateWeapon(cLegoRacer *racer);   // slot 22, 0x00488b00
    virtual int ReInitialisable() { return 0; }   // slot 5, 0x00403910 (folded)
    void Render();                  // 0x00488d60 -- enqueue the slick decal when it is in the live state
};
LR2_CHECK(sizeof(cWeaponOilslick) == 0x220);

#endif // WEAPONOILSLICK_H
