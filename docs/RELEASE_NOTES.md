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

## New since beta.5

- **Races over the internet**, with "Internet" in the menu under "2 Player": one opens a game, the others find it in the list. It needs a server that somebody runs. Enter its name in `settings.ini` at
  `Server`; the game says so if there is none or if it does not answer. The server has [releases of its own](https://github.com/Torisutan/racers2-pc-sdl/releases) with instructions, for Linux, Docker and Windows
- **Gamepads work at once**, for both players and beside the keyboard. Before, they had to be chosen under "Controls". The buttons are where the PlayStation 2 version has them, and the triggers accelerate and
  reverse. The list is in the [README](https://github.com/Torisutan/racers2-pc-sdl#readme). If you have changed buttons in an older beta, please look at them again
- **`settings.ini` is created at the first start**, in `Documents\Games\LEGO Racers 2`, with all settings and what they mean
- The renderer to try, `racers2 /renderer modern`, has got much further:
  - Water with waves, reflections and foam, ice with depth, bumps on ground, rock and snow, lava that lights what is around it
  - Rain that can be seen and makes the ground wet; puddles begin small and grow
  - Haze with rays of the sun and of lamps, glow, soft smoke and snow, better shadows of far hills
  - `/hdr` for screens with HDR, `/motionblur` and `/depthoffield` for those who want them
  - `/probes` lets light bounce between things, only on graphics cards with ray tracing
- `/bumps` gives the usual renderers with Vulkan and OpenGL bumps as well

The look of 2001 stays the default, and races are the same with every renderer. The modern one needs a graphics card with Vulkan 1.3; where that is missing the game takes the usual one.

For races over the network everybody should have the same version.

## What works

- The whole game with one player and two on one screen, the menus, both builders, the movies, sound and music. It has been tested by programs and pictures much more than by playing
- Pictures with Vulkan or OpenGL, also in wide sizes the original did not have. The races run bit for bit like those of the original code
- Races over the local network, up to 8 players, also between Windows and Linux
- Tested on Windows 11 (the 64-bit and the 32-bit program), Arch Linux on a PC and a Raspberry Pi 4

## What does not work yet, or is hardly tested

- Races over the internet have been tested in simulated networks only, not yet between real connections. A server that has only IPv6 can only be reached by players with IPv6
- `/hdr` has been tested without looking at a real HDR screen
- The modern renderer has been tested on four graphics cards (Radeon RX 9060 XT, GeForce MX130, Intel UHD, Intel Iris Xe), and by programs and pictures only
- Saving, bonus games and two players on one screen have hardly been tested, and real controllers and steering wheels not at all: how does it feel?
- Saved games go into the same folder as those of the original, `Documents\Games\LEGO Racers 2`. Make a copy of yours first, or use another folder with `--data`

What is different from the original is in [docs/DIVERGENCES.md](https://github.com/Torisutan/racers2-pc-sdl/blob/main/docs/DIVERGENCES.md).

## If something goes wrong

Please open an [issue](https://github.com/Torisutan/racers2-pc-sdl/issues) and add `game.log` and, if there is one, `crash.log` from `Documents\Games\LEGO Racers 2\logs`. If you have started the game once
more since, the right one is `game.old.log`. They name your system, your graphics card and the programs that work inside the game, such as overlays; the name of your user folder is left out.

With a black screen these are worth a try: `racers2 /renderer opengl`, `racers2 /windowed`, `racers2 /nomovies`. Whether one of them helps says a lot about the cause.

The files with `symbols` in the name are only for finding the cause of a crash.
