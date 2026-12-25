#ifndef LR2_BGRA_H
#define LR2_BGRA_H

// cBGRA -- the 4-byte colour (PS2 class name attested: SetColour__8cOverlayFRC5cBGRA). Split out of
// include/Overlay.h 30.11.2026 so headers that EMBED one (LegoRacer.h's surface-FX record) need not pull in
// the overlay spine. Layout unchanged.
#include "FloatToInt.h"
#include "RGBA.h"         // cRGBA -- the cBGRA(const cRGBA&) conversion

struct cBGRA {
    unsigned char b, g, r, a;

    // CONSTRUCTORS. Inline, so LR2.MAP has no symbol for them; the PC code proves the three bodies.
    // Four channels: one byte store each, in member order (cBonusVortex colours 0x00439410..0x00439500). The
    // parameter order is [inferred] from the member order: the known callers pass constants.
    // One packed 0xAARRGGBB value: an int is split with shifts (out-of-line copy 0x00474280, callers pass 0 and
    // 0xffff00), an unsigned is stored whole. The type of the literal picks the overload: cSunFlare's
    // FlareColours table (0x0046ec10) stores 0xffd08040 as one dword but each 0 as four bytes.
    cBGRA() {}
    cBGRA(unsigned char blue, unsigned char green, unsigned char red, unsigned char alpha)
        : b(blue), g(green), r(red), a(alpha) {}
    cBGRA(int packed)
        : b((unsigned char)packed), g((unsigned char)(packed >> 8)), r((unsigned char)(packed >> 16)),
          a((unsigned char)((unsigned int)packed >> 24)) {}
    cBGRA(unsigned int packed)
        : b((unsigned char)packed), g((unsigned char)(packed >> 8)), r((unsigned char)(packed >> 16)), a((unsigned char)(packed >> 24)) {}
    // The colour as Direct3D takes it: 0xAARRGGBB on every computer.
    unsigned int Packed() const { return (unsigned int)a << 24 | (unsigned int)r << 16 | (unsigned int)g << 8 | b; }
    // [inferred] A grey from 0..1, all four channels alike: eight sites convert once and store a, b, g, r.
    cBGRA(float grey) { r = g = b = a = (unsigned char)FloatToInt(grey * 255.0f); }
    // From an r,g,b,a colour, channel by channel in the SOURCE's order: cLaserEffect's ctor (PC 0x00478110, PS2
    // 0x35bd40) copies sInitLaser's cRGBA into its cBGRA member as r, g, b, a stores (+0x92, +0x91, +0x90, +0x93)
    // in both binaries. Inline, so no LR2.MAP symbol; the form (ctor vs a hand copy) is [inferred].
    cBGRA(const cRGBA &c) { r = c.r; g = c.g; b = c.b; a = c.a; }

    // [inferred] The same into an existing colour: cSea::InitialiseObject 0x004fde3c stores r, g, b, a straight into its member, the
    // alpha too although the next statement replaces it.
    void Convert(const cRGBA &c) { r = c.r; g = c.g; b = c.b; a = c.a; }

    // [inferred] Whole-word compare: cExplosionBlastRing::Initiate 0x00471f40 tests both colours against a built cBGRA(0).
    friend int operator==(const cBGRA &x, const cBGRA &y) { return x.b == y.b && x.g == y.g && x.r == y.r && x.a == y.a; }

    // Scale all four channels by a 0..1 factor. NAME ATTESTED: LR2.MAP __amu__5cBGRAFf (PS2 out-of-line copy
    // 0x00291d50): FloatToInt(f * 255), clamp to 0..255 as unsigned, then r, g, b, a each (ch * v) >> 8 --
    // that channel order is the PS2 body's and the PC inlined sites' (cStartLights::Update 0x0040edb0).
    cBGRA &operator*=(float f)
    {
        unsigned v = (unsigned int)FloatToInt(f * 255.0f);
        if (v & 0x80000000)
            v = 0;
        else if (v > 0xff)
            v = 0xff;
        r = (unsigned char)((r * v) >> 8);
        g = (unsigned char)((g * v) >> 8);
        b = (unsigned char)((b * v) >> 8);
        a = (unsigned char)((a * v) >> 8);
        return *this;
    }
};

// [inferred] The cBGRA scaling in cRGBA's channel order; inlined in cLegoTyreMarks::AddSkidding 0x0044c3a1.
inline cRGBA &cRGBA::operator*=(float f)
{
    unsigned v = (unsigned int)FloatToInt(f * 255.0f);
    if (v & 0x80000000)
        v = 0;
    else if (v > 0xff)
        v = 0xff;
    r = (unsigned char)((r * v) >> 8);
    g = (unsigned char)((g * v) >> 8);
    b = (unsigned char)((b * v) >> 8);
    a = (unsigned char)((a * v) >> 8);
    return *this;
}

inline cRGBA::cRGBA(const cBGRA &c)   // [inferred], inlined in ShieldMaterialAnimator 0x0045e6d9
{
    r = c.r;
    g = c.g;
    b = c.b;
    a = c.a;
}

#endif // LR2_BGRA_H
