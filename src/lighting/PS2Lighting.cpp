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

#include "FloatBits.h"
#include "PS2Renderer.h"  // gMDRenderer (0x0058b140): pDevice @+0x7b0, the sPCLight pool @+0xc6290
#include "Lighting.h"
#include <float.h>
#include "ActiveLights.h"
#include "FMemclear.h"
#include "MathsConstants.h"


// The renderer singleton, device and light records are shared through PS2Renderer.h.
// Direct3D COM calls use stdcall, including the explicit receiver on the stack.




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
    dev->SetLight((unsigned int)id, &lights[id].light);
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
    int bits = FloatBits(value) & 0x7fffffff;
    return BitsToFloat(bits);
}

// [inferred] name. The zero vector on the left gives 0 - x, as in cRenderGroup::CopyWithOffset 0x004a9300.
static inline int SameVector(const Vector &a, const Vector &b)
{
    return LightingAbs(a.x - b.x) <= 0.0001f && LightingAbs(a.y - b.y) <= 0.0001f && LightingAbs(a.z - b.z) <= 0.0001f;
}

// [inferred, inlining evidence only] Expanded in SetupLights and RestoreLights, with EnableDevice called or expanded in it.
static inline void SetActive(sPCLight *light, int on)
{
    light->flagBits.unknown2 = (unsigned short)on;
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
        active.mask &= ~(1u << candidates[furthest]);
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

// The next three take what cLight's functions did with the device: SetLightInfo 0x004bee30, 0x004bef60 and 0x004befe0 with 0x004beef0,
// DeleteLight 0x004bed00, SwitchLight 0x004bed30.
void cPS2Renderer::SetLight(int index, const sLightSettings &settings)
{
    D3DLIGHT8 *light = &lights[index].light;
    fmemclear(light, sizeof(D3DLIGHT8));
    light->Ambient.r  = settings.ambient.r;
    light->Ambient.g  = settings.ambient.g;
    light->Ambient.b  = settings.ambient.b;
    light->Diffuse.r  = settings.diffuse.r;
    light->Diffuse.g  = settings.diffuse.g;
    light->Diffuse.b  = settings.diffuse.b;
    light->Specular.r = settings.specular.r;
    light->Specular.g = settings.specular.g;
    light->Specular.b = settings.specular.b;
    switch (settings.type) {
    case LIGHT_DIRECTIONAL:
        light->Type = D3DLIGHT_DIRECTIONAL;
        break;
    case LIGHT_POINT:
        light->Type = D3DLIGHT_POINT;
        light->Range = settings.range;
        light->Attenuation1 = settings.attenuation;
        light->Falloff = 1.0f;
        break;
    case LIGHT_SPOT:
        light->Type = D3DLIGHT_SPOT;
        light->Range = settings.range;
        light->Attenuation1 = settings.attenuation;
        light->Theta = settings.cone.theta;
        light->Phi = settings.cone.phi;
        light->Falloff = settings.cone.falloff;
        break;
    }
    CommitLight(index, &settings.position, &settings.direction, settings.range);
}

void cPS2Renderer::DeleteLight(int light)
{
    if (pDevice != 0)
        ReleaseLight((unsigned int)light);
}

void cPS2Renderer::SwitchLight(int index, int on)
{
    sPCLight *light = LookupLight(index);
    light->EnableDevice(on);
    light->flagBits.switchedOn = (unsigned short)on;
}
