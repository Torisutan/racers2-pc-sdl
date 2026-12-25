#ifndef LR2_ARRAYCONSTRUCT_H
#define LR2_ARRAYCONSTRUCT_H

// Generic array-element construction helpers, shared across many TUs (explosion rings, overlay-texture
// pools, particle pools, flame-trail records, character-builder overlay props, weapon slizer...). Both are
// declared-only here (reloc-masked externs); neither has a golden. They previously carried a different name
// per consuming TU -- ExplosionArrayConstruct / InitElementPool / BufferInit / ParticleConstructArray for
// 0x00401020, and RingElementCtor / OverlayElemCtor / ParticleElementCtor / gVBDesc for 0x00409190.
// Collapsed to one neutral name each 2026-08-01 (see docs/ai/kickoff-loose-ends.md task B).

// 0x00401020 -- the generic array-element construct loop. __stdcall, callee-cleans 0x10. Analogous to the
// PS2 build's __construct_array (MSLGCC_PS2.LIB arraycondes.o). Body (verified from disassembly): for i in
// [0, count): ECX = base + i*elemSize; call elemCtor (__thiscall, element ptr in ecx). base/elemSize/count
// are (arg1, arg2, arg3) -- the loop counts arg3. Several old declarations had elemSize/count NAMED in the
// wrong order; the emitted push sequence is identical either way (all three are 4-byte args).
extern void __stdcall ArrayConstruct(void *base, int elemSize, int count, void (*elemCtor)());

// 0x00409190 -- the trivial POD element constructor. __fastcall, body is `return this` (mov eax,ecx; ret,
// 3 bytes). MSVC ICF-folds every trivial/POD default ctor to this single address, which is why one symbol
// is passed as the per-element ctor from all the unrelated pools above. NOT specific to any one element type.
extern void TrivialElementCtor();

#endif // LR2_ARRAYCONSTRUCT_H
