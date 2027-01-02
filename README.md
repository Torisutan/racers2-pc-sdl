# racers2-pc-sdl

<a href="https://recomplauncher.com"><picture><source media="(prefers-color-scheme: dark)" srcset="https://recomplauncher.com/assets/press/launcher/badge-light.svg"><img alt="Get it on RecompLauncher" src="https://recomplauncher.com/assets/press/launcher/badge-dark.svg" height="48"></picture></a>

A platform independent port of LEGO Racers 2 (PC, 2001) for modern compilers, with SDL in place of the Windows and DirectX 8 parts.

It grew out of [racers2-pc-decomp](https://github.com/Torisutan/racers2-pc-decomp) (commit c6ce2127, 25.12.2026). That project keeps
the code byte-identical with the original; this one is free to change it.

You need your own copy of the game. This repository contains no game data and no executables.

![A race in Sandy Bay](docs/images/sandy-bay.jpg)

| | |
|---|---|
| ![Dino Island](docs/images/dino-island.jpg) | ![Mars](docs/images/mars.jpg) |
| ![Arctic](docs/images/arctic.jpg) | ![Xalax](docs/images/xalax.jpg) |
| ![Two players on one screen](docs/images/two-players.jpg) | ![The main menu](docs/images/menu.jpg) |

Pictures of the port with the modern renderer and the quality "high". The game in them belongs to its owners.

### The modern renderer

A second renderer is being built that lights the same game anew: real shadows of sun and lamps, light from the sky, plastic that shines, darker corners, smooth edges, water that splashes, and ruts that stay.
It needs a graphics card with Vulkan 1.3, or macOS, where it has the levels low and middle so far, and only starts if it is chosen, in the menu under Game options, Port, Picture or with `/renderer modern` (`metalmodern` on macOS); the look of 2001 stays the default. The same moments with both:

| As in 2001 (`/renderer vulkan`) | `/renderer modern` |
|---|---|
| ![The Arctic as in 2001](docs/images/before-arctic.jpg) | ![The Arctic with the modern renderer](docs/images/modern-arctic.jpg) |
| ![Dino Island as in 2001](docs/images/before-dino-island.jpg) | ![Dino Island with the modern renderer](docs/images/modern-dino-island.jpg) |
| ![Mars as in 2001](docs/images/before-mars.jpg) | ![Mars with the modern renderer](docs/images/modern-mars.jpg) |

- `src/`, `include/`: the game's code
- `cmake/Sources.cmake`: the source files in the order of the original link, which is the order global objects are constructed in

## Building

For Windows, with Vulkan or OpenGL. Needed: Visual Studio 2022 or newer with "Desktop development with C++" and its vcpkg. In a Developer PowerShell for VS
(`windows-x86` is the preset for 32 bit):

```
cmake --preset windows-x64
cmake --build --preset windows-x64
```

`tools/appimage.sh` makes a package for Linux that runs on every system since Ubuntu 22.04. `tools/package.ps1` makes the zips for Windows.
GitHub Actions does both for each pull request and keeps the results with the run.

On 64-bit Linux the game draws with Vulkan 1.1 or OpenGL 3.3. Needed: a C++17 compiler, CMake, Ninja and SDL3.

```
cmake --preset linux-x64
cmake --build --preset linux-x64
```

Start `racers2.exe` in the folder with `GAMEDATA.GTC`. `/windowed` runs it in a window. `/width` and `/height` set the size of the picture. It draws with Vulkan 1.1,
or with OpenGL (3.3, or OpenGL ES 3) where Vulkan does not start. `/renderer vulkan`, `/renderer opengl` and `/renderer modern` choose one.

If the current folder has none of the game's files, it looks in the folder of the program, or of the AppImage. So a double click is enough if it is in the folder of the game.

The program can also be in another folder than the game: `racers2 --game "C:\Games\LEGO Racers 2"`, or `--game=` and the folder. The path may be that of a file in the folder too.

Saved games, settings and photos are in `Documents\Games\LEGO Racers 2`. `racers2 --data FOLDER` puts all of them, and the log of a crash, into another folder instead. The
environment variable `RECOMPLAUNCHER_DATA` does the same; the option comes first. What is in the documents is not copied.

[RecompLauncher](https://recomplauncher.com) finds in `recomplauncher.json` how to start the game. The file is in every package. `tools/launchertest.py` checks it, `tools/launcherstart.py`
starts an unpacked package the way the launcher does.

If the game does not start, shows only a black screen or crashes, the folder `logs` in there says why. Please add `game.log` and, if there is one, `crash.log` to the issue. If you
have started the game once more since, it is `game.old.log`. Have a look at them first: they name your system, your graphics card and the programs that work inside the game, such as overlays. The name of your user folder is left out.

What this port adds can be chosen in the game, under "Port" in the game options. What has a star there counts from the next start.

![The page "Picture" behind "Port" in the game options](docs/images/port-options.jpg)

All settings are in `Documents\Games\LEGO Racers 2\settings.ini`, which the game creates at its first start. All of them, with their defaults:

```
[Game]
Language = 3
CarBricks = 36
Restored = 0
SmartBosses = 0
UnlockMultiplayer = 0
SkipIntro = 0
[Rendering]
Renderer = 0
Quality = 0
Upscaling = 0
FSR = 0
HDR = 0
MotionBlur = 0
DepthOfField = 0
RayReflections = 0
SurfaceDepth = 0
FullScreen = 1
Dithering = 1
AntiAliasing = 0
WriteOnlyVBs = 1
LargeVBs = 1
HardwareTransformAndLighting = 1
NVidia = 0
VSync = 1
TripleBuffer = 0
FrameRate = 0
LessLag = 1
Width = 0
Height = 0
GraphicsDetail = 10
EffectsDetail = 10
TextureCompression = 1
[Network]
Server =
ComputerDrivers = 0
Strength = 1
```

`Language` is only a comment in a new file: without it the game asks for the language, or takes that of the saved game.

`SkipIntro = 1` leaves out the three movies at the start, and `CarBricks` is how many bricks a car from the builder may have, 20 as in the original up to 36. `Restored = 1` brings back what the original has but does not offer,
such as eight more cars, the people of the story as drivers and more bricks ([docs/RESTORED.md](docs/RESTORED.md)). With `SmartBosses = 1` the bosses
of Mars and the Arctic steer around obstacles, which they never do in the original. `UnlockMultiplayer = 1` opens all worlds, tracks and cars in
games with several players, on one computer or over the network, also those you have not won yet.

`ComputerDrivers` (0 to 15) and `Strength` (0 easy, 1 medium, 2 hard) are for network races that you open. The host also finds them in the lobby under "Race options".

`Renderer` is 0 for the default, 1 for the modern renderer, 2 for Vulkan, 3 for OpenGL and 4 for Metal. If the chosen one does not work, the game takes
another. These are for the modern renderer: `Quality` (0 as fits the graphics card, which a short test at the first start finds out, 1 low, 2 middle, 3 high, 4 highest), `Upscaling` (0 every pixel, 1 quality, 2 balanced, 3 performance:
fewer pixels are drawn), `FSR` (AMD's way of doing that and of smoothing edges), `HDR` (for a screen that is set to it), `MotionBlur`, `DepthOfField` and
`RayReflections` (only on graphics cards that can follow rays, from `Quality` high on). `SurfaceDepth`: bricks and studs of LEGO have real shapes in the modern renderer: 0 from `Quality` high on, 1 always, 2 never. `FullScreen = 0` plays in a window. A switch on the command line, such as `/quality low`, comes first.

`VSync = 1` waits for the screen. `FrameRate` is the largest number of pictures per second, 0 stands for no limit. With
`LessLag = 1` the pictures run ahead of the calculation of the race, by one of its 30 steps a second, so that the controls are seen sooner. The
speed of the game depends on neither. `Width` and `Height` are the size of the picture in full screen as chosen in the game's menu, 0 is that of the screen.
`GraphicsDetail` and `EffectsDetail` (1 to 10) and `TextureCompression` (1 to 5) are the sliders of the same page.

The game starts in full screen, in the size of the screen and with the best graphics. What is changed in the menu stays for the next start. The graphics settings in a saved game do
not count, so one from the original changes nothing.

`Server` is the name of a server that brings players together over the internet, with `:` and a port if it is not 2310 ([docs/SERVER.md](docs/SERVER.md)). With a name
there, "Internet" under "Multiplayer" lists the games that are open there, and a game opened under it is in that list for everybody. "Network" stays in the local network. The game reads the
name again each time "Internet" is chosen. Without one it says there that it needs one, and asks no server. It also says so if the server does not answer. `/server NAME` comes first.

A gamepad works without setting anything up, also when it is plugged in later: the first one drives for the first player, a second one for the second player, and the keyboard goes on working
beside them. The buttons are where the PlayStation 2 version has them, and the triggers drive as in the games of today:

| Xbox | PlayStation | |
|---|---|---|
| Left stick, directional buttons | the same | steer |
| Right trigger or A | R2 or Cross | accelerate |
| Left trigger or Y | L2 or Triangle | reverse, which also brakes |
| X | Square | brake |
| B | Circle | talk, use |
| LB | L1 | use the power-up |
| RB | R1 | brick boost |
| Left stick or directional buttons up, down | the same | next and previous target |
| Press the right stick | the same | look back |
| Start | Options | pause, the menu of the race |

In the menus A is yes and B is back. "Controls" in the options changes the buttons if a player chooses "Joystick 1" or "Joystick 2" there; a trigger that gets another task then only does that. Wheels and joysticks have to be
chosen there.

Differences from the retail game are listed in [docs/DIVERGENCES.md](docs/DIVERGENCES.md).

## Status

A first test version. Finished packages are under [Releases](https://github.com/Torisutan/racers2-pc-sdl/releases).

- The whole game runs on Windows (64 and 32 bit) and Linux (PC, and ARM such as a Raspberry Pi 4). It is tested by programs and pictures more than by playing: races of
  the computer and with a script at the wheel, bonus games, two players on one screen, the menus, both builders and the movies. The races run bit for bit the same on all of them.
- Races over the local network work, also between these systems. Those over the internet need a server, which anybody can run ([docs/SERVER.md](docs/SERVER.md)), and have not been tried from outside yet.
- The renderers with OpenGL and Vulkan look the same as the original's with DirectX 8, which the port had up to version 0.1.0-beta.8, but for bumps on ground, rock and snow (`/nobumps` leaves them out).
- Window, main loop, time, threads, files, settings, input and sound card are behind small headers of our own (`include/Platform*.h`), with SDL3 as the
  implementation. It also runs on macOS, tried on a Mac with an Intel processor. Other systems (Wii, PSP) come last.

Details: [docs/ROADMAP.md](docs/ROADMAP.md).

## Contributing

One branch for each feature, finished there, then a pull request into `main`: [CONTRIBUTING.md](CONTRIBUTING.md).

## Tests

- `tools/mathtest`: maths functions against the original source built with Visual C++ 6
- `tools/soundtest`: the mixer, the music player and the readers for their files, number by number, without a sound card
- `tools/nettest`: connections between players and the server for the internet ([protocol](docs/NETWORK.md)) with a calculated network that loses, doubles and swaps packets
- `tools/gametest`: parts of the game that the port has beyond the original; with `/gamesounds` or `/gamemusic`, started in the game's folder, all its sound or music files
- `tools/forcetest`: the forces of wheels and joysticks, with devices made up through uinput (Linux only)
- `tools/platformtest`: files, threads, time, settings, network, keyboard, controllers and sound card of the platform layer (`include/Platform*.h`), also on Linux
- `tools/retailtest`: collision and physics against the code in the retail exe, or without it against `reference.txt`, checksums of the
  original's results: `retailtest -reference tools/retailtest/reference.txt`
- Whole races: `tools/run.ps1` with `-Steps 300,1000 -GameArgs /windowed,/demo,0,/seed,5,/fast,10,/statehash,a.txt` runs a demo race in
  the background and saves pictures; `tools/hashdiff.py` compares the state files of two runs step by step
- `tools/places.py PROGRAM FOLDER`: how near a renderer is to the light of the path tracer, at twenty places (needs a graphics card that can follow rays); `tools/picturediff.py` compares two pictures
- A race with a human driver: `racers2 /renderer none /demo 0 /drive /racers 6 /seed 5 /fast 10 /keys tools/racekeys.txt /statehash a.txt /steps 1000`
  presses the keys in the file at the given steps
- Through the menus into both builders: `racers2 /nomovies /fast 5 /menukeys tools/menukeys.txt /shown 270,480,570` saves three pictures; close the window afterwards
- The sound of a race: `/soundfile a.wav` added to such a line writes it into a file, the same on every system
