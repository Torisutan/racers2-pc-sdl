// IntSqrt.cpp -- a free integer-square-root helper (OG 0x0049dca0, __cdecl). No PS2 map symbol (inlined on PS2);
// name [inferred] from behaviour. Computes floor-ish isqrt(n) via a power-of-two initial guess then three guarded
// Newton iterations g = (g*g + n) / (2*g). Overflow-guarded (n > 0x40000000 -> 0x8000); n==0 -> 0. Backend: base.
// SOURCE SHAPE (byte-matched 2026-10-18): the two per-iteration overflow guards are EARLY RETURNS
// (`if (g < 0) return g;`), not nested `if (g >= 0)` blocks. Both shapes are semantically identical but MSVC 6
// merges the two guard exits with the final return into ONE epilogue only in the early-return shape (EAX already
// holds g on those paths, so no `mov eax,ecx`): the OG tail is `idiv / pop esi / ret` shared by 3 paths. The
// nested shape duplicates the epilogue with `mov eax,ecx`, which shifts the two `jl` displacements by +2.
int IntSqrt(int n)
{
    int g = 1;
    if (n > 0x40000000)
        return 0x8000;
    if (n > 1) {
        do {
            g *= 2;
        } while (g * g < n);
    }
    if (n == 0)
        return 0;
    g = (g * g + n) / (g * 2);
    if (g < 0)
        return g;
    g = (g * g + n) / (g * 2);
    if (g < 0)
        return g;
    return (g * g + n) / (g * 2);
}
