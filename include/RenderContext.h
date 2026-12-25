#ifndef LR2_RENDERCONTEXT_H
#define LR2_RENDERCONTEXT_H

// sRenderContext — the PC render-context/viewport object hanging off cRenderer+0x7c, through which the
// per-effect particle batch is drawn (vtable slot 0 = DrawBatch). This is an INTERNAL DirectX8-side
// struct: the PS2 oracle has NO entry for it (0 methods — it is never a PS2 function-signature type), so
// unlike cRenderer (whose PS2 names transfer), its name/fields are [inferred] from PC behavior, not
// attested. Kept local-descriptive on purpose.
//
// SPINE HEADER: previously defined 4x (CarSmoke.h/DustPuffs.h/Sparkles.h as DrawBatch-only; FlameTrail.h
// with the two fields the flame-trail render path reads). Unified here as the union.
struct sRenderContext {
    virtual void DrawBatch(int mode, int b, void *effect, int mask);   // slot 0 (installs vptr @+0)
    char pad4[0x14 - 0x04];   // +0x04
    int  field14;             // +0x14  (shift count) [inferred]
    char pad18[0x1c - 0x18];  // +0x18
    int  field1c;             // +0x1c  [inferred]
};

#endif // LR2_RENDERCONTEXT_H
