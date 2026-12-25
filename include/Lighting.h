#ifndef LR2_LIGHTING_H
#define LR2_LIGHTING_H
#include "LayoutCheck.h"

// PS2Lighting.cpp (this header serves BOTH oracle compilands: Lighting.cpp and PS2 Lighting.cpp)
// -- the real cLightSpot registry is NOT YET LOCATED ON PC.
//
// **CORRECTION 2026-08-01.** This header used to declare `cLightSpot` @0x478110 and
// `cRegisterLightSpot::MakeGameObj` @0x478b60. Both were MIS-ATTRIBUTED: those addresses are
// cLaserEffect's ctor and cRegisterLaser::MakeGameObj, and they now live in include/Laser.h. The original
// disambiguation had the 0xc8 size collision resolved BACKWARDS -- it argued "the ctor builds a direction
// vector and calls Normalise, therefore cLightSpot", but the cLaserEffect twin does precisely that.
//
// Three independent checks settle it: LR2.MAP lists `MakeGameObj__14cRegisterLaserFiPv (Laser.cpp)`
// directly above `__ct__12cLaserEffectFP10sInitLaser` as its caller; the PS2 sizes differ enormously
// (cRegisterLaser::MakeGameObj 0x38 bytes vs cRegisterLightSpot::MakeGameObj **0x1E4**) and our PC function
// is 0x25; and the ctor body matches the cLaserEffect twin field for field.
//
// So the genuine cRegisterLightSpot::MakeGameObj is a ~484-byte function still to be found on PC -- do NOT
// re-attach either of those addresses to it.

// cLight -- a scene light. NAME AND SIGNATURE ATTESTED: LR2.MAP has cLight::SwitchLight(unsigned int)
// (PS2 Lighting.cpp). SPINE HOME created 2026-07-30: the declaration previously lived .cpp-LOCAL in TWO
// TUs under two names (`cLight` in Secondaries.cpp with an `int` param, `cNRLight` in LegoNormalRacer.cpp),
// i.e. two mangled names for one function and neither reachable by the other TU.
//
// LAYOUT (03.12.2026). Every concrete light is `cObject` (0x58) + `cLight` at +0x58 -- MULTIPLE
// INHERITANCE, not a member: the OG converts `this` to the cLight base with MSVC's null-guarded
// adjustment (`test esi,esi / jz / lea eax,[esi+0x58]`) when it passes it to 0x004beef0, which only a
// base conversion emits, while a plain inherited call (SwitchLight) gets the unguarded `lea ecx,[x+0x58]`
// (cCarBuilderManager::SetUpLights 0x00469920). PS2 agrees: cLight::SwitchLight / CreateLight address
// +0x30/+0x38 of the cLight, cPointLight::SetLightInfo the same fields at +0x88/+0x90 of the object, and
// hands sPS2SrcCol::Set(const sColour&) the three colours at object +0x58/+0x68/+0x78.
// Colour NAMES follow the PC D3DLIGHT8 slot each one is copied into by 0x004beef0 [inferred]:
// +0x00 -> Ambient, +0x10 -> Diffuse, +0x20 -> Specular.
#include "Maths.h"
#include "Object.h"
#include "RGBA.h"
#include "BGRA.h"

// sColour -- NAME PS2-attested (sColour::sColour(const sColour&), Lighting.cpp; sPS2SrcCol::Set(const
// sColour&)). Four floats, 16 bytes (the PS2 cLight stride between the three colours).
struct sColour {
    float r, g, b, a;
    sColour() {}
    // [inferred] Component constructor; PC SetLightColour constructs then copies a float4.
    sColour(float red, float green, float blue, float alpha)
        : r(red), g(green), b(blue), a(alpha) {}
    // [inferred] Per-component scale followed by a colour copy in PC 0x410229.
    sColour &operator*=(float scale) {
        r *= scale; g *= scale; b *= scale; a *= scale;
        return *this;
    }
    // [inferred] From a byte colour, each channel scaled to 0..1: inlined where cWeaponPickupBandRenderer::Update
    // 0x00490e50 and cBonusPickupRenderer::Update 0x004914b0 store ConvertHSVToBGR's result.
    sColour &operator=(const cBGRA &colour) {
        r = colour.r * (1.0f / 255.0f);
        g = colour.g * (1.0f / 255.0f);
        b = colour.b * (1.0f / 255.0f);
        a = colour.a * (1.0f / 255.0f);
        return *this;
    }
    // PAL 0x003347a0 copies four words; PC light construction also copies words.
    // Leave the copy constructor implicit, as for Vector.

};

