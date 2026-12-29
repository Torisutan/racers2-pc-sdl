# Speed

`/times FILE` writes down where the time goes (`include/Times.h`, `src/debug/Times.cpp`): one table for the start, the menus and the loading, one for the races. The modern renderers also list
their memory on the graphics card, and how much of it was in use at the end of each race.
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
- On the Raspberry Pi 4 a picture of 640x480 takes 27 ms with `/times`, and another game ran beside it. For the real rate see the end.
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

## What makes a race stutter (2026-12-27)

`/times` now lists the twelve longest pictures of the races, each with its parts, and the renderer names what it sends to the graphics card. On a Raspberry Pi 4
the longest were the first (238 ms), the second (128) and number 228 (79): every model, and the terrain, was sent when it came into sight for the first time. Now
all that is loaded and does not change is sent at the end of loading, which takes 0.16 s longer for it there.

Pictures above 80 ms among the first 250 of a race on the Raspberry Pi, milliseconds:

| | run 1 | run 2 | run 3 |
|---|---|---|---|
| when it comes into sight | 234, 127 | 250, 148 | 181, 87 |
| at the end of loading, a buffer for each | 120, 117 | 130, 124 | 104 |
| at the end of loading, one buffer for all | 80 | none | 82 |

Another game ran beside the runs of the last row at times. The second row is a trap: 2735 small buffers made the driver allocate about 9000 pieces of memory
(`strace`), and it gave most of them back two seconds later, in the middle of the race, for which it took twice 90 ms. With one buffer for everything there are
fewer pieces than before the change.

The Windows laptop, OpenGL, one run each of 1500 pictures: the longest 28 instead of 46 ms, all others but two below 11 ms, 6.4 instead of 7.6 ms for a picture.

## The terrain with DirectX 8 (2026-12-27)

The original draws a strip of terrain once for each of its up to four textures and changes the colours of the points in between. It locks the same points it has
just drawn (`IDirect3DVertexBuffer8::Lock` without `D3DLOCK_DISCARD`), so the processor waits until the graphics card is done with them, 37 times for a picture.
Its indices are locked in the same way for each strip. Now the points for all textures are written in one go, one behind the other, and both buffers are thrown
away when they are locked.

Windows laptop, 640x480, demo 0, 6 cars, the first 1000 steps, in milliseconds for a picture (after: two runs):

| | before | after |
|---|---|---|
| **Picture** | **21.4** | **7.6, 7.3** |
| - objects | 15.7 | 1.3, 1.2 |
| - - the terrain | 15.0 | |
| - - - waiting for the layers | 9.9 | none |
| - collected models | 4.6 | 5.3, 5.1 |

88 pictures of eight games (five worlds, a battle, a split screen, 16 cars) are the same to the byte, and so is the state of the races. Only computers that let
the graphics card transform the points take this way; the other one is as before.

## Points and indices that change, with DirectX 8 (2026-12-27)

The same again for everything else that changes: figures, shadows on the ground, skid marks, water. The original has a copy of these points in memory, but
`SetDirectAccess` goes past it to the buffer the graphics card draws from, and all share the same few buffers. So each change waited until the card was done. The
shadows on the ground also read their points back, 8.6 times for a picture and 0.3 ms each.

Now they are only changed in memory. When they are drawn and have changed, they go to a free part of a buffer four times as large (`D3DLOCK_NOOVERWRITE`), and once
that is full, it is thrown away (`D3DLOCK_DISCARD`). Indices are thrown away with each change.

Windows laptop as above, milliseconds for a picture:

| | terrain only | points too | indices too |
|---|---|---|---|
| **Picture** | **7.6, 7.3** | **6.4** | **2.9, 3.1** |
| - objects | 1.3, 1.2 | 0.8 | 0.9 |
| - collected models | 5.3, 5.1 | 4.7 | 1.2 |

Sending them takes 0.08 ms for a picture. With the terrain it was 21.4 ms on the same day. 150 pictures of ten games are the same to the byte, and so is the
state of the races. The bonus round and the menus follow the clock and were compared by eye.

## The long pictures with DirectX 8, and what is sent (2026-12-27)

On the Windows laptop the first picture of a race takes 120 ms, and three of the next 500 take 12 to 22 ms. Each draw call of 600 pictures was measured, together
with all settings it was made with. Of about 270,000 calls eleven took more than 2 ms, and each of them was the first with its combination of settings; no known
combination took longer than about 1 ms. So the driver builds a program for it, 9 to 19 ms each. Eight of the eleven are in the first picture.

Raspberry Pi 4, demo 0, 6 cars, 640x480, now with nothing else running, in milliseconds for a picture (1000 steps, two runs):

