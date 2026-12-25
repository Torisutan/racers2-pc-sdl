#ifndef LR2_WAVEFORMS_H
#define LR2_WAVEFORMS_H

// Waveforms.cpp — cWaveForm and its six shape subclasses, plus the factory that picks between them.
// PS2 oracle: Waveforms.cpp / cWaveForm (LR2.MAP). Every class name and the type->class mapping below is
// ATTESTED: the twin of cWaveForm::Factory names each vtable it installs
// (__vt__17cWaveFormTriangle, __vt__15cWaveFormSquare, __vt__12cWaveFormSaw, __vt__15cWaveFormInvSaw,
// __vt__14cWaveFormNoise, __vt__12cWaveFormSin), so the arm-to-class map is read off the oracle rather
// than inferred from the PC's bare vtable addresses.

// sInitWaveForm — the factory's input. Only the type selector is interpreted; the other four dwords are
// copied verbatim into the constructed waveform at +0x04..+0x10. Field NAMES beyond `type` are left
// neutral: this is the only call site seen so far, so naming them would be inventing meaning.
struct sInitWaveForm {
    int   type;   // +0x00  1=Triangle, 2=Square, 3=Saw, 4=InvSaw, 5=Noise, anything else=Sin
    float f04;    // +0x04  -> cWaveForm::f04 (floats: every Evaluate body reads them with fld/fadd/fmul)
    float f08;    // +0x08
    float f0c;    // +0x0c
    float f10;    // +0x10
};

// cWaveForm -- ABSTRACT base (PC vtable 0x00533174 = { ??_G 0x0047aed0, _purecall, _purecall }), 0x18 bytes
// (Factory allocates 0x18). Real polymorphic hierarchy since 04.12.2026: the PS2 Factory twin stores
// __vt__9cWaveForm, copies init +4..+0x10, then stores the derived vtable -- the base ctor copies the
// parameters, the derived ctors are empty. Written as MEM-INITIALIZERS: that is the form whose PC codegen
// drops the dead base vptr store and keeps the OG's interleaved load/store order (a ctor BODY keeps both
// vptr stores, measured 04.12.2026). Field names stay neutral (roles [inferred] from the Evaluate bodies:
// f04 output offset, f08 amplitude, f0c phase offset, f10 frequency, f14 phase accumulator).
struct cWaveForm {
    float f04;    // +0x04
    float f08;    // +0x08
    float f0c;    // +0x0c
    float f10;    // +0x10
    float f14;    // +0x14  phase accumulator (Evaluate) / addend (PhaseEvaluate); not set by the ctor

    cWaveForm(const sInitWaveForm &init) : f04(init.f04), f08(init.f08), f0c(init.f0c), f10(init.f10) {}
    virtual ~cWaveForm() {}                         // slot 0  (??_G 0x0047aed0; shared by all six shapes)
    virtual float Evaluate(float t) = 0;            // slot 1
    virtual float PhaseEvaluate(float phase) = 0;   // slot 2

    // 0x0047ad80 (PS2 Factory__9cWaveFormFRC13sInitWaveForm). STATIC -- the PC function takes no `this`
    // and is __cdecl, which is what MSVC emits for a static member.
    static cWaveForm *Factory(const sInitWaveForm &init);
};

// The six shapes (PS2 __vt__17cWaveFormTriangle ... __vt__12cWaveFormSin, all named by the Factory twin).
struct cWaveFormTriangle : cWaveForm {   // vtable 0x00533168, type 1
    cWaveFormTriangle(const sInitWaveForm &init) : cWaveForm(init) {}
    float Evaluate(float t);             // 0x0047af50
    float PhaseEvaluate(float phase);    // 0x0047afb0 (PS2 0x0035D0F0)
};
struct cWaveFormSquare : cWaveForm {     // vtable 0x0053315c, type 2
    cWaveFormSquare(const sInitWaveForm &init) : cWaveForm(init) {}
    float Evaluate(float t);             // 0x0047aff0 (PS2 0x0035D1A0)
    float PhaseEvaluate(float phase);    // 0x0047b050 (PS2 0x0035D270)
};
struct cWaveFormSaw : cWaveForm {        // vtable 0x00533150, type 3
    cWaveFormSaw(const sInitWaveForm &init) : cWaveForm(init) {}
    float Evaluate(float t);             // 0x0047b090 (PS2 0x0035D2C0)
    float PhaseEvaluate(float phase);    // 0x0047b0d0 (PS2 0x0035D380)
};
struct cWaveFormInvSaw : cWaveForm {     // vtable 0x00533144, type 4
    cWaveFormInvSaw(const sInitWaveForm &init) : cWaveForm(init) {}
    float Evaluate(float t);             // 0x0047b0f0 (PS2 0x0035D3C0)
    float PhaseEvaluate(float phase);    // 0x0047b130 (PS2 0x0035D480)
};
struct cWaveFormNoise : cWaveForm {      // vtable 0x00533138, type 5
    cWaveFormNoise(const sInitWaveForm &init) : cWaveForm(init) {}
    float Evaluate(float t);             // 0x0047b150
    float PhaseEvaluate(float phase);    // 0x0047b1c0 (PS2 0x0035D5E0)
};
struct cWaveFormSin : cWaveForm {        // vtable 0x0053312c, default
    cWaveFormSin(const sInitWaveForm &init) : cWaveForm(init) {}
    float Evaluate(float t);             // 0x0047aef0 (PS2 0x0035CEB0)
    float PhaseEvaluate(float phase);    // 0x0047af30 (PS2 0x0035CF80)
};

#endif // LR2_WAVEFORMS_H