// sLightRange -- NAME PS2-attested (sPS2LightRange::Set(const sLightRange&), read from cPointLight +0xa0).
// PC reads +0x00 (-> D3DLIGHT8::Range) and +0x08 (-> Attenuation1); +0x04 is never read on PC.
struct sLightRange {
    float range;            // +0x00
    float unk04;            // +0x04  [unread on PC]
    float attenuation;      // +0x08
    float unk0c;            // +0x0c, copied by the point-light ctor (PC 0x40f3d0)

    sLightRange() {}
    sLightRange(float r, float a0, float a1, float a2)
        : range(r), unk04(a0), attenuation(a1), unk0c(a2) {}
};

struct cLight {
    sColour      m_ambient;       // +0x00 (obj +0x58)
    sColour      m_diffuse;       // +0x10 (obj +0x68)
    sColour      m_specular;      // +0x20 (obj +0x78)
    unsigned int m_on;            // +0x30 (obj +0x88)  SwitchLight caches its argument here (PS2 too)
    int          unk34;           // +0x34 (obj +0x8c)  not set by the constructor
    int          m_lightIndex;    // +0x38 (obj +0x90)  renderer light slot (PS2 CreateLight writes it)

    cLight(const sColour &ambient, const sColour &diffuse, const sColour &specular)
        : m_ambient(ambient), m_diffuse(diffuse), m_specular(specular),
          m_on(0), m_lightIndex(-1) {}
    ~cLight() { DeleteLight(); }         // inlined in the light destructors (PC 0x0042a330, 0x005000e0)

    void CreateLight();                  // PC 0x004bece0, PAL 0x00222e80
    void DeleteLight();                  // PC 0x004bed00, PAL 0x00222f20
    void SwitchLight(unsigned int on);   // 0x004bed30  [PS2-attested cLight::SwitchLight(unsigned int)]
};
LR2_CHECK(sizeof(cLight) == 0x3c);

// ---------------------------------------------------------------------------------------------
// THE FOUR SetLightInfo OVERRIDES. All four names are ORACLE-ATTESTED: LR2.MAP lists
// cAmbientLight::SetLightInfo() 0x223080, cPointLight:: 0x2230F0, cDirectionalLight:: 0x2231D0 and
// cSpotLight:: 0x223310, all nullary, all in "PS2 Lighting.cpp".
//
// IDENTIFIED 2026-09-06 (t672) BY THE DIRECT3D LIGHT TYPE each body writes into the renderer record,
// which is a closed documented enum -- 1 POINT, 2 SPOT, 3 DIRECTIONAL:
//     0x004bee30 writes 1, and reads range +0xa0 and attenuation +0xa8   -> cPointLight
//     0x004befe0 writes 2, and reads the cone fields +0xbc/+0xc0/+0xc4   -> cSpotLight
//     0x004bef60 writes 3, pushes the 0x4f000000 range, NO attenuation   -> cDirectionalLight
//     0x004bedb0 writes NO light record at all                           -> cAmbientLight
// The ambient case is not a leftover guess: an ambient light has no D3D light slot, only a colour,
// which is exactly what that body uploads, and it is the smallest of the four oracle bodies (0x6c).
//
// THIS ALSO REFUTED THE OLD cLight::Apply* NAMES. ApplyPosition and ApplyDirection each set a light
// TYPE, a position, a direction AND a range -- not one property. ApplyColour was colour-only and so
// descriptively fair, but its CLASS was wrong: a shared cLight helper would be called by its siblings,
// and NO light body calls 0x004bedb0. The real shared colour helper is 0x004beef0, which the other
// three all call.
//
// Since 03.12.2026 these carry the real hierarchy (cObject + cLight, see the cLight LAYOUT note) and the
// members their SetLightInfo bodies read. cSpotLight joined them 15.12.2026.
// ---------------------------------------------------------------------------------------------

