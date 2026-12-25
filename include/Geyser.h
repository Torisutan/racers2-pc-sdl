#ifndef LR2_GEYSER_H
#define LR2_GEYSER_H

// cEffectGeyser -- owner Geyser.cpp (PS2 oracle Geyser.cpp; methods __13cEffectGeyser). Held by
// cEffectsManager::geyser (+0x7c), which creates/initialises/updates/renders/destroys it.
// Promoted from a .cpp-local definition, layout unchanged (0x24).
struct cGeyserObject;
struct Vector;
struct cBGRA;

struct cEffectGeyser {
    int            m_running;      // +0x00
    cGeyserObject *m_geysers[8];   // +0x04..+0x20

    cEffectGeyser();     // FUN_00477fd0
    ~cEffectGeyser();    // FUN_00478010
    // NAMES CORRECTED t539 -- these were rotated by one against the oracle. See the block comment on
    // cEffectGeyser::Shutdown below for the four independent signals that decide the mapping.
    void Initialise();   // FUN_00478030
    void Shutdown();     // FUN_00478050  (was mis-named Update)
    int  Update();       // FUN_00478070  (was mis-named Render)
    void Render();       // FUN_00478090  (had NO row at all before t539)

    // 0x004780b0 -- DECLARED ONLY. ORACLE-ATTESTED: LR2.MAP 12413
    // `MakeGeyser__13cEffectGeyserFRC6VectorRC5cBGRAf` is a Geyser.cpp symbol, and the signature it demangles
    // to -- (const Vector&, const cBGRA&, float) -- is exactly the three arguments the factory below pushes.
    // The address itself is INFERRED from the factory's call displacement, not attested.
    void MakeGeyser(const Vector &pos, const cBGRA &colour, float t);
};

// Registration pointer(s) the engine/game link pass calls GetVersionNum (vtable slot 2) through.
// NAMES ATTESTED: LR2.MAP .sdata pRegisterX; PC slot value read from the image = &gRegisterX.
struct cClassRegistration;
extern cClassRegistration *pRegisterGeyser;   // 0x005477e0  (Geyser.cpp)

// Compiler-emitted vtable: address claim only (reloc_target_check); no code reads it.
extern int cRegisterGeyser_vt;      // 0x00532f70 -- slots NOT read

#endif // LR2_GEYSER_H
