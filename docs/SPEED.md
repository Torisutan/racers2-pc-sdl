# Speed

`/times FILE` writes down where the time goes (`include/Times.h`, `src/debug/Times.cpp`): one table for the start, the menus and the loading, one for the races.
Each line is a part of the line above it with less indentation. "Longest" shows what makes a race stutter. A new mark is one line, `cTimed timed("Name");`,
and lasts until the end of its block. It is only for the main thread.

With OpenGL the game then waits for the graphics chip at the end of each picture, so that this time has a line of its own. Without `/times` both work side by side, so
a real picture takes less than the sum. DirectX 8 has no such line: there the waiting hides in other lines.

To compare, always the same race, without waiting for the clock, one step for each picture:

`racers2 /demo 0 /racers 6 /seed 5 /fast 1 /width 640 /height 480 /times times.txt /steps 1500`

On Linux `SDL_VIDEO_DRIVER=offscreen SDL_AUDIO_DRIVER=dummy` measures with the real graphics chip, without a window and without waiting for the screen.

## At the start of step 11 (2026-12-26)

Milliseconds for each picture, on average over 1500 pictures; one run each. The laptop ran at low priority with other programs beside it, so its figures are rough.

| | Arch Linux, Ryzen 7 5800X, Radeon | Raspberry Pi 4 | Windows laptop, i5-10210U, OpenGL | the same, DirectX 8 |
|---|---|---|---|---|
| **Picture** | **1.73** | **27.4** | **8.7** | **19.2** |
| Step: movement and collisions | 0.07 | 0.52 | 0.23 | 0.16 |
| Step: objects | 0.06 | 0.63 | 0.19 | 0.19 |
| Sound | 0.02 | 0.24 | 0.09 | 0.06 |
| Drawing | 1.56 | 25.8 | 8.1 | 18.8 |
| - objects | 0.52 | 6.6 | 1.9 | 14.6 |
| - collected models | 0.69 | 7.9 | 2.7 | 3.8 |
| - overlays | 0.01 | 0.9 | 0.05 | 0.06 |
| - waiting for the graphics chip | 0.27 | 9.7 | 3.0 | not known |
| Longest picture | 5.8 | 78 | 72 | 193 |

- **Drawing takes 90 % and more everywhere**, and on the processor more than on the graphics chip. All of the game logic is about 1.4 ms on a Raspberry Pi 4,
  where a step has 33 ms.
- On the Raspberry Pi 4 a picture of 640x480 takes 27 ms, about 36 a second.
- With 16 cars instead of 6 (Arch) the game logic hardly changes; the objects take 0.44 ms, against 0.13 to 0.52 ms in the races with 6 cars.
- Loading up to the start of this race: 0.6 s on Arch, 2.7 s on the Raspberry Pi 4 with its files already in memory. The menus are loaded for it as well
  (0.2 s and 1.2 s), as they are before every race started with `/demo`.
