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

## OpenGL sets nothing twice (2026-12-27)

A picture has about 530 models, and for each the renderer made about 30 calls, most of which set what was set already. Now `glState` and `cOpenGLUniform`
(`include/OpenGLState.h`) remember what OpenGL is set to, and the layout of the vertices is set once for each buffer (vertex array objects). Every picture is the
same to the byte: 210 of ten games on the PC, also with 16 cars and a split screen, 38 of a bonus game, 39 on the Raspberry Pi.

Old and new program in turns, three times each, the first 500 steps of the race above, on Arch Linux:

| | before | after |
|---|---|---|
| **Picture** | **1.35** | **0.99** |
| - objects | 0.30 | 0.23 |
| - collected models | 0.59 | 0.34 |
| - waiting for the graphics chip | 0.25 | 0.24 |

On the Windows laptop the collected models take 2.3 instead of 2.7 ms, one run each, but the whole picture 8.7 ms as before.

On the Raspberry Pi 4 another game used the graphics chip meanwhile, so there are no figures yet; the collected models took 16 % less time.

## The terrain stays on the graphics card (2026-12-27)

A track has 1024 parts of terrain in four details, of which 40 to 60 are in sight. The renderer calculated their points for each picture and sent them. They
never change, but for the heights on an edge where the neighbour is less detailed: those are one of two rows the game has ready. Now all points are made once
for a track, the edges with both rows, and a picture only sends the indices of what is in sight.

"Objects", which has the terrain in it, old and new program in turns, three times each, in milliseconds for a picture:

| | before | after |
|---|---|---|
| Arch Linux PC | 0.29 | 0.18 |
| Raspberry Pi 4 (another game ran beside it) | 5.6 | 4.3 |
| Windows laptop (one run each) | 1.9 | 1.1 |

The price: 19 MB on the graphics card, and the first picture of a race takes 6 ms longer on the PC and 100 ms on the Raspberry Pi. All 210 pictures on the PC and
39 on the Raspberry Pi are the same to the byte.

The marks that say which edges have a less detailed neighbour (`sMapGrid::edge`) are never set for the least detailed level; the file of world 0 has rubbish there.
The original does not read them.