struct sInitAmbientLight : sInitCObject {
    cRGBA m_colour;                      // +0x34 [inferred] name
    sInitAmbientLight(const cRGBA &colour, int control) : sInitCObject(control), m_colour(colour) {}
    // [inferred] The record cSecondaryManager::StartFrontEnd builds at 0x00429b50: control word through its constructor.
    sInitAmbientLight(const cRGBA &colour)
        : sInitCObject(cObjectControl(0, 0, 0, 0, 0, 0, 0, 0, 0, 0), String24("NoName"), String24("")), m_colour(colour) {}
};

// The object keeps a copy of its init data and has no renderer light (PC 0x00500150; size 0x90).
struct cAmbientLight : cObject {
    sInitAmbientLight m_init;            // +0x58 [inferred] name; the colour is at +0x8c

    cAmbientLight(sInitAmbientLight *init) : cObject(9, init, 0), m_init(*init) {}
    // 0x004bedb0: reads the PACKED colour byte-by-byte at +0x8c..+0x8f, scales each by the shared
    // constant at 0x0053590c (1/255), builds four floats on the stack and hands them to 0x004dfec0.
    // The caller idiom is "store a packed colour dword at +0x8c, then call this to upload it".
    void SetLightInfo();                 // 0x004bedb0 [PS2-attested cAmbientLight::SetLightInfo()]
    virtual void InitialiseObject()      // 0x0042a360 slot 4 (PS2 0x002a6f10)
    {
        cObject::InitialiseObject();
        if (m_State.GetEditorSleepAll() == 0)
            SetLightInfo();
    }
};

// [inferred] Descriptor name; layout/defaults are the complete PC 0x40f3d0 /
// PAL 0x2b3d30 temporary, a copied sInitCObject plus three colours, position, range.
struct sInitPointLight : sInitCObject {
    sColour ambient, diffuse, specular;
    Vector position;
    sLightRange range;
    // [inferred] The caller 0x0040f3d0 builds the cObject part first, so it is the last argument.
    sInitPointLight(const sColour &ambientColour, const sColour &diffuseColour, const sColour &specularColour,
                    const Vector &pos, const sLightRange &lightRange, const sInitCObject &base)
        : sInitCObject(base), ambient(ambientColour), diffuse(diffuseColour), specular(specularColour), position(pos),
          range(lightRange) {}
};

struct cPointLight : cObject, cLight {
    virtual void InitialiseObject()              // 0x0040f740 slot 4 (PS2 0x002b4130)
    {
        if ((m_State.GetWord() & 0x800000) == 0)
            CreateLight();
        cObject::InitialiseObject();
        SetLightInfo();
        SwitchLight(!(m_State.sleepRender | m_State.editorSleepAll));
    }
    // Inlined by both manager initializers; real base and member construction.
    cPointLight(sInitPointLight *init)
        : cObject(9, init, 0), cLight(init->ambient, init->diffuse, init->specular),
          m_position(init->position), m_range(init->range) {}
    Vector       m_position;      // +0x94  -> D3DLIGHT8::Position
    sLightRange  m_range;         // +0xa0
    // 0x004bee30: same handle at +0x90 and same null-guarded this+0x58 upcast as the directional and
    // spot bodies, same 0x004beef0 colour bind. Then it tags the record with 1 (D3DLIGHT_POINT),
    // copies +0xa0 and +0xa8 into the record at +0x4c and +0x58, zeroes +0x54/+0x5c, writes 1.0f at
    // +0x50, and hands 0x004bf7c0 the light's vector at +0x94 as `v` with a ZERO vector as `dir`.
    // NULLARY __thiscall (`ret` with no operand, ecx = this, nothing pushed).
    void SetLightInfo();                 // 0x004bee30 [PS2-attested cPointLight::SetLightInfo()]
};