| Picture | objects | collected models | waiting for the graphics chip | sending what changes |
|---|---|---|---|---|
| 23.3, 23.2 | 4.6, 4.5 | 6.1, 6.1 | 9.6, 9.6 | 0.7, 0.7 |

The shadows on the ground send 36 KB each, 7 for a picture, and use less than half of it. Sending only what is used changed nothing: 22.5 ms before, 22.6 after (three
runs in turns, 700 steps), and on the Arch computer less than the runs differ among themselves. So it was not kept. For the Wii and the PSP it may be worth another look.

## The Raspberry Pi 4: the real rate, and what a model costs (2026-12-27)

`/times` waits for the graphics chip after each picture. In a real game the processor meanwhile works on the next one, so a picture takes less than the tables above
say. Measured without it, as the difference between 1300 and 300 steps, twice each:

| | 640x480 | 1280x720 |
|---|---|---|
| Raspberry Pi 4 | 15.3, 15.1 ms: 65 a second | 22.9, 23.0 ms: 44 a second |
| Arch Linux, Ryzen 7 5800X, Radeon | 0.7 ms: 1390 a second | 0.8, 0.7 ms: 1320 a second |

At 1280x720 the graphics chip is the limit, not the processor. With a clock around every function of OpenGL, for a picture of 640x480 of the same race:

| | times | milliseconds |
|---|---|---|
| all models, with everything below | 445 | 7.9 |
| draw calls (`glDrawElements`, with the terrain) | 500 | 6.3 |
| sending points and indices (`glBufferData`, with the overlays) | 66 | 1.1 |
| matrices | 984 | 0.44 |
| material and lights | 183 | 0.17 |
| textures and their settings | 285 | 0.17 |

A draw call costs the driver 12.5 microseconds, whatever has changed since the last. Matrices, material and lights in one buffer would save 0.6 ms at the very most.

## What is calculated for each pixel (2026-12-27)

The graphics chip of the Raspberry Pi 4 needed 25.6 ms for a picture of 1280x720 (demo 0, 6 cars, 400 steps). Parts of the shader for models left out, to see what
they cost:

| Without | milliseconds |
|---|---|
| (all of it) | 25.5, 25.8 |
| leaving out transparent pixels (`discard`) | 22.5 |
| the second texture | 18.0 |
| both | 16.3 |
| both, and one colour in place of the texture | 7.9 |
| light | 23.4 |
| writing back the depth (`glInvalidateFramebuffer`) | 25.6 |

Few models have a second texture, but the shader looked it up for all, and a cube as well. And where a shader can leave out pixels, this chip only knows after it what
is hidden. So the shader is now built four times, with and without either, and each model gets the simplest that will do. A model can do without `discard` if its
texture has no transparent pixel (looked at when it is loaded) and neither material nor points are more than half transparent.

| Raspberry Pi 4 | before | after |
|---|---|---|
| chip, 1280x720, demo 0 / 1 / 3 | 25.7 / 17.7 / 19.2 ms | 16.2 / 11.5 / 12.4 ms |
| pictures a second, demo 0, 640x480 | 65 | 71 |
| the same, 1280x720 | 44 | 60 |
| the same, 1920x1080 | not measured | 34 |
| start up to the race, shaders not in the driver's cache | 3.5 s | 3.7 s |

The state of the races has nothing to do with it. Of 210 pictures on the Arch computer 60 differ from before, by 1 of 255 in at most 5 pixels each: the driver
rounds in another order in a shorter shader.

## What is drawn several times over (2026-12-27)

The same race with one part left out at a time, 1280x720, 250 steps, only while nothing else ran on the Raspberry Pi:

| Without | chip, milliseconds |
|---|---|
| (all of it) | 17.2 |
| the terrain | 8.2 |
| only the terrain's second to fourth texture | 10.1 |
| models | 11.6 |
| blended models | 14.5 |
| shadows; overlays; particles; the copy to the window | 17.3; 17.0; 17.2; 17.9 |
| terrain and models | 1.9 |

The terrain was drawn once for each of its textures, each time added to what was there. Now it is drawn once, with one of four shaders for one to four textures.

| Raspberry Pi 4 | before | after |
|---|---|---|
| chip, 1280x720, demo 0 / 1 / 3 | 17.3 / 11.7 / 12.3 ms | 12.7 / 8.0 / 8.8 ms |
| pictures a second, demo 0, 640x480 | 71 | 70 |
| the same, 1280x720 | 60 | 63 |
| the same, 1920x1080 | 34 | 44 |

In 210 pictures nearly all differences are 1 of 255, since the sum is rounded once and not after each texture. Six single pixels differ by more: where two triangles
of the terrain were exactly as far away, the later textures were added twice, a bright dot. It is gone.

