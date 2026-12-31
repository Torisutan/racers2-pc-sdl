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

## New since beta.7

- **Escape opens a menu during a network race**, and so does the pause button of a controller: resume, the volumes, and "Quit race". The race goes on meanwhile, for you too, because nobody can stop it
  for the others. If you quit, the others go on racing; without the host each of them alone against the computer. Before, there was no way out of a network race
- **Menus on a wide screen**: the bricks of the background go on at both sides without a break. Before, the picture was repeated there and did not fit together
- This version plays together with beta.7; only players who have it get the menu

## New in beta.7

Everything here is for games with several players. After the first game between real computers there was a long delay between pressing a key and the car, games vanished from the list,
and nothing could be chosen.

- **Much shorter delay in network races.** The game measures the network during the race and waits no longer than it needs. Over Wi-Fi at home it was 33 to 67 milliseconds in our test; before, it was
  at least 167 and could be several times that. Lost packets no longer stop everybody at once
- **The list of games is steadier.** A game that was found is also asked directly, because Wi-Fi and VPNs often lose the messages to all
- **"Race options" in the lobby of the host**: up to 15 computer drivers (16 cars in all), how strong they are, catch-up and laps. The guests see how many drivers and laps there are
- **`UnlockMultiplayer = 1`** in `settings.ini`, under `[Game]`, opens all worlds, tracks and cars in games with several players, also on one screen. If you have a `settings.ini` from beta.6, add the
  line yourself. Saved games do not change

**Everybody needs beta.7 or this version for races over the network**: they cannot play with beta.6. A server for games over the internet can stay as it is.

## What works

- The whole game with one player and two on one screen, the menus, both builders, the movies, sound and music. It has been tested by programs and pictures much more than by playing
- Pictures with Vulkan or OpenGL, also in wide sizes the original did not have. The races run bit for bit like those of the original code
- Races over the local network, up to 8 players, also between Windows and Linux
- Tested on Windows 11 (the 64-bit and the 32-bit program), Arch Linux on a PC and a Raspberry Pi 4

## What does not work yet, or is hardly tested

- Races over the internet: a first game through a server was played over a VPN, none yet directly between two internet connections. The new delay has been tested over Wi-Fi and in
  simulated networks, not over a VPN. A server that has only IPv6 can only be reached by players with IPv6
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
