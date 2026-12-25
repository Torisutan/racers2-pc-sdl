// PS2Lighting.cpp -- the cLight family. PS2 oracle: PS2 Lighting.cpp.
//
// RENAMED FROM Lighting.cpp AT t1258, AND THE FIRST LINE WAS STALE BY NINE BODIES: it still read
// "EMPTY PENDING RE-LOCATION" from a 2026-08-01 correction, while the file holds cLight::SwitchLight,
// the three *Light::SetLightInfo overloads and five PC-named sLightTable helpers.
//
// `Lighting.cpp` AND `PS2 Lighting.cpp` ARE TWO DIFFERENT ORACLE COMPILANDS (t1235). Every one of
// this file's four oracle-named bodies is attested `found in PS2 Lighting.cpp`, and NOT ONE of the
// eleven rows LR2.MAP attributes to plain `Lighting.cpp` -- the cRegisterLight* family at
// 0x004ff980..0x005001a0 -- has a `src` at all: that compiland is entirely unreconstructed, so
// nothing was displaced by taking this name.
//
// ⚠ include/Lighting.h KEEPS ITS NAME: seven files include it, a header need not match a compiland,
// and it declares types for both halves of the split.
//
// **CORRECTION 2026-08-01 (retained for the record).** This file once held one function,
// `cRegisterLightSpot::MakeGameObj` @0x478b60.
// That address is actually `cRegisterLaser::MakeGameObj` (Laser.cpp), and the ctor it calls (0x00478110)
// is cLaserEffect's -- both moved to src/laser/Laser.cpp. See include/Lighting.h for the three checks that
// settle it. The real cRegisterLightSpot::MakeGameObj is ~484 bytes on PS2 and has not been located on PC.
//
// The golden that lived here moved with the code and was re-blessed under the corrected mangled name.

#include "PS2Renderer.h"  // gMDRenderer (0x0058b140): pDevice @+0x7b0, the sPCLight pool @+0xc6290
#include "Lighting.h"
#include <float.h>
#include "ActiveLights.h"
#include "FMemclear.h"
#include "MathsConstants.h"


// The renderer singleton, device and light records are shared through PS2Renderer.h.
// Direct3D COM calls use stdcall, including the explicit receiver on the stack.

// 0x004beef0 is a FREE __cdecl function, not a method: the OG sets no ecx for it and the CALLER cleans up
// (`add esp,8` after the call). Two arguments, leftmost is the resolved record.
extern void LightBind4beef0(D3DLIGHT8 *light, const cLight *src);



// cPS2Renderer::CommitLight (0x004bf7c0) writes the range,
// weight, the position vector and the direction vector into the per-light record, then hand the record to
// the host. cDirectionalLight::SetLightInfo (31h) is the caller.
//
// FIRST FUNCTION IN THIS BAND WITH A ROWED NEIGHBOUR ON BOTH SIDES: Resolve4bf7a0 (31j) ends EXACTLY at
// 0x004bf7c0, and this body + 13 `90` pad bytes runs exactly to Lookup (31i) at 0x004bf840.
//
// SHAPES PINNED FROM THE BYTES:
//  (1) THE DISPATCH IS THE SAME __stdcall FUNCTION-POINTER-TABLE SHAPE AS SwitchLight'S (31f), but reached
//      through a MEMBER (this+0x7b0) instead of the global: `mov ecx,[ecx+0x7b0]` / `push ecx` (leftmost
//      argument) / `mov esi,[ecx]` (the TABLE) / `call [esi+0xb0]`, and NO `add esp` -- callee-cleaned.
//      The host is loaded ONCE, so it is a named local.
//  (2) EACH VECTOR IS COPIED VIA A BIASED CURSOR: the first element uses the full displacement
//      (`mov [eax+0xc62cc],ebx`) and a `lea esi,[eax+0xc62cc]` then serves elements 1 and 2 as [esi+4] and
//      [esi+8]. Plain element-wise assignment through a float* produces exactly that.
//  (3) The copies are INTERLEAVED with the argument pushes -- MSVC scheduling, free from source order.
void cPS2Renderer::CommitLight(int id, const Vector *pos, const Vector *dir, float range)
{
    // Whole-vector copies (one scratch register, biased `lea` cursor): Vector and D3DVECTOR are the same
    // three floats, and the PC code hands the engine Vector straight to the D3D struct.
    lights[id].range = range;
    lights[id].light.Position = *(const D3DVECTOR *)pos;
    lights[id].light.Direction = *(const D3DVECTOR *)dir;
    IDirect3DDevice8 *dev = pDevice;
    dev->SetLight(id, &lights[id].light);
}

