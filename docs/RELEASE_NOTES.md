LEGO Racers 2 (PC, 2001) for the systems of today. **You need your own copy of the game**: these packages contain nothing of it.

| System | File |
|---|---|
| Windows, 64 bit | `Windows-x64.zip` |
| Windows, 32 bit | `Windows-x86.zip` |
| Linux, PC | `Linux-x64.AppImage` |
| Linux, ARM with 64 bit, such as a Raspberry Pi 4 | `Linux-arm64.AppImage` |

Unpack the zip into the folder of the installed game, the one with `GAMEDATA.GTC`, or put the AppImage there and make it executable. It can also be somewhere else:
`racers2 --game "C:\Games\LEGO Racers 2"`. The game itself is not changed.

With [RecompLauncher](https://recomplauncher.com) you pick the folder of the installed game once and press Play. On Linux this needs `v0.1.0-beta.3` or later:
the older ones named their program wrongly for it.

The game starts in full screen, in the size of your screen and with the best graphics. "Graphics" in the menu changes that and the game remembers it. On a slow computer, such as a Raspberry Pi with a large screen, a lower "Screen Resolution" helps most; `/windowed` opens a window.

Windows may warn about a program it does not know, because the files are not signed.

## New since beta.4

- **The game writes a log**, for everybody who gets only a black screen or a crash: `Documents\Games\LEGO Racers 2\logs\game.log`, on Linux in the same folder below your
  documents, and with RecompLauncher or `--data` in `logs` of that folder. After a crash `crash.log` lies beside it. How to report a fault is below
- **F10 saves the picture again** instead of a black one
- The renderer to try, `racers2 /renderer modern`: smooth things mirror their surroundings, things throw light onto what is next to them, and hills throw shadows. `/upscale quality`,
  `balanced` or `performance` draws the world with fewer pixels and is faster, `/fsr` takes AMD's FSR 3.1 for that. It needs a graphics card with Vulkan 1.3; where that is missing the game takes the
  usual one. It is not finished, the look of 2001 stays the default, and races are the same with both

For races over the network everybody should have the same version.

## What works

- The whole game with one player and two on one screen, the menus, both builders, the movies, sound and music. It has been tested by programs and pictures much more than by playing
- Pictures with Vulkan or OpenGL, also in wide sizes the original did not have. The races run bit for bit like those of the original code
- Races over the local network, up to 8 players, also between Windows and Linux
- Tested on Windows 11 (the 64-bit and the 32-bit program), Arch Linux on a PC and a Raspberry Pi 4

## What does not work yet, or is hardly tested

- Races over the internet are not in this release: "Internet" in the menu is grey
- The modern renderer has been tested on three graphics cards (Radeon RX 9060 XT, GeForce MX130, Intel UHD), and by programs and pictures only
- Saving, bonus games and two players on one screen have hardly been tested, and nobody has tried real controllers and steering wheels yet
- Saved games go into the same folder as those of the original, `Documents\Games\LEGO Racers 2`. Make a copy of yours first, or use another folder with `--data`

What is different from the original is in [docs/DIVERGENCES.md](https://github.com/Torisutan/racers2-pc-sdl/blob/main/docs/DIVERGENCES.md).

## If something goes wrong

Please open an [issue](https://github.com/Torisutan/racers2-pc-sdl/issues) and add `game.log` and, if there is one, `crash.log` from `Documents\Games\LEGO Racers 2\logs`. If you have started the game once
more since, the right one is `game.old.log`. They name your system, your graphics card and the programs that work inside the game, such as overlays; the name of your user folder is left out.

With a black screen these are worth a try: `racers2 /renderer opengl`, `racers2 /windowed`, `racers2 /nomovies`. Whether one of them helps says a lot about the cause.

The files with `symbols` in the name are only for finding the cause of a crash.