struct sInitDirectionalLight : sInitCObject {
    sColour ambient, diffuse, specular;  // +0x34, +0x44, +0x54
    Vector direction;                    // +0x64
    // [inferred] As sInitPointLight; the cObject part is copied twice at 0x00429c2c, so it comes in by value.
    sInitDirectionalLight(const sColour &ambientColour, const sColour &diffuseColour, const sColour &specularColour,
                          const Vector &dir, sInitCObject base)
        : sInitCObject(base), ambient(ambientColour), diffuse(diffuseColour), specular(specularColour), direction(dir) {}
};

struct cDirectionalLight : cObject, cLight {
    cDirectionalLight(sInitDirectionalLight *init)
        : cObject(9, init, 0), cLight(init->ambient, init->diffuse, init->specular),
          m_direction(init->direction) { m_direction.Normalise(); }
    virtual void InitialiseObject()              // 0x0042a2e0 slot 4 (PS2 0x002a6ea0)
    {
        if ((m_State.GetWord() & 0x800000) == 0)
            CreateLight();
        cObject::InitialiseObject();
        SetLightInfo();
        SwitchLight(!(m_State.sleepRender | m_State.editorSleepAll));
    }
    Vector       m_direction;     // +0x94  -> D3DLIGHT8::Direction
    // 0x004bef60: takes the renderer handle at +0x90, resolves this+0x58 (null-guarded), calls
    // 0x004beef0, tags the record with 3 (D3DLIGHT_DIRECTIONAL), then feeds a ZERO vector plus
    // this+0x94 (the direction) and the constant 0x4f000000 to 0x004bf7c0 -- the exact opposite
    // vector pairing from the point-light body, and it has no attenuation at all.
    void SetLightInfo();                 // 0x004bef60 [PS2-attested cDirectionalLight::SetLightInfo()]
};

// sBuilderLightDesc -- one directional-light preset (0x3c) of the two builders' preset tables (car builder
// 0x005714e8, 3 records; character builder 0x00570d88, 2 records). Each SetUpLights copies the three colour
// blocks onto the borrowed light's cLight colours and the normalised direction onto m_direction. [name inferred]
struct sBuilderLightDesc {
    sColour ambient;      // +0x00 -> cLight::m_ambient  (light +0x58)
    sColour diffuse;      // +0x10 -> cLight::m_diffuse  (light +0x68)
    sColour specular;     // +0x20 -> cLight::m_specular (light +0x78)
    Vector  dir;          // +0x30 -> cDirectionalLight::m_direction (+0x94; normalised IN PLACE, length discarded)
    // [inferred] The start-up code of both tables (0x00463ca0, 0x004677c0) builds each colour and direction as a
    // temporary and copies it in.
    sBuilderLightDesc(const sColour &amb, const sColour &diff, const sColour &spec, const Vector &direction)
        : ambient(amb), diffuse(diff), specular(spec), dir(direction) {}
};

// cSpotLight : cObject, cLight (rebased 15.12.2026; was method-only). PS2 cSpotLight::__vt 0x0039f6a0 (21 slots,
// cObject's 20 + SetDirection) pairs with PC 0x00537364. Members from SetLightInfo 0x004befe0, which copies
// each into the D3DLIGHT8 record: +0xac/+0xb4 -> Range/Attenuation1 (an sLightRange, same reads as the point
// light's at +0xa0/+0xa8), +0xbc -> Theta (+0x60), +0xc0 -> Phi (+0x64), +0xc4 -> Falloff (+0x50). [names
// inferred from the D3D fields they feed]
struct sSpotCone {
    float theta;            // +0x00  inner cone  -> D3DLIGHT8::Theta
    float phi;              // +0x04  outer cone  -> D3DLIGHT8::Phi
    float falloff;          // +0x08  -> D3DLIGHT8::Falloff
};

// A light as the renderer gets it (cRenderer::SetLight). Port only.
enum eLightType { LIGHT_POINT, LIGHT_SPOT, LIGHT_DIRECTIONAL };
struct sLightSettings {
    eLightType type;
    sColour    ambient, diffuse, specular;
    Vector     position;       // not for LIGHT_DIRECTIONAL
    Vector     direction;      // not for LIGHT_POINT
    float      range;          // LIGHT_DIRECTIONAL: 2^31, reaches everything
    float      attenuation;    // of the distance; not for LIGHT_DIRECTIONAL
    sSpotCone  cone;           // only for LIGHT_SPOT
};