// [inferred] PC-only D3D helper: clear a D3DLIGHT8 record, then map cLight's ambient, diffuse and
// specular colors into the three D3D color fields. Ghidra's PC body clears 0x1a dwords and copies three
// dwords to each destination color. No PS2 twin exists.
void LightBind4beef0(D3DLIGHT8 *light, const cLight *src)
{
    fmemclear(light, sizeof(D3DLIGHT8));
    light->Ambient.r  = src->m_ambient.r;     // +0x24 <- +0x00
    light->Ambient.g  = src->m_ambient.g;
    light->Ambient.b  = src->m_ambient.b;
    light->Diffuse.r  = src->m_diffuse.r;     // +0x04 <- +0x10
    light->Diffuse.g  = src->m_diffuse.g;
    light->Diffuse.b  = src->m_diffuse.b;
    light->Specular.r = src->m_specular.r;    // +0x14 <- +0x20
    light->Specular.g = src->m_specular.g;
    light->Specular.b = src->m_specular.b;
}

// PC-only renderer light-pool operations. PS2 cLight::CreateLight/DeleteLight use the distinct
// SetResourcePreAlloc/SetResourceRelease path; the PC scans its embedded D3D light records.
// OG 0x004bf0a0
int cPS2Renderer::AllocateLight()
{
    int i;
    sPCLight *light;
    for (i = 0, light = lights; i < 32; i++, light++) {
        if (!light->flagBits.inUse) {
            lightPoolTail = i + 1;
            light->flags = 1;
            light->EnableDevice(1);
            light->flagBits.switchedOn = 1;
            return light->slot;
        }
    }
    return 0;
}

// OG 0x004bf0f0
void cPS2Renderer::ReleaseLight(unsigned int id)
{
    sPCLight *light = &lights[id];
    light->EnableDevice(0);
    light->flags = 0;
    if (id == lightPoolTail - 1)
        lightPoolTail--;
}

static inline float LightingAbs(float value)   // [inferred]
{
    int bits = *(int *)&value & 0x7fffffff;
    return *(float *)&bits;
}

// [inferred] name. The zero vector on the left gives 0 - x, as in cRenderGroup::CopyWithOffset 0x004a9300.
static inline int SameVector(const Vector &a, const Vector &b)
{
    return LightingAbs(a.x - b.x) <= 0.0001f && LightingAbs(a.y - b.y) <= 0.0001f && LightingAbs(a.z - b.z) <= 0.0001f;
}

// [inferred, inlining evidence only] Expanded in SetupLights and RestoreLights, with EnableDevice called or expanded in it.
static inline void SetActive(sPCLight *light, int on)
{
    light->flagBits.unknown2 = on;
    light->EnableDevice(on);
}

// Name from the PS2 link map, a function of this file that is unused there. Switch on the lights of a set worked out before; retail
// expands it in SetupLights and reads through `this`, so it is a member here.
inline void cPS2Renderer::SetActiveLightsToHardware(cActiveLights &active)
{
    sPCLight *light = lights;
    for (int i = 0; i < lightPoolTail; i++, light++) {
        if ((active.mask >> i) & 1) {
            SetActive(light, 1);
        } else {
            SetActive(light, 0);
        }
    }
    globalLightDirection = active.direction;
}

