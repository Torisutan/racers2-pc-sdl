# racers2-pc-sdl

A platform independent port of LEGO Racers 2 (PC, 2001) for modern compilers, with SDL in place of the Windows and DirectX 8 parts.

Started from the source of racers2-pc-decomp at commit c6ce2127 (25.12.2026). That project keeps the code byte-identical with the
original; this one is free to change it.

- `src/`, `include/`: the game's code, unchanged so far
- Not included: libogg, libvorbis, the DirectX 8 SDK and the DirectShow base classes. The code still uses them.
- Game data is not included; you need your own copy of the game.

Status: source imported. It has no build files yet and has not been compiled with a modern compiler.