## What kind of draw calls a picture has (2026-12-27)

Average of the first 300 pictures, 6 cars, models only:

| | demo 0 | demo 1 | demo 2 | demo 3 |
|---|---|---|---|---|
| draw calls | 450 | 78 | 379 | 135 |
| with at most 12 triangles | 290 | 45 | 211 | 83 |
| the same settings as the one directly before | 216 | 24 | 175 | 54 |
| and the same part of a model | 133 | 15 | 60 | 29 |
| triangles | 21300 | 10600 | 22500 | 4300 |

At 12.5 microseconds for each on the Raspberry Pi 4, joining all with the same settings would save 2.7 ms at most in demo 0, less the copying of their points.

## Memory (2026-12-27)

At most 73 to 78 MB asked for in a race with 6 cars without a picture (demo 0 to 4, 64-bit, `/renderer none`). 52.4 MB of that was the one block from which the original
takes all its memory. Only the Windows program uses it; elsewhere each request goes to the system, and the block lay unused. On Linux that cost nothing, since a page
counts only when something is written to it, but a Wii has no such thing. It is not asked for any more. What remains, demo 0:

| | MB |
|---|---|
| sounds | 6.6 |
| points and indices of models | 4.5 |
| terrain | 3.9 |
| shapes for collisions | 2.2 |
| controllers | 1.1 |
| list of the files in the archives | 0.8 |
| animations | 0.6 |
| everything else | 6.2 |
| the whole | 25.8 |

The program itself is 6 MB more, code and fixed data. What the system counts at most: 35 MB without a picture, 126 MB with OpenGL on a Raspberry Pi 4.

Menu and demo race 20 times in turns: 57.46 MB after the first time, 57.49 MB after the last, still with the block. So nothing of note gets lost.

With OpenGL, 60 pictures into the race, the same on Arch Linux and the Raspberry Pi 4. On the graphics card:

| Textures, MB | demo 0 | demo 1 | demo 2 | demo 3 | demo 4 |
|---|---|---|---|---|---|
| no pixel transparent | 24.3 | 22.4 | 22.7 | 20.8 | 21.4 |
| with transparency | 14.2 | 11.9 | 12.3 | 12.3 | 10.8 |
| cubes for reflections | 10.5 | 10.5 | 10.5 | 10.5 | 2.1 |
| the whole | 48.9 | 44.8 | 45.5 | 43.7 | 34.4 |
| of that the smaller sizes | 11.3 | 10.3 | 10.2 | 10.0 | 7.7 |

The terrain's points are 19 MB more. The system does not count these for the game on the Raspberry Pi. Of the 115 MB it counts at that moment 53 are two libraries of the
graphics driver (LLVM and Gallium), 42 what the game and the driver have asked for, 2 the game's program.

## Loading (2026-12-27)

Start of demo 0 with 6 cars, OpenGL at 1280x720, the files read before and so in the memory of the system, milliseconds:

| | Raspberry Pi 4 | Arch Linux |
|---|---|---|
| menus | 1278 | 154 |
| world | 352 | 55 |
| track | 1139 | 152 |
| of world and track: textures, with reading them | 594 | 84 |
| other reading | 303 | 72 |
| sending the terrain | 107 | not listed |

## Vulkan against OpenGL (2026-12-27)

Real pictures, without `/times`: the time of a long run of demo 0 with 6 cars less that of a short one, divided by the pictures between them. The renderers in turns,
averages in milliseconds for a picture:

| | Size | Runs each | DirectX 8 | OpenGL | Vulkan |
|---|---|---|---|---|---|
| Raspberry Pi 4 | 640x480 | 3 | | 13.1 | 9.0 |
| | 1280x720 | 3 | | 16.4 | 14.3 |
| Arch Linux, Radeon | 640x480 | 5 | | 0.71 | 0.67 |
| | 1920x1080 | 5 | | 0.73 | 0.68 |
| Windows laptop, Intel UHD | 640x480 | 2 | 3.2 | 3.0 | 1.7 |
| the same, GeForce MX130 | 640x480 | 2 | not measured | not measured | 1.9 |

The two runs on Windows are up to 1.2 ms apart, so those figures are rough. On the Raspberry Pi 4 the processor needs less time, 4.2 instead of 7.4 ms for the
collected models; the graphics chip needs as long as before.

At first each race with Vulkan stopped once on the Raspberry Pi 4, for 112 to 117 ms, in one of the pictures 109 to 151 (four runs). At the end of loading each model
was sent with a small copy of its own. `strace` showed the driver giving back thousands of pieces of memory about then: the same trap as with OpenGL above. Now
points and indices are written straight into the memory of the graphics card if the processor can reach it, without any copy. The longest picture of four runs is
21 ms.