// cPS2Renderer::SetupLights(const Vector*, float, int, cActiveLights&)  (0x004bf150, slot 15; PS2 0x00223560). Turn on
// the lights that reach an object: all that shine everywhere and the nearest of the others, at most four together. The mask
// is kept, so the choice is made once. For an object with a solid shadow the lights are also added up to one direction.
// The range is compared with the 2^31 that a directional light gets from cDirectionalLight::SetLightInfo.
void cPS2Renderer::SetupLights(const Vector *position, float radius, int solidShadow, cActiveLights &active)
{
    if (active.mask != 0xffffffff) {
        SetActiveLightsToHardware(active);
        return;
    }

    Vector direction(0.0f, 0.0f, 0.0f);
    Vector delta;
    Vector towards;
    int candidates[32];
    int numCandidates = 0;
    int numLights = 0;
    active.mask = 0;
    sPCLight *light = lights;
    for (int i = 0; i < lightPoolTail; i++, light++) {
        if (light->flagBits.switchedOn == 1) {
            float range = light->range;
            if (range == 2147483647.0f) {
                if (solidShadow == 1)
                    direction += *(const Vector *)&light->light.Direction;
                active.mask |= 1 << i;
                SetActive(light, 1);
                numLights++;
            } else {
                delta = *position;
                delta -= *(const Vector *)&light->light.Position;
                float distance = delta.GetLengthSquared();
                float reach = light->range;
                reach += radius;
                float reachSquared = reach * reach;
                if (reachSquared > distance) {
                    if (solidShadow == 1 && delta.GetLengthSquared() > 0.001f) {
                        distance = 1.0f - distance / reachSquared;
                        if (light->light.Type == D3DLIGHT_SPOT)
                            distance *= 0.25f;
                        towards = delta;
                        towards.Normalise();
                        towards *= distance;
                        direction += towards;
                    }
                    if (numCandidates < 32) {
                        candidates[numCandidates++] = i;
                        active.mask |= 1 << i;
                        SetActive(light, 1);
                        numLights++;
                    } else {
                        SetActive(light, 0);
                    }
                } else {
                    SetActive(light, 0);
                }
            }
        }
    }

    if (solidShadow == 1) {
        if (SameVector(Vector(0.0f, 0.0f, 0.0f), direction))
            direction = Vector(0.35f, -1.0f, 0.35f);
        direction.Normalise();
        globalLightDirection = active.direction = direction;
    }

    while (numLights > 4) {
        int furthest = -1;
        float furthestDistance = 0.0f;
        int j;
        for (j = 0; j < numCandidates; j++) {
            delta = *position;
            delta -= *(const Vector *)&lights[candidates[j]].light.Position;
            float distance;
            if ((distance = delta.GetLengthSquared()) > furthestDistance) {
                furthestDistance = distance;
                furthest = j;
            }
        }
        if (furthest == -1)
            break;
        active.mask &= ~(1 << candidates[furthest]);
        SetActive(&lights[candidates[furthest]], 0);
        numCandidates--;
        numLights--;
        for (j = furthest; j < numCandidates; j++)
            candidates[j] = candidates[j + 1];
    }
}

// OG 0x004bf6e0: gives a new device all lights again. Name [inferred].
void cPS2Renderer::RestoreLights()
{
    pDevice->LightEnable(31, 1);
    pDevice->LightEnable(31, 0);

    sPCLight *light = lights;
    for (int i = 0; i < lightPoolTail; i++, light++) {
        if (light->flagBits.inUse == 1) {
            pDevice->SetLight(light->slot, &light->light);
            if (light->flagBits.switchedOn) {
                SetActive(light, 1);
            }
            pDevice->LightEnable(light->slot, light->flagBits.switchedOn);
        } else {
            pDevice->LightEnable(light->slot, 0);
        }
    }
}

// cPS2Renderer::GetD3DLight(int, D3DLIGHT8**)  (OG 0x004bf7a0, 0x20) -- hand back a pointer 8 bytes into the
// same per-light record Lookup returns. cDirectionalLight::SetLightInfo (31h) calls it and then writes 3 through the result.
//
// 0xc6298 IS NOT AN ARBITRARY CONSTANT: it is 0x1c4f * 0x70 + 8, i.e. exactly Lookup's array base bias
// plus 8. Written as the literal the `lea` encodes rather than as the factored expression -- the factored
// form would assert a source-level relationship the bytes do not show (the OG does NOT call Lookup here;
// there is no call at all, just arithmetic).
//
// SHAPES PINNED FROM THE BYTES:
//  (1) The `* 0x70` is strength-reduced by MSVC exactly as in Lookup (`lea [eax*8]` / `sub` / `shl 4`).
//  (2) ONE `lea eax,[edx+ecx+0xc6298]` folds `this`, the scaled index and the bias together.
//  (3) `handle` is read FIRST, but `out` is read LATE -- `mov ecx,[esp+8]` lands AFTER the whole address
//      is computed, immediately before the store (the 30f read-late-at-first-use shape).
void cPS2Renderer::GetD3DLight(int id, D3DLIGHT8 **out)
{
    *out = &lights[id].light;
}