struct sInitSpotLight : sInitCObject {
    sColour ambient, diffuse, specular;  // +0x34, +0x44, +0x54
    Vector position;                     // +0x64
    sLightRange range;                   // +0x70
    Vector direction;                    // +0x80
    sSpotCone cone;                      // +0x8c [inferred] type name
};

struct cSpotLight : cObject, cLight {
    Vector       m_position;      // +0x94  -> D3DLIGHT8::Position
    Vector       m_direction;     // +0xa0  -> D3DLIGHT8::Direction (SetDirection 0x004ffd40 writes it)
    sLightRange  m_range;         // +0xac
    sSpotCone    m_cone;          // +0xbc

    cSpotLight(sInitSpotLight *init)
        : cObject(9, init, 0), cLight(init->ambient, init->diffuse, init->specular),
          m_position(init->position), m_direction(init->direction), m_range(init->range),
          m_cone(init->cone) { m_direction.Normalise(); }
    virtual void InitialiseObject()              // 0x004ffd60 slot 4 (PS2 0x0032cd00)
    {
        if ((m_State.GetWord() & 0x800000) == 0)
            CreateLight();
        cObject::InitialiseObject();
        SetLightInfo();
        SwitchLight(!(m_State.sleepRender | m_State.editorSleepAll));
    }
    // 0x004befe0: the only one of the four that supplies BOTH a position (this+0x94) and a direction
    // (this+0xa0), tags the record with 2 (D3DLIGHT_SPOT), and copies the cone parameters read at
    // +0xbc, +0xc0 and +0xc4. One of its callers is cSpotLightLinker::FollowSpline(cSpline*,
    // cSpotLight*, float) at 0x00501d42, whose own signature names the class.
    void SetLightInfo();                 // 0x004befe0 [PS2-attested cSpotLight::SetLightInfo()]
    virtual void SetDirection(Vector &dir) { m_direction = dir; }   // slot 20  0x004ffd40 (PS2 0x0032c1a0)
};

LR2_CHECK(offsetof(cPointLight, m_lightIndex) == 0x90);
LR2_CHECK(sizeof(cPointLight) == 0xb0);
LR2_CHECK(offsetof(cPointLight, m_position) == 0x94);
LR2_CHECK(offsetof(cPointLight, m_range) == 0xa0);
LR2_CHECK(offsetof(cDirectionalLight, m_direction) == 0x94);
LR2_CHECK(offsetof(cSpotLight, m_range) == 0xac);
LR2_CHECK(offsetof(cSpotLight, m_cone) == 0xbc && sizeof(cSpotLight) == 0xc8);
LR2_CHECK(offsetof(cAmbientLight, m_init) == 0x58 && sizeof(cAmbientLight) == 0x90);

// Registration pointer(s) the engine/game link pass calls GetVersionNum (vtable slot 2) through.
// NAMES ATTESTED: LR2.MAP .sdata pRegisterX; PC slot value read from the image = &gRegisterX.
struct cClassRegistration;
extern cClassRegistration *pRegisterLightDir;   // 0x0054b9d8  (Lighting.cpp)
extern cClassRegistration *pRegisterLightSpot;   // 0x0054b9e0  (Lighting.cpp)
extern cClassRegistration *pRegisterLightPoint;   // 0x0054b9dc  (Lighting.cpp)
extern cClassRegistration *pRegisterModelAndSpotLight;   // 0x0054b9e4  (Lighting.cpp)

// Compiler-emitted vtables: address claims only (reloc_target_check).
extern int cRegisterLightDir_vt;          // 0x00537334 -- slots NOT read (MakeGameObj is unwritten)
extern int cRegisterLightPoint_vt;        // 0x00537344
extern int cRegisterLightSpot_vt;         // 0x00537354
extern int cRegisterModelAndSpotLight_vt; // 0x005373b8
extern int cRegisterAmbientLight_vt;      // 0x0053741c

#endif // LR2_LIGHTING_H
