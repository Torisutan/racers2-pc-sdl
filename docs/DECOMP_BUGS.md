# Problems found in the decomp

Things in the source of racers2-pc-decomp (imported at c6ce2127) that are wrong or not proven, found while porting. Bugs
that the original game has too are in [BUGS.md](BUGS.md).

## To fix there

| Where | Problem | Here |
|---|---|---|
| `src/models/Models.cpp:973`, `src/render/Renderer.cpp:580`, `src/unknown/tu_004e2850.cpp:46` | `cTextureBlend::operator=` is defined three times, twice `inline` and once not. A current linker reports a duplicate symbol. | Only the one in `tu_004e2850.cpp` is left. |
| `include/Timing.h:19` | `cTimer::GetVFrame` is declared but has no body anywhere, so the program does not link. | Has a body in the header. |
| `src/file/FileSupportGeneric.cpp:31` | Declares `strrchr` itself instead of including `string.h`; the declaration clashes with current headers. | Removed. |

## Not byte-identical, so not proven

The ledger does not list these functions as DONE. Whether they compute the same as the
retail exe has not been tested yet; no fault is known.

| Address | File |
|---|---|
| 0x0043eb90 | `src/car/LegoCarBricks.cpp` |
| 0x00444a00 | `src/car/LegoCar.cpp` |
| 0x0044b3d0 | `src/car/LegoWheel.cpp` |
| 0x004525b0 | `src/skeleton/WalkerSkeleton.cpp` |
| 0x004c95b0 | `src/terrain/TerrainGeneric.cpp` |
| 0x004d7be0 | `src/collision/ScShell.cpp` |

The other nine of the fifteen (0x004a5910, 0x004f97f0, 0x004f9d50, 0x004fc050, 0x004fc1f0, 0x00505ae0, 0x00509d00,
0x0050bc70, 0x0050cdb0) give the same results as the original's code, bit for bit, see `tools/retailtest`.

## Order of additions

The original adds with 24-bit precision on the FPU, so `a + b + c` depends on the order, and Visual C++ 6 chose a different one
at nearly every place. The decomp has the same machine code there, but only because its source is compiled by that compiler. A
current compiler follows the source. Where that changed results, the source here has the original's order.