// cPS2Renderer::LookupLight(int)  (OG 0x004bf840, 0x1b) -- map a light id to its record: a plain indexer into an
// array embedded in the manager, stride 0x70, biased by 0x1c4f elements. SwitchLight (31f) calls it.
//
// SHAPES PINNED FROM THE BYTES:
//  (1) THE MULTIPLY IS STRENGTH-REDUCED BY MSVC ITSELF: `lea eax,[edx*8]` / `sub eax,edx` / `shl eax,4`
//      is (8k - k) << 4 = 112k = 0x70*k. Writing the plain `* 0x70` produces it -- no hand-reduction.
//  (2) `this` IS ADDED LAST (`add eax,ecx` immediately before `ret 4`), and the id is read from [esp+4]
//      as the very first instruction, before anything else touches a register.
//
// Not declared inline: this TU's own SwitchLight calls it and the OG emits a real CALL.
sPCLight *cPS2Renderer::LookupLight(int id)
{
    return &lights[id];
}

// cDirectionalLight::SetLightInfo()  (OG 0x004bef60, 0x7e) -- push the light's placement to the renderer:
// resolve the per-light record from the renderer handle at +0x90, bind it to the light's sub-object at
// +0x58, tag it 3, then hand the renderer a ZERO position vector, the direction at +0x94, and a 2^31 weight.
//
// NAME ORACLE-ATTESTED (t672). It was declared cLight::ApplyDirection [inferred] until then; the tag 3
// it writes is D3DLIGHT_DIRECTIONAL, and LR2.MAP has cDirectionalLight::SetLightInfo() 0x2231D0 nullary.
// The old name was refuted by its own body: this sets a TYPE, a position, a direction AND a range.
//
// SHAPES PINNED FROM THE BYTES:
//  (1) BOTH manager calls carry `mov ecx,0x0058b140` -- the SAME object SwitchLight's Lookup and
//      cAmbientLight::SetLightInfo's SetColour hang off. Ghidra printed neither receiver.
//  (2) 0x004beef0 IS A FREE __cdecl FUNCTION, not a method: no ecx is set and the CALLER cleans up with
//      `add esp,8`. Its two manager siblings are callee-cleaned. Three calls, two calling conventions.
//  (3) `test esi,esi / jz / lea eax,[esi+0x58] / jmp / xor eax,eax` IS AN UPCAST OF `this`, not
//      hand-written logic -- it is exactly what MSVC emits when a pointer is adjusted to a sub-object at a
//      non-zero offset and must stay null if the pointer was null. Written as the ternary rather than by
//      inventing an inheritance edge the tree has no evidence for.
//  (4) `push 0x4f000000` is a FLOAT LITERAL (2^31), not an integer constant.
//  (5) The three zero stores are emitted AFTER the four argument pushes, but `lea edx,[esp+8]` (the
//      vector's base) is computed BEFORE them and held across -- MSVC scheduling, free from plain source.
void cDirectionalLight::SetLightInfo()
{
    D3DLIGHT8 *rec;
    Vector zero;
    gMDRenderer.GetD3DLight(m_lightIndex, &rec);
    LightBind4beef0(rec, this);        // the null-guarded cLight upcast (3)
    rec->Type = D3DLIGHT_DIRECTIONAL;
    zero.x = 0.0f;
    zero.y = 0.0f;
    zero.z = 0.0f;
    gMDRenderer.CommitLight(m_lightIndex, &zero, &m_direction, 2147483648.0f);
}

