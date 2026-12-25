// VectorCtorIterator.cpp -- 0x00401020 is NOT game source. It is the MSVC 6 compiler-emitted helper
// `vector constructor iterator', which the toolchain generates whenever an array of objects with a
// constructor has to be built. This file exists ONLY to make VC6 emit that helper so it can be
// byte-compared against the OG; there is nothing here to "reconstruct".
//
// WHY THIS MATTERS FOR THE LEDGER: include/ArrayConstruct.h carries the address under the invented
// neutral name `ArrayConstruct', collapsed there in 2026-08-01 from four different per-TU names
// (ExplosionArrayConstruct / InitElementPool / BufferInit / ParticleConstructArray). 81 call sites reach
// it. The oracle's nearest symbol, __construct_array in MSLGCC_PS2.LIB arraycondes.o (PS2 0x0025BB80,
// 0x124), is the PLAYSTATION Metrowerks runtime -- a different toolchain's different implementation of
// the same idea, so it is an analogue and not a name for this address.
//
// The OG body is the textbook MSVC shape: read count, `dec`/`js` out if empty, park ctor/size/base in
// ebx/ebp/esi, then loop `mov ecx,esi / call ebx / add esi,ebp / dec edi / jnz`, callee-cleaning 0x10.
//
// A member array of a type with a constructor is the minimal trigger.
struct sVecElem {
    sVecElem();
    int m_a;
};

struct sVecHolder {
    sVecElem m_arr[8];
    sVecHolder();
};

sVecHolder::sVecHolder()
{
}

// 0x00409190 is the OTHER half of the same story, and the same kind of thing: the three-byte
// `mov eax,ecx / ret` that MSVC ICF-folds EVERY trivial default constructor onto. It is not a function
// anyone wrote; it is what a constructor with nothing to do compiles to, deduplicated once per image.
// Defining a do-nothing constructor emits exactly those three bytes.
//
// Its address is taken 56 times in .text -- it is passed as the per-element ctor argument to the
// vector constructor iterator above from pools that have nothing to do with each other. Like its
// partner it had accumulated a different invented name in every consumer (RingElementCtor,
// OverlayElemCtor, ParticleElementCtor, gVBDesc), which is the tell for compiler output.
sVecElem::sVecElem()
{
}
