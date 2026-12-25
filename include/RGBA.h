#ifndef LR2_RGBA_H
#define LR2_RGBA_H

// cRGBA -- the 4-byte colour in r, g, b, a order. Name attested by the PS2 mangling vizSetColour__FRC5cRGBA. It is
// a different type from cBGRA (BGRA.h), which has the opposite channel order. Split out of VisualizationObjects.h
// so that the light classes can embed one.
struct cBGRA;

struct cRGBA {
    unsigned char r, g, b, a;

    // Inline, so LR2.MAP has no symbol for them; the start-up code of vizColour (0x004e84a0) and of
    // CarBuilderAmbLightCol (0x00467790) shows the four byte stores.
    cRGBA() {}
    // The masks are [inferred, inlining evidence only]; they leave no code. Out-of-line copy 0x0044bda0: retail calls it in
    // cLegoWheel::UpdatePhysics (inline share 71) and expands it in the cLegoRacer constructor 0x004484b0 (share 76), so its size
    // lies between the two. With the masks it is 72, without them 56.
    cRGBA(unsigned char red, unsigned char green, unsigned char blue, unsigned char alpha)
        : r((unsigned char)red), g((unsigned char)green), b((unsigned char)blue), a((unsigned char)alpha) {}
    cRGBA(unsigned int packed)   // 0xAABBGGRR; [inferred] as in cBGRA: 0x004ec2ee stores one dword
        : r((unsigned char)packed), g((unsigned char)(packed >> 8)), b((unsigned char)(packed >> 16)), a((unsigned char)(packed >> 24)) {}
    cRGBA(const cBGRA &c);   // inline in BGRA.h
    cRGBA &operator*=(float f);   // inline in BGRA.h
};

#endif // LR2_RGBA_H