// cPointLight::SetLightInfo()  (OG 0x004bee30, 0xbb bytes, ends 0x004beeea then FIVE `90`) -- push the
// point light's state to the renderer.
//
// NAME ORACLE-ATTESTED (t672). It was declared cLight::ApplyPosition [inferred] until then; the tag 1 it
// writes is D3DLIGHT_POINT, and LR2.MAP has cPointLight::SetLightInfo() 0x2230F0 nullary. It is the only
// one of the four that reads an attenuation at +0xa8.
//
// **IT IS cDirectionalLight::SetLightInfo's TWIN, AND THE DIFFERENCES ARE THE WHOLE POINT.** Same handle at +0x90, same
// null-guarded `this+0x58` upcast (the 31h shape MSVC emits for a sub-object adjustment that must stay
// null), same LightBind4beef0 call with the same argument order. Then it diverges:
//  (1) it tags the record with **1** where the directional body writes 3;
//  (2) it copies +0xa0 and +0xa8 into the record at +0x4c and +0x58, zeroes +0x54 and +0x5c, and writes
//      1.0f at +0x50 -- a block the directional body has no counterpart for;
//  (3) **the Apply4bf7c0 arguments are the OPPOSITE PAIRING**: the light's vector at +0x94 goes in as `v`
//      and the ZERO vector as `dir`, where the directional body passes zero as `v` and +0x94 as `dir`. That
//      swap is what makes this the position/point-light path.
// The weight argument is `[this+0xa0]` reinterpreted as a float, not a literal.
//
// NULLARY __thiscall: bare `ret`, ecx = this, nothing pushed. `add esp,8` after the LightBind4beef0 call
// confirms that callee is __cdecl and caller-cleaned, exactly as 34i banked it.
void cPointLight::SetLightInfo()
{
    D3DLIGHT8 *rec;
    gMDRenderer.GetD3DLight(m_lightIndex, &rec);
    LightBind4beef0(rec, this);
    rec->Type = D3DLIGHT_POINT;
    rec->Range = m_range.range;
    rec->Attenuation0 = 0.0f;
    rec->Attenuation1 = m_range.attenuation;
    rec->Attenuation2 = 0.0f;
    rec->Falloff = 1.0f;
    const Vector direction(0.0f, 0.0f, 0.0f);
    gMDRenderer.CommitLight(m_lightIndex, &m_position, &direction, m_range.range);
}

// cSpotLight::SetLightInfo()  (OG 0x004befe0, 0xbd bytes, ends `c3` at 0x004bf09c) -- push the spot light's
// state to the renderer. NAME ORACLE-ATTESTED (LR2.MAP cSpotLight::SetLightInfo() 0x223310, nullary).
// The point-light twin with the spot additions: tag 2 (D3DLIGHT_SPOT); Range/Attenuation0..2 exactly as the
// point light (but from the sLightRange at +0xac); then Theta, Phi and Falloff from +0xbc/+0xc0/+0xc4 (no
// 1.0f literal -- the falloff is a member); and CommitLight gets the REAL position and direction, no zero
// vector, so there is no local frame beyond `rec` (`push ecx` as the 4-byte slot).
void cSpotLight::SetLightInfo()
{
    D3DLIGHT8 *rec;
    gMDRenderer.GetD3DLight(m_lightIndex, &rec);
    LightBind4beef0(rec, this);
    rec->Type = D3DLIGHT_SPOT;
    rec->Range = m_range.range;
    rec->Attenuation0 = 0.0f;
    rec->Attenuation1 = m_range.attenuation;
    rec->Attenuation2 = 0.0f;
    rec->Theta = m_cone.theta;
    rec->Phi = m_cone.phi;
    rec->Falloff = m_cone.falloff;
    gMDRenderer.CommitLight(m_lightIndex, &m_position, &m_direction, m_range.range);
}

// cAmbientLight::SetLightInfo()  (OG 0x004bedb0, 0x7e) -- unpack the light's colour and upload it.
//
// NAME ORACLE-ATTESTED (t672). It was declared cLight::ApplyColour [inferred] until then. That name was
// descriptively fair -- the body really does only colour -- but its CLASS was wrong: a shared cLight
// helper would be called by its siblings, and NO light body calls this one. They all call 0x004beef0
// instead, which is the real shared colour bind. An AMBIENT light writes no D3D light record at all,
// only a colour, which is exactly this body; LR2.MAP has cAmbientLight::SetLightInfo() 0x223080 nullary
// and it is the smallest of the four at 0x6c. The colour is
// stored PACKED as four bytes at +0x8c..+0x8f; each is widened and scaled by 1/255 into four contiguous
// stack floats, and a pointer to the first is handed to the light manager.
//
// SHAPES PINNED FROM THE BYTES:
//  (1) THE CALL IS A THISCALL ON THE SAME MANAGER OBJECT AS SwitchLight'S LOOKUP: `mov ecx,0x0058b140`
//      sits at offset 53, well before the call. Ghidra rendered it `FUN_004dfec0(&local_10)` with no
//      receiver at all -- the sixth consecutive tick in which it dropped one.
//  (2) EACH BYTE IS ZERO-EXTENDED VIA `xor reg,reg` + `mov reg8,[..]`, spilled to a scratch int slot and
//      `fild`ed -- i.e. an `unsigned char` widened to int then converted, not a float load.
//  (3) The four results land at [esp+4/8/0xc/0x10] (post-`push` displacements +0xc/+0x10/+0x14), one
//      contiguous block whose base is what `lea eax,[esp+4]` passes. The scratch int slot sits BELOW it.
//  (4) Stack accounting: `sub esp,0x14`, `push` the pointer, callee pops the argument, `add esp,0x14`.
void cAmbientLight::SetLightInfo()
{
    sColour c;
    c.r = m_init.m_colour.r * (1.0f / 255.0f);
    c.g = m_init.m_colour.g * (1.0f / 255.0f);
    c.b = m_init.m_colour.b * (1.0f / 255.0f);
    c.a = m_init.m_colour.a * (1.0f / 255.0f);
    gMDRenderer.SetAmbientColour(c);
}

