LEGO Racers 2 (PC, 2001) for the systems of today. **You need your own copy of the game**: these packages contain nothing of it.

| System | File |
|---|---|
| Windows, 64 bit | `Windows-x64.zip` |
| Windows, 32 bit | `Windows-x86.zip` |
| Linux, PC | `Linux-x64.AppImage` |
| Linux, ARM with 64 bit, such as a Raspberry Pi 4 | `Linux-arm64.AppImage` |
| macOS 11 or newer, Intel and Apple processors | `macOS.zip` |

Unpack the zip into the folder of the installed game, the one with `GAMEDATA.GTC`, or put the AppImage there and make it executable. It can also be somewhere else:
`racers2 --game "C:\Games\LEGO Racers 2"`. The game itself is not changed.

With [RecompLauncher](https://recomplauncher.com) you pick the folder of the installed game once and press Play. On Linux this needs `v0.1.0-beta.3` or later:
the older ones named their program wrongly for it.

The game starts in full screen, in the size of your screen and with the best graphics. "Graphics" in the menu changes that and the game remembers it. On a slow computer, such as a Raspberry Pi with a large screen, a lower "Screen Resolution" helps most; `/windowed` opens a window.

Windows may warn about a program it does not know, because the files are not signed.

**macOS** does not open programs from the internet that Apple has not checked, and this is one. Put `racers2.app` into the folder of the game, beside `GAMEDATA.GTC`, and enter this once in
the Terminal, with your folder: `xattr -dr com.apple.quarantine "/path/to/the game/racers2.app"`. Then a double click starts it.

## New since beta.14

It plays together with beta.10 to beta.14 in a network, and with the server `server-v0.1.0-beta.2`.

- Portals are windows to their tracks with the modern renderer, with a glowing edge and lights that fly into them. The foyers now get reflections, real bricks and shaded corners like the tracks
- Lava with the modern renderer: dark plates that drift and melt over glowing orange, with bubbles
- Water looks like in a cartoon with the modern renderer: turquoise and blue, round waves, lines of foam at the shore, a net of light on the ground. The rivers of Dino Island are real water now, and the slime on Mars is green
- Bricks and studs of LEGO have real shapes with the modern renderer: smooth walls with a fine line between two bricks, studs that stand out and throw shadows. "Surface depth" under "Port" in the game options; by itself from the quality "high" on
- Wheels leave ruts with the modern renderer, in snow, sand, mud, grass, gravel and dust and on Xalax, each in its own manner, and they are still there in the next lap. "Traces and splashes" under "Port" in the game options; by itself from the quality "high" on
- It splashes with the modern renderer: cars throw up drops and rings of foam in water, glowing lumps in lava and thick ones in the slime of Mars, and come out dripping. Dust flies behind the wheels. Belongs to "Traces and splashes" too
- Smaller things that belong to it: puddles splash and wet tyres leave tracks, sliding tyres smoke, scraping bricks throw sparks, lights fly into portals, and the lightning and lasers of Xalax light what is near them
- Waterfalls splash where they land, oil slicks shimmer in all colours, the air trembles over lava, and under water everything is blue and sways
- Rivers run, and tyres, planks and crates have some depth, with the modern renderer
- On macOS "Modern" has the levels low and middle so far, so "Surface depth" and "Traces and splashes" are off there until you switch them on under "Port". Still missing there: shadows of lamps, mirrors, glow,
  light in haze, light from lava and lightning, motion blur, depth of field, FSR and HDR. They come next
- **Fewer hitches after the first start.** The menu tells at the bottom right how far the shaders are ("Shader 63/100"). With "Modern" on macOS the first race waits until all are made, a few seconds and only once
- **More to do in the lobby.** The host chooses another track under "Track" without opening a new game. Everybody takes another driver or car under "Garage" or builds one there, and drives it at once.
  Not once the host has started the race: then the last choice counts, and an unfinished car is kept in a free place of the garage
- **A garage of its own for games over the network.** What you build there does not change your saved game, and the other way round. It begins as a copy of your garage
- **Repaired: the list of games stood still** for a player who had been the host of a game after the first one had left. The list also has the line "Refresh" now
- **The start can be shorter.** Each of the three movies at the start ends with Escape, Enter, the space bar or a button of the controller, now also the LEGO movie.
  "Skip intro" in the game options under "Port" leaves out all three. Off by default
- Repaired: the glow around bright things was too weak with the modern renderer on some GeForce cards, and coloured squares hung in the air

## New in beta.14

It plays together with beta.10 to beta.13 in a network, and with the server `server-v0.1.0-beta.2`.

- **Repaired: black spots beside the hills** with the modern renderer, on all systems. They were easiest to see in the first race of Sandy Bay. They were shadows of hills that are not there, and
  on some slopes they were completely black. Real shadows are never completely black there any more either
- The path tracer, which is still being built, follows real paths of light while driving

## New in beta.13

It plays together with beta.10 to beta.12 in a network, and with the server `server-v0.1.0-beta.2`.

- **Repaired: caves were almost black** with the modern renderer at the quality "highest", which "Automatic" takes on graphics cards that can follow rays. The cave of the first track on Mars
  was the worst. The walls glow again as they did in 2001, and the road can be seen. It is still darker in there than with the look of 2001
- Some shaded places outside are a little brighter at this quality, such as in the forest of Dino Island
- The path tracer, which is still being built, has the same repair

## New in beta.12

It plays together with beta.10 and beta.11 in a network, and with the server `server-v0.1.0-beta.2`.

- **The modern renderer on macOS**, with Metal: real shadows of the sun, light from the sky, plastic that shines. "Game options", "Port", "Picture" has "Modern" for it, from the next start
  on. The look of 2001 stays the default
- It has the quality levels low and middle so far; middle also has darker corners and smooth edges. "Automatic" measures the graphics chip once and takes one of them. On a MacBook with an
  Intel Iris Pro, low is about 30 to 40 pictures a second at 1440 x 900
- The modern renderer on all systems: the car in the car builder is no longer white from above, and the processor has a little less to do

Only tested on that one Intel Mac. On Apple processors the modern renderer is not tested; if it does not work there, `Renderer = 0` in `settings.ini` brings back the other one.

## New in beta.11

It plays together with beta.10 in a network, and with the server `server-v0.1.0-beta.2`.

- **A package for macOS**, for Intel and Apple processors
- The main menu says **"Singleplayer" and "Multiplayer"** instead of "1 Player" and "2 Player", because up to eight can play
- **A renderer for Metal** with the look of 2001 on macOS. It is the default there; "Port", "Picture" or `/renderer opengl` choose OpenGL. At 1440 x 900 on a
  MacBook with an Intel Iris Pro it is a little faster than OpenGL and does not stop at the start of a race

## New in beta.10

**Everybody who plays together needs this version.** It cannot play in a network with beta.9 and older.

- **Network races wait for nobody.** Before, one bad connection slowed the race down for everybody. Now the race goes on 30 times a second, and each player has a delay of its own, as short as
  its own connection allows
- **Coming back into a running race**: if your connection is gone for up to 20 seconds, the computer drives your car, and then you have it back. The picture goes on meanwhile, and a message
  tells you
- **Races on the server**: under "Internet" the race runs on the server if it has the version `server-v0.1.0-beta.2`, so it goes on if the player who opened the game leaves. The next one
  chooses the next race. With an older server a player is the host, as before
- Repaired: a game could not be opened if other copies on the same computer used all ports, and a computer much too slow for a race could stop for ever

## New in beta.9

- **Much less delay between your hands and the screen.** The game reads the keys and controllers as late as it can, no pictures wait in a queue, and what you see is no longer a 30th of a second
  behind the calculation. From the keys to the screen it was 67 milliseconds with vertical sync at 60 Hz in our measurements, now it is 8 with Vulkan and 13 with the modern renderer (Radeon
  RX 9060 XT), with OpenGL 23 instead of 33. "Less input lag" on the page "Screen" switches off the part that shows things ahead of the calculation
- **"Port" in the game options**: everything this port adds, in the menu and in all nine languages. Before, it took lines in `settings.ini`
- **The modern renderer** is much further: light that comes back from the ground and the walls, also without ray hardware, four levels of quality, and a short test at the first start that picks
  one. Nothing is made for the first time in the middle of a race any more, which could stop the picture for up to two seconds. It is still not the default: choose it under "Port", "Picture"
- **Bumps** on ground, rock and snow with OpenGL and Vulkan, too
- **Network races**: a short standstill of the network no longer makes the delay longer for everybody.
- **The original's renderer with DirectX 8 is gone.** Only programs somebody built for themselves had it, never these packages
- Repaired: the modern renderer with `/occlusion` could stop the graphics driver of Intel Iris Xe

## What works

- The whole game with one player and two on one screen, the menus, both builders, the movies, sound and music. It has been tested by programs and pictures much more than by playing
- Pictures with Vulkan or OpenGL, also in wide sizes the original did not have. The races run bit for bit like those of the original code
- Races over the local network, up to 8 players, also between Windows, Linux and macOS
- Tested on Windows 11 (the 64-bit and the 32-bit program), Arch Linux on a PC, a Raspberry Pi 4 and a MacBook with an Intel processor. On Apple processors only the test
  programs have run so far, not a race. Metal in full screen is not tested

## What does not work yet, or is hardly tested

- Races over the internet: a first game through a server was played over a VPN with an older version, none yet directly between two internet connections. The new network races have been tested by
  programs: hundreds of races on one computer, and bad connections that were simulated. A server that has only IPv6 can only be reached by players with IPv6
- The shorter delay from the keys to the screen has been measured on one computer with Linux. On Windows with Intel graphics one picture still waits for the screen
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
