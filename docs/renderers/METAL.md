# The Metal renderers for macOS

Two renderers, `/renderer metal` with the look of 2001 and later `/renderer metalmodern`. Rules and what a round is: [LOOP.md](LOOP.md). On macOS the game has OpenGL so far, which Apple calls
deprecated since 2018 and which ends at version 4.1.

## What the slowest supported Mac can do

Asked on 2027-01-01 on the computer we test on: Intel Iris Pro, macOS 26, Metal 2 in the oldest family for Macs (`MTLGPUFamilyMac1`).

| | |
|---|---|
| Rays, counters for times, GPU addresses in buffers | no |
| Tables of textures ("argument buffers") | tier 1: of fixed size, the limits count for each step of a draw call |
| Textures read and written in one go | tier 1: only formats with one 32 bit channel |
| Compressed textures (BC), 4 and 8 samples | yes |
| Memory for the graphics | shared with the processor, 1.5 GB at most |
| Shaders from source while the game runs | yes, up to the newest language |
| Compiler for shaders ahead of time | not in Apple's command line tools, only in Xcode |

## Decided

| What | Why |
|---|---|
| Our own Metal, no MoltenVK | Our modern renderer needs Vulkan 1.3 with addresses in buffers and endless tables of textures; this card has neither. For the classic one a layer in between only adds delay and a library |
| GLSL stays the only source of the shaders. `tools/shaders.py` translates with `spirv-cross` (Vulkan SDK) and puts the text in Metal's language into a header; the game compiles it at the start | One place for each rule of light. Tried: the Mac takes all 14 classic shaders in Metal 2.2, 2.3 and 3.0. Nobody needs Xcode |
| Metal language 2.3, macOS 11 | The oldest macOS our app runs on. Leaving out a pixel ("demote") is only certain from 2.3 on |
| `cMetalRenderer` is a `cShaderRenderer` like OpenGL and Vulkan | What is drawn is decided there already, so a Mac shows the same |
| Objective-C++ (`.mm`) only in `src/render/Metal*.mm`, built on macOS only. The headers the rest sees are plain C++ | All other systems build as before |
| Objects by reference counting of the compiler (`-fobjc-arc`), one autorelease pool for each picture | Without the pool the window's pictures stay in memory |
| As little delay as OpenGL has now, or less: the picture of the window is asked for as late as possible, two at most, never one waiting behind another | The owner wants the least delay everywhere. Two instead of three is fine on macOS if a picture is done in time: to be measured, not believed |
| OpenGL stays, and is tried if Metal does not start | As with Vulkan on other systems |

## Steps

A: classic

