# racers2-pc-sdl

A platform independent port of LEGO Racers 2 (PC, 2001) for modern compilers, with SDL in place of the Windows and DirectX 8 parts.

Started from the source of racers2-pc-decomp at commit c6ce2127 (25.12.2026). That project keeps the code byte-identical with the
original; this one is free to change it.

- `src/`, `include/`: the game's code
- `cmake/Sources.cmake`: the source files in the order of the original link, which is the order global objects are constructed in
- Game data is not included; you need your own copy of the game.

## Building

So far only for 32-bit Windows. Needed: Visual Studio 2022 or newer with "Desktop development with C++" and its vcpkg, and
the DirectX 8 SDK (until the renderer and the network code are replaced). In a Developer PowerShell for VS:

```
$env:LR2_DX8_SDK = "folder with include/d3d8.h and lib/d3d8.lib"
cmake --preset windows-x86
cmake --build --preset windows-x86
```

Start `racers2.exe` in the folder with `GAMEDATA.GTC`. `/windowed` runs it in a window.

## Status

- Movies are skipped (the original played them with DirectShow).
- Next: a test harness that compares the port with the original, then SDL3 for window, input and sound, an OpenGL 3.3 renderer,
  64-bit and Linux, new network code.
