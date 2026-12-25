# Problems found in the decomp

Things in the source of racers2-pc-decomp (imported at c6ce2127) that are wrong or not proven, found while porting. Bugs
that the original game has too are in [BUGS.md](BUGS.md).

## To fix there

| Where | Problem | Here |
|---|---|---|
| `src/models/Models.cpp:973`, `src/render/Renderer.cpp:580`, `src/unknown/tu_004e2850.cpp:46` | `cTextureBlend::operator=` is defined three times, twice `inline` and once not. A current linker reports a duplicate symbol. | Only the one in `tu_004e2850.cpp` is left. |
| `include/Timing.h:19` | `cTimer::GetVFrame` is declared but has no body anywhere, so the program does not link. | Has a body in the header. |
| `src/file/FileSupportGeneric.cpp:31` | Declares `strrchr` itself instead of including `string.h`; the declaration clashes with current headers. | Removed. |
| Many files | Classes that only stand in for others are called through a guessed table of virtual functions, pointers are kept in ints, and arrays are freed with `operator delete` or a plain `delete`. This works only with the memory layout of Visual C++ 6 in 32 bits. | The real classes and types; `delete[]`. |

## Not byte-identical, so not proven there

The ledger does not list 15 functions as DONE. `tools/retailtest` runs the code of the retail exe and the port's with the same
values. These 13 give the same results bit for bit:

0x00444a00, 0x0044b3d0, 0x004525b0, 0x004a5910, 0x004d7be0, 0x004f97f0, 0x004f9d50, 0x004fc050, 0x004fc1f0, 0x00505ae0,
0x00509d00, 0x0050bc70, 0x0050cdb0

Not covered by the test: in 0x0044b3d0 the wheel on the terrain object, skid marks and flame trails; in 0x00444a00 the shield
and the bonus game.

Not tested, no fault known: 0x0043eb90 (`src/car/LegoCarBricks.cpp`, puts the bricks on a car) and 0x004c95b0
(`src/terrain/TerrainGeneric.cpp`, builds the terrain's grids). Both mostly move data and do hardly any maths.

## Order of additions

The original adds with 24-bit precision on the FPU, so `a + b + c` depends on the order, and Visual C++ 6 chose a different one
at nearly every place. The decomp has the same machine code there, but only because its source is compiled by that compiler. A
current compiler follows the source. Where a test showed a difference, the source here has the original's order.