// cLight::CreateLight() and DeleteLight() (PC 0x004bece0 / 0x004bed00; PS2 0x00222e80 / 0x00222f20).
// The PC manager allocates a D3D light slot through the renderer's embedded pool. DeleteLight keeps the
// PC device-present guard before releasing and clearing the cached handle.
void cLight::CreateLight()
{
    m_lightIndex = gMDRenderer.AllocateLight();
}

void cLight::DeleteLight()
{
    if (m_lightIndex != -1 && gMDRenderer.pDevice != 0) {
        gMDRenderer.ReleaseLight(m_lightIndex);
        m_lightIndex = -1;
    }
}

// cLight::SwitchLight(unsigned int)  (OG 0x004bed30, 0x7f; PS2-attested cLight::SwitchLight(unsigned int))
// -- turn the light on or off. Both arms look up the same per-light record, register/deregister it with
// the host the first time, flip the on-bit, and cache the requested state at +0x30.
//
// SHAPES PINNED FROM THE BYTES:
//  (1) THE FLAGS FIELD IS AN `unsigned short`, AND THAT IS WHY THE TWO ARMS USE DIFFERENT WIDTHS. The
//      set arm emits `or byte [esi],8` / `or byte [esi],2` (the constants fit the low byte), while the
//      clear arm needs `and word [esi],0xfff7` / `and word [esi],0xfffd` (~8 is 16-bit wide). One field,
//      one type -- the width split is MSVC's, not the source's. The decompiler typed it `byte*` in one
//      arm and `ushort*` in the other, which is what gave the game away.
//  (2) `mov [edi+0x30],ebx` STORES THE PARAMETER, in BOTH arms -- not the literal 1. The decompiler
//      constant-folded it to `= 1` in the on-arm because `on == 1` is known there.
//  (3) The lookup's receiver and argument (`mov ecx,0x0058b140`, `mov eax,[edi+0x38]`, `push eax`) sit
//      ABOVE the `jne`, shared by both arms -- MSVC hoisting the common setup out of a call that the
//      source writes once per arm. Two `call` sites, one push.
//  (4) TWO EXITS, each with its own `pop`/`ret 4`.
void cLight::SwitchLight(unsigned int on)
{
    if (on == 1) {
        sPCLight *light = gMDRenderer.LookupLight(m_lightIndex);
        light->EnableDevice(1);
        light->flagBits.switchedOn = 1;
    } else {
        sPCLight *light = gMDRenderer.LookupLight(m_lightIndex);
        light->EnableDevice(0);
        light->flagBits.switchedOn = 0;
    }
    m_on = on;
}

// OG 0x004bf860. No PS2 counterpart; the name is [inferred]. The strongest colour channel of the directional lights that
// SetupLights has chosen, for the terrain (called by 0x004ea690).
float cPS2Renderer::GetDirectionalBrightness()
{
    sColour total;
    total.r = total.g = total.b = 0.0f;
    int i;
    sPCLight *light;
    for (i = 0, light = lights; i < lightPoolTail; i++, light++) {
        if (light->flagBits.unknown2 == 1 && light->light.Type == D3DLIGHT_DIRECTIONAL) {
            total.r += light->light.Diffuse.r;
            total.g += light->light.Diffuse.g;
            total.b += light->light.Diffuse.b;
        }
    }
    return max(max(total.r, total.g), total.b);
}