- [x] A1 `tools/shaders.py` writes `MetalShaders.h` from the classic shaders; the checksum covers it. A test on the Mac compiles all of them with all constants the renderer uses
- [x] A2 Window (`DRAWING_METAL`, `SDL_Metal_CreateView`), device, clearing, showing a picture, another size, full screen, `/background`. Menu without textures
- [x] A3 Textures with their smaller pictures, cubes, flat things, states: menus and movies complete
- [x] A4 Models, terrain, particles, shadows with the stencil, bumps, reading the picture (F10, `/reference`)
- [x] A5 The same pictures as OpenGL on the same Mac: `picturediff.py` in all worlds, split screen, bonus, menus. Metal's own checker (`MTL_DEBUG_LAYER=1`) without a message; memory over ten races
- [x] A6 Speed and delay against OpenGL (`/keydelay`), VSync on and off. Then the default on macOS and the entry in the menu, if it is better in both
  Measured, and a choice in the menu (`Renderer=4`). The default on macOS since 2027-01-01 (the owner's decision). Open: full screen
- [x] A7 GitHub builds the game for macOS with the strict settings, and the app as a file of the release

B: modern. Only begins when A is released

- [x] B1 The way the scene gets to the shaders: with `-DBOUND=1` the tables (`scene.glsl`, `movement.glsl`, `exposure.glsl`) are bound buffers in set 1, slots 0 to 9, not addresses. Vulkan's code stays byte for byte the same.
  The vertices (`Points`) belong to one object, so each is drawn by itself. Without addresses there are no light probes, and nothing that follows rays of our own
- [x] B2 Textures: as each object is drawn by itself, a draw call gets only its own (two or the four of the ground, bumps, shadows, ice and what the picture itself has: about 15), and its material says which slot. With tables of 24
  the Iris Pro compiles all 30 shaders without rays, in Metal 2.3, which macOS 11 has
- [x] B2a `MetalModernShaders.h`: slot 0 what Vulkan pushes, 1 to 10 the tables (`eMetalTable`), textures 0 to 23, cubes 24 to 47, samplers 0 to 8. `metaltest` makes them all
- [x] B2b `cSceneObjects` gathers and sorts a scene without knowing Vulkan; `cVulkanObjects` gives it memory and draws it. The pictures are the same to the last bit wherever a program draws the same picture twice
  On the way: what throws no shadow that is seen is left out before anything is made for it, and vertices that stay the same for 8 pictures are not sent again (87 % of those that could change had not)
- [x] B2c `/renderer metalmodern`: world, shadows of the sun and the last pass, which is the low level. Compared with Vulkan's pictures
  Draws all five worlds with the same pictures as Vulkan (mean difference 0.00 to 0.01 of 255); split screen, battle, menus, builders, movie and other window
  sizes too, with the same races as OpenGL. What is left is speed, for B3. At first, in a race at 1440x900 the graphics chip of the
  test Mac needs 31 to 62 ms (it is not always equally fast), the classic renderer 7 to 14. Measured pass by pass: world 31.6, shadows 5.1, the rest 1 ms.
  - To choose textures by a number cost up to ten times the time (last pass 15 to 2.5 ms): fixed slots since then (`slots.glsl`). So also in B2d.
  - The cause, asked of macOS itself: a shader runs on 32, 16 or 8 pixels at a time, as its values fit into the registers. Colours alone 32, with bumps or
    with the shadow of the sun 16, with both 8. Each pixel of the ground is shaded once, hidden ones are left out early, the chip calculates 400 to 600 GFlop/s.
  - Steady, the ground takes 19 ms of the world at 8 (bumps alone 11, shadow alone 5, flat 3), 14 in a form that stays at 16, which only looks at the nearest part of the map.
  - No effect: derivatives of the chip, no conditions, no reads of the map, tables as `constant`, own values for each draw call, another order. One read a layer for the bumps: a tenth.
  - Done: sun and sky of an object come from the vertex shader, the directions of the bumps without what cancels out, each layer read once: the same picture at 16
    pixels at a time, world 19 to 13 ms. The place in the map of shadows from the vertices: slower (more values for each pixel), taken back.
  - Whole races at 1440x900, graphics chip / whole picture: world 3 20 / 28 ms, world 2 26 / 36, world 0 25 / 34. Classic: 6 / 9 to 11.
  - Left for B3 (world 2: ground 8.5 ms, models 4.8, all without shading 3.2, shadows 3.5): the same for the models; 4 ms of the processor for 2600 draw calls, 2250 of them for the shadows (put together what shares its points).
- [x] B2d The middle level (`/quality middle`; above it the same): occlusion and steady edges, each also alone with `/occlusion` and `/antialias`. Mean difference to Vulkan's pictures at most 0.02 of 255 in all worlds
  At 1440 x 900 the graphics chip needs 37 to 43 ms in world 2 and 31 in world 3, low 24 to 27 and 18. So low stays the default until B3
- [x] B3 Speed, and the quality "automatic" measures as with Vulkan (`QualityTest.cpp`, `/speedtest`): once for each chip and size of the picture, middle if that would reach 60 pictures a second. Low needs about
  2.2 times what the test takes on the Iris Pro (Vulkan: 1.1), as vertices and draw calls count for more. There it chooses middle at 640 x 480 and low from 960 x 540 on (test: 5.5 ms, 9.3 at 1280 x 720, 13.6 at
  1440 x 900). Low reaches 30 pictures a second at 1440 x 900, so the renderer is not only for newer Macs.
  In the menu "Modern" means this renderer on macOS, and its quality can be changed there while the game runs (`MakeModernAnew`).
  Measured on 2027-01-01 on the Iris Pro at 1440 x 900, low, with several variants in turn in the same race (26 ms in world 2, 28 to 33 in worlds 0 and 4). About so much of it is:
  - Ground, pixels 9 to 12 ms. Models, pixels 6 to 8 ms and everything before them 3 to 5. All vertices of the world with their light: 4 ms more than if they only had a place.
  - Shadows 3 ms: the triangles 1.5, the 1600 to 3500 draw calls 1 (and about 1 ms of the processor). 595 to 1128 of them have points of their own, so joining the others helps a little.
  - 2 to 3 ms belong to whatever pass is the first, even without any shadows: nothing of ours to save.
  - Done: the chip itself compares the four pixels of the map of shadows, the loop over its tiles only finds the right one, and two of the four looks are enough where both agree: 2 ms less for the whole
    picture (world 3: 27.7 to 25.7). Still at most 0.02 of 255 away from Vulkan's pictures.
  - Of the models' pixels (world 4: 11 ms) the shadow was 5. Bumps and the second texture cost nothing that can be measured, so reading them only where they are needed changed nothing.
  - The rest (world 3): the loop over the lights for each pixel of what shines 4 ms, putting the colour together 2. What shines runs at 8 pixels at a time, and gets to 16 only without the shadow, the shine, the lamps
    and half of the sums. Dull things with bumps get to 16 if the second texture is only read where there is one: no gain either, they are too few.
  - No effect: vertices that do not copy the whole object, material and camera; shadows without bias or pixels; the world without drawing its depth first (1 to 2 ms slower).
- [x] B3a The very first start, when macOS has no compiled shaders yet: no picture of a race hangs any more (longest 37 ms instead of 2300, Iris Pro, 960 x 540). What is not ready when a world was loaded is waited for behind
  the loading screen, 4 s at most; after some seconds in the menus there is nothing to wait for. The modern renderer no longer makes the classic one's pipelines. Two threads make them, as four were slower (3.8 instead of 2.0 s).
  The program itself still takes 3 s until the menu begins then, 0.5 s later on. macOS keeps them by the identifier of an app, and programs outside of apps share one place: a first start can only be repeated in an app with a new one
- [ ] B4 Newer Macs: rays by Metal, MetalFX. Nobody of us has one, so only with somebody who can test

## How good it is

Intel Iris Pro, 1440 x 900, without waiting for the screen, 300 steps, milliseconds for a picture (average, longest):

| World | OpenGL | Metal |
|---|---|---|
| 0 | 9.6, 132 | 8.8, 18 |
| 2 | 8.8, 124 | 7.8, 18 |

Sent in one piece at the end it took 10.2 and 8.4; so the graphics card gets what is there after every 200 draw calls.

## Known

- macOS puts windows together itself: it takes a picture at one time of the screen and shows it at the next. Waiting until a picture is on the screen before the
  next begins gives 30 pictures per second, even with 4 ms of work; letting them queue gave 58 ms from the keys to the screen. So one is always on its way and
  the keys are read as late as the next still is taken (`cScreenPace::CountHeld`, tested without a screen). Measured from Metal's own time of showing: 33 ms with 11.8 ms of
  work (1440 x 900, race), about 25 ms with 4 ms (menu, calculated from the pause). From time to time it tries without, as full screen may not need it (not seen yet)
- OpenGL on the Mac can only tell when it handed a picture over (17 ms); when that one is really seen nobody says, so the two numbers must not be compared
- A covered window: the handler of a shown picture comes at once with the time 0, or not for a long time. The renderer then pauses itself, 60 pictures per second
- In a `.mm` the game's headers come before Apple's, which have an enum with values called `cFile` and `cObject`
- Slots in all shaders: buffers 0 what Vulkan pushes, 1 the values of a model, 2 the lights, 30 the vertices, 29 what vertices lack; textures and samplers 0 to 3
- `MTL_SHADER_VALIDATION=1` cannot be used on the Iris Pro: Apple's compiler breaks off with it
- The modern shaders take 4.5 s the first time on the Iris Pro, all after each other, 1.8 of them for `object.frag`; from then on macOS has them (0.1 s). So threads have to make them from the start on, and the constants must cut off
  what the level does not use. `spirv-opt -O` before the translation does not help (5.6 instead of 5.8 s for the whole test) and loses a slot
- All 227 combinations of classic shaders and constants take 6.3 s the first time, 0.1 s after that, as macOS keeps them. So a thread makes them from the start on, as for Vulkan
- The clip space is that of Direct3D (depth 0 to 1, y up), so `ToCard` changes nothing, unlike for OpenGL and Vulkan. The first row of a texture is its top one

## Sources

- [CAMetalLayer](https://developer.apple.com/documentation/quartzcore/cametallayer), and Apple's engineers on two or three pictures: [forum](https://developer.apple.com/forums/thread/105308) (2027-01-01)
- [Tiers of argument buffers](https://developer.apple.com/documentation/metal/mtlargumentbufferstier) (2027-01-01)
- [SPIRV-Cross](https://github.com/KhronosGroup/SPIRV-Cross), Apache 2 or MIT; only its output is in the repository (2027-01-01)

## Done

- A7 Released with v0.1.0-beta.11 on 2027-01-01. The app from the release ran the same race on the Intel Mac with `metal`, `opengl` and `none`
- A5 The bonus game as well, in two worlds: at most 7 pixels, if both pictures are of the same moment (a second run with OpenGL is not always, either). 40 to 57 races in one program in four worlds: the same steps as with `none`,
  memory between 210 and 390 MB without growing
- A2 to A4 `src/render/MetalRenderer.mm` (`cMetalRenderer`), one file. Pictures of 960 x 540 in five worlds: at most 119 pixels differ from OpenGL by more than 2 of 255, in two of them 2,740 (stripes
  of a shadow on the side of its own car, which OpenGL has as well, in other rows). Menus, a movie, split screen and battle the same way. The race and all textures are the same, Apple's checker of calls says nothing
- A1 `src/render/shaders/MetalShaders.h`, made by `tools/shaders.py`, which also gives out the slots. `tools/metaltest` (only on macOS) makes all pipelines with all constants and draws something flat
