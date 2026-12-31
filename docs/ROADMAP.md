# Roadmap

| Step | State |
|---|---|
| 1. Build with a current compiler, 32-bit Windows | done |
| 2. First run | done: demo races run |
| 3. Tests against the original, state hash of whole races | done |
| 4. Platform layer: window, main loop, time, threads, files, settings behind own headers, SDL3 as the first implementation | done |
| 5. First milestone: 64-bit and Linux, first the game logic and the tests without a picture | done (see below) |
| 6. Input | done (see below) |
| 7. Sound and video | done (see below) |
| 8. OpenGL 3.3 renderer, shaders that also run on OpenGL ES 3 | done but for a race on the Raspberry Pi (see below) |
| 9. Better picture: widescreen, high frame rates | done (see below) |
| 10. Multiplayer: over the local network and the internet, through Steam as well if possible (see below) | |
| 11. More bug fixes and options, speed | |
| 12. Vulkan | done (see below) |
| 12a. The first release, with support for RecompLauncher and recomp.fyi. Only when the steps before it are done and tested (see below) | |
| 12b. A modern renderer and one that traces paths | [docs/renderers/LOOP.md](renderers/LOOP.md) |
| 13. Other systems: macOS, aarch64, Wii, PSP | aarch64 done, macOS begun |

## 64-bit and Linux (step 5)

- [x] The game logic compiles with strict 64-bit compilers
- [x] DirectX is separate: the game knows `cRenderer`, `include/RenderBackends.h` lists the renderers of a build, `cBasicRenderer` has
  what every renderer needs. "none" draws nothing; its races have the same state hashes as those with DirectX
- [x] CMake presets `linux-x64` and `windows-x64` (the second one not tried yet), `racers2` and `retailtest` link on Linux
- [x] `retailtest` on 64-bit Linux: 68 of 68 the same. The list of contacts (`scColl`) kept addresses and numbers in the same place and
  told them apart by their size; it now records which places are in use
- [x] The same with the sanitizers for addresses, undefined behaviour and unset values: `tools/sanitize.sh`
- [x] Models with their shadows and skins read field by field instead of as whole structures (`include/FileRecord.h`)
- [x] The start records of a world's objects read the same way. `src/loadworld/WorldRecords.cpp` lists the fields of every class, and the
  compiler checks that each list fills its structure
- [x] Skeletons, animations, prebuilt cars and the collision of bricks as well
- [x] The remaining files of the game: archive (`FILELIST.INF`, `COMPRESS.INF`), occlusion of the terrain, languages, TGA and MIP.
  Unique blocks are text
- [x] The files the game writes itself: saved games, display settings, recorded input, and those of the editors (cars, terrain heights)
- [x] Bit fields in structures read from files (`sInitTerrain2`, `sPhysicalSurfaceProps`): big-endian compilers number the bits from
  the other end
- [x] Memory sizes of arrays of pointers: the lists of all objects and the steam particles had 4 bytes for each
- [x] Floats read as integers go through `include/FloatBits.h`
- [x] Other accesses through a pointer of the wrong type, unaligned reads, and numbers put together from bytes in an order that depends
  on the computer: colours (`cBGRA::Packed`), smaller pictures of a texture, AIFF and ADPCM sounds. GCC's `-Wstrict-aliasing=2` names
  one place now, the file name in `sAnimSlot`, which is read as characters
- [x] Unpacking `GAMEDATA.GTC` on 64-bit: the distance back was added as an unsigned number and pointed 4 GB ahead
- [x] The demo races on 64-bit Linux and as `windows-x64` with `/renderer none`: 1001 and 311 steps the same as on 32-bit Windows
- [x] The same races built with Clang, which macOS uses. Fourteen places drew several random numbers in the arguments of one call; Clang
  works these out from the first, MSVC and GCC from the last. New code must not depend on it: one number, one statement
- [x] The race under the sanitizers (`LR2_SANITIZE`) as well: only there are the objects real ones, the tests make theirs from zeroed
  memory. The first 700 steps of all five demo races have no findings with GCC, and none about unset values with Clang; Clang's
  address check ran on demo 3 only. Menus, saving and driving by hand are not covered. What the original leaves unset is in `BUGS.md`
- [x] Warnings raised in CMake: `/W3`; `-Wall -Wextra -Wformat=2 -Woverloaded-virtual`, Clang `-Wshorten-64-to-32`, GCC
  `-Wduplicated-branches`. No compiler has any left, with optimisation as well
- [x] No header included by force: `Compiler.h` is gone. What only Visual C++ has is replaced by standard C++, `TextCase.h` and `MinMax.h`
- [x] Casts to types with a higher alignment, mostly vertex data: they go through `ObjectAt.h`, whose alignment debug builds check; GCC and Clang warn about new ones
- [x] Classes with virtual functions but no virtual destructor (`-Wnon-virtual-dtor`, on for GCC and Clang): the 15 classes the others derive from have one
- [x] Parameters nobody uses: the original does not read them either, as far as the address of the function is known, so their names became comments; all compilers warn about new ones
- [x] Casts that drop `const` (`-Wcast-qual`, on for GCC and Clang): the types say now what is only read
- [x] Names that hide others (`-Wshadow`, on for all compilers). The language menu used the wrong variable and always began with the sixth language
- [x] `float` becoming `double` unseen (`-Wdouble-promotion`, on for GCC and Clang)
- [x] Whole numbers becoming `float` where digits can get lost (`-Wimplicit-int-float-conversion`, on for Clang)
- [x] Whole numbers cut to a smaller type unseen (`-Wimplicit-int-conversion`, MSVC `/w34244`)
- [x] What GCC finds beyond that, mostly numbers put into single bits (`-Wconversion`, on for GCC). The packed quaternion and the packed byte of the terrain grids are no bit fields any more, so their order does not depend on the compiler
- [x] Numbers with a sign becoming ones without and the reverse (`-Wsign-conversion`, on for GCC and Clang). `char` has a sign everywhere now (`-fsigned-char`), as in the original; on ARM and PowerPC it has none by default
- [x] The same in the Windows sources (MSVC `/w34365`, on). MSVC does not work out that a masked value fits, so those are written out as well
- [x] Skinning compared with the original number by number (`Skin_*` in `retailtest`). The function the game uses was the same already; `ProcessBlendVertices`, its replacement, added in another order

## Input (step 6)

`include/PlatformInput.h` is for the keyboard, mouse and controllers of a system, `src/input/Input.cpp` makes the devices of the game
from them. DirectInput is gone.

- [x] Keyboard with SDL3, with the key numbers of the original, which are in saved games as well
- [x] Mouse: not needed. The original has code for it in the menus, but only ever switches on two controllers and the keyboard, so nothing
  reads the mouse (see step 11)
- [x] Controllers: sticks, directional buttons, triggers and buttons, in an order that fits the default controls and the fixed buttons of
  the menus. One that is plugged in again works at once
- [x] A controller that is first plugged in while the game runs also works in the menus (`tools/gametest`); the original only looks at the
  start
- [x] A gamepad drives without being chosen in the menu, for both players, with the layout of the PlayStation 2 and the triggers (`tools/gametest`, `tools/platformtest`, races with
  made-up gamepads). Not tried with a real one yet
- [x] Force feedback of the original as rumble of the controller. Spring and friction are left out, they only make sense in a wheel
- [x] A race that is driven by keys sent to SDL (`tools/racekeys.txt`), with the same state hash on every system
- [x] SDL input on 32-bit Windows as well, DirectInput is gone. The driven race is the same there, with DirectX and "none"

## Waiting for the user

- Playing the release `v0.1.0-beta.5`, and listing the game on the site of RecompLauncher if wanted; then the badge in the README gets the address of its page
- Full screen with DirectX 8 at the size of the screen (32-bit build made by hand): only tried in a window so far
- RecompLauncher itself: add an unpacked package under Settings, Developers, "Add a build", pick the folder of the game and press Play
- The 32-bit Windows zip of a release: the one from GitHub, with Vulkan and OpenGL, or one built by hand on the PC with DirectX 8 (`tools/package.ps1`)? GitHub's is used until then
- Trying a keyboard and a real controller in the 32-bit Windows build (the others should be the same): order of the buttons, feel of the stick,
  strength of the rumble
- Trying the mouse in the menus, also in full screen with DirectX 8, where the pointer has to be under the hand at every size
- Trying a wheel or joystick with force feedback, best on Windows: does it pull back to the middle and not away from it, more so at high speed, and do
  bumps push it
- Listening to the new sound in the 32-bit Windows build: engines, loops without clicks, left and right, the volume settings of the menu, music
  after a pause and after switching to another window, `/highqualitysound`
- Full screen with OpenGL on a real screen: `racers2 /renderer opengl`, Alt+Tab and back, other sizes in the graphics menu
- Games over the internet (step 10), the proposal is in docs/INTERNET.md:
  - A code that the host gives to friends, which finds the game and proves that it is the right one: yes or no? If yes, does a computer keep its code
    (proposed, friends enter it once) or get a new one for each game?
  - Players with IPv4 only: may Cloudflare pass on their requests to the server at home, and may the game ask a public STUN server for its own address?
  - Which domain name may appear in the public repository
  - Up to 16 cars work now with `/racers 16`. Should there be a place for it in a menu, and where? Proposed: none, and a ready file that starts the game with 16
  - May the server run on the Raspberry Pi all the time? The router then has to let UDP port 2310 through to it over IPv6. And somebody with another
    internet connection (IPv6) has to join a game once
- Steam: an app ID and the decision whether the Steamworks SDK, which is not free software, may be used at all (step 10)
- Watching the movies in the 32-bit Windows build: those of the worlds in story mode, and any of them in full screen

## Sound and video (step 7)

The game's own sound system (`src/sound/SoundEngine.cpp`: effects, priorities, listeners) stays. What it does with DirectSound goes to an
own mixer, `include/SoundMixer.h`, that calculates with whole numbers and gives every system the same samples; SDL only plays them.
All builds use it.

- [x] The mixer (volume, pan, pitch, loops) and a reader for AIFF and WAVE files that is independent of the byte order, both tested number
  by number (`tools/soundtest`)
- [x] `include/PlatformSound.h` for the sound card, with SDL. Without a sound card the game goes on in silence
- [x] The sound system on the mixer for builds without DirectX, with the outputs "basic" and "stereo". Every sound file of the game (325)
  read like the original does (`gametest /gamesounds`), except that it plays the 8 bytes in front of the samples as well and leaves out the last 8 (`ParseAiff`)
- [x] The input thread and the main thread shared data without a lock, as in the original. All of it is behind `cControlLock` now
  (`include/ControlInterface.h`); a build with `-fsanitize=thread` finds nothing any more in demo races and a race with a human driver
- [x] Sounds in space, as DirectSound calculates them for the output "3D" (`/highqualitysound`): distance, direction, Doppler effect.
  `src/sound/Sound3D.cpp` follows measurements of DirectSound on Windows 11, which are in `tools/soundtest`: at most 0.15 dB away
- [x] Races that end by themselves, one after the other, under `-fsanitize=address`: memory from `new[]` that went back with plain `delete`,
  wheels that used a deleted collision object, flares of deleted thrusters (`docs/BUGS.md`)
- [x] Quitting at any moment of a race no longer uses deleted memory: track and world go first (`cGameManager::LeaveWorld`), as when leaving
  them for the menu. Tested at ten moments; not yet tested in the hub worlds, which need a player
- [x] Music: the ADPCM files, decoded in a thread of its own (`src/sound/Music.cpp`). All 27 files give the same samples as the decoder of
  the original (`gametest /gamemusic`, compared in 32-bit Windows)
- [x] `/soundfile FILE` writes the sound of a race into a file, for tests: the same in every run and with every compiler. For that `/seed` now
  also fixes the random numbers of the decoration, which choose the view of the demo camera, from where one hears; and logarithm, power and
  `rand()` of the sounds are the port's own (`include/PortableMaths.h`)
- [x] Loud races were distorted: of the samples in demo races 0 to 4 (1500 steps, `/fast 5`) 0.1, 0.01, 0.1, 0.01 and 1.5% were cut off
  at the limit. The mixer now turns down for a moment instead (`cSoundMixer::TurnDown`); that makes the loudest race 1.4 dB quieter
- [x] The mixer on 32-bit Windows as well; DirectSound, the CD player and the commentary that was never started are gone, and libvorbis with
  them. `gametest` keeps the samples that the original's readers gave as checksums
- [x] 32-bit Windows calculated the last digit of `Acos` and `Atan2` differently for some negative numbers: the compiler went on with the
  results of functions in the FPU, at 24 bits. They now come back in the SSE registers (`LR2_SSE` in `include/PortableMaths.h`).
  `platformtest` runs the maths at the game's FPU setting too
- [x] The MPEG-1 files of the game decoded to pictures and sound (`include/MovieFile.h`), with pl_mpeg for the pictures and minimp3 for the sound
  (`third_party`). In all seven files as many pictures and sounds as ffmpeg finds; pictures at least 53 dB, sound at most 2 of 32768 away from it.
  The same bytes with every compiler (`gametest /gamemovies`). Damaged files do no harm
- [x] Movies on the screen (`src/video/MoviePlayer.cpp`), through `BeginMovie`, `ShowMoviePicture` and `EndMovie` of `cRenderer`. The three at the start
  of the game follow each other at the right moment; the sound that leaves the game is that of ffmpeg, without a gap
- [x] The yes button and Start of a controller skip a movie as well, not only Escape: the consoles have no keyboard

## OpenGL (step 8)

A renderer of its own on top of `cBasicRenderer`, chosen with `/renderer opengl`; DirectX stays the default where
it exists. The window and the context come from `PlatformWindow.h`, so the renderer knows nothing of SDL. Only what OpenGL ES 3 has too.
Tested on Linux without a screen (Xvfb and the software renderer of Mesa), and against pictures of the DirectX renderer (`/pictures`).

- [x] Window with an OpenGL context on Windows and Linux; clearing and showing the picture, `/pictures`, F10, and the movies.
  `OpenGLRenderer.cpp` takes what it cannot draw yet from `cNoRenderer`; at the end it is to be based on `cBasicRenderer` directly, then
  the compiler names what is missing
- [x] Textures: all formats of the game, smaller pictures, cube textures, the sky box of the level in chrome. `ReadTextureImage`
  (`include/TextureImage.h`) turns every image into 32 bits for all later renderers. In all five demo races each texture is the same as
  with DirectX (`/texturesums`)
- [x] Flat pictures: text, menus, loading screen, map, single polygons such as flames (`RenderOverlay`, `RenderPolygon`); how textures
  repeat, redirection, white where there is no texture. With `/halfpixel` they are the same as with DirectX to 4 of 255, except for about
  15 pixels that are exactly at the limit of transparency. The game never draws lists of lines or triangles, nor polygons with two textures
- [x] Models with their plain texture: vertices, indices, matrices, lights and materials, transparency, depth, wireframe, mirrored
  pictures. In all five demo races they are the same as with DirectX to 2 of 255, except for 30 to 340 pixels per picture at edges and at
  the limit of transparency. The game never turns fog on, so there is none here. The races are drawn about twice as fast as with DirectX
- [x] The kinds of texture on models (`eMapType`): surroundings mirrored in cars and water, several textures at once, moving ones.
  `GetTexturePasses` in `cBasicRenderer` says for all later renderers how the eleven combinations are drawn. The same as with DirectX in all
  five demo races, and with six of the other seven combinations forced on every model. Bumps are never drawn: DirectX has no combination for them either
- [x] Terrain with its levels of detail, holes and layers, and the sky. `DrawTerrain` in `cBasicRenderer` makes the strips for all later
  renderers. The same as with DirectX in all five demo races, also at low detail. The picture is always erased, although the DirectX
  renderer leaves that to the sky: no difference was found, and it costs nothing today. The wireframe of the terrain is not there, nothing
  turns it on (`cApplication::DrawLines`)
- [x] Particles (dust, smoke, rain, sparks) and the sun, which is made of overlays and was there already. `GetParticleCorners` in
  `cBasicRenderer` puts a particle on the screen for all later renderers. The same as with DirectX in all five demo races and mirrored,
  except for 20 to 410 pixels per picture; the sun was compared pinned to the middle of the picture
- [x] Shadows with the stencil buffer (at the highest detail; the soft ones are models and were there already) and the overdraw map
  ("/overdraw"). The same as with DirectX in all five demo races and mirrored, except for 50 to 540 pixels per picture; about 2000 in one,
  where the side of a car and the edge of its shadow have the same depth, which gives stripes with both. The game never draws into textures
- [x] Pictures of all five demo races and the menu compared with DirectX; the differences explained or gone. Also where point lights and
  spotlights shine, and the car builder. With "/halfpixel" and without compressed textures all are the same except for single pixels
  (17 to 740 of 307,200, mostly at edges): races, countdown, exploring two worlds, menus, both builders. No spotlight was found switched on, so
  the start lamp was turned into one for the test, and into one that takes light away, as one lamp in the ice world does. Not compared: bonus games,
  two players, most of the menus for load and save
- [x] The setting "Screen resolution" in the menu with OpenGL. `cBasicRenderer` offers the five sizes the game takes, as far as the screen has
  that many pixels, so every later renderer has them too; it only needs `ResizeOutput`
- [x] Default renderer of 64-bit Windows and Linux. Full screen is that of SDL, which makes room for other programs. The window may have any
  size, the picture is fitted into it. A lost context needs no code: unlike a device of DirectX 8 it survives full screen, minimising and
  a new mode of the screen; only after a crash of the graphics driver the game has to be started again
- [x] OpenGL ES 3 where there is no OpenGL 3.3, such as on the Raspberry Pi; "/opengles" forces it. A demo race looks the same with both:
  with the driver of NVIDIA pixel by pixel, with Mesa to 2 of 255. On the Raspberry Pi (V3D) only the start was tested: it takes ES 3 by
  itself and accepts the shaders. The 64-bit driver of Intel for Windows (31.0.101.2140) crashes with ES 3 while it draws a plain
  rectangle, the 32-bit one does not, and no checker finds a mistake of ours. The game only uses ES 3 there if it is forced to
- [x] A race on the Raspberry Pi 4 (aarch64) with its graphics chip, OpenGL ES 3.1: three races are the same as on Windows (1001, 311 and 1001
  steps), the pictures look right. One picture for each step of demo 3 as fast as it can, without a screen: 102 per second at 640x480,
  49 at 1280x720, 24 at 1920x1080
- [x] Faster at large sizes on weak graphics chips such as that of the Raspberry Pi 4: each model looked up a second texture it did not have, and could leave out
  pixels, so the chip could not skip hidden ones. Now there are four shaders for models. In a race with 6 cars 60 pictures a second instead of 44 at 1280x720
- [x] More of the same: the terrain was drawn again for each of its up to four textures, which was 7 of the 17 ms at 1280x720. Now the shader adds them up at
  once: 44 pictures a second instead of 34 at 1920x1080, 63 instead of 60 at 1280x720, where the processor is the limit now ([SPEED.md](SPEED.md))
- [x] Bonus round: wrong characters in "TIME LEFT", only in 64-bit programs. The display read the time at a fixed place of 32-bit programs (`cHUD::UpdateBonusTimer`).
  The time itself was right. Two more such places were right by chance and use the real types now; a search through all sources found no others
- [x] Raspberry Pi 4: the processor's part of a picture, mostly the driver's work for about 500 draw calls. Joining models with the same settings would save at most
  215 of them, 2.7 of 14 ms, but each drawing would have to be held back. Left as it is: with Vulkan (step 12) a draw call should cost much less. Measure again then ([SPEED.md](SPEED.md))

## Better picture (step 9)

With a picture of 4:3 everything stays as in the original. The state of a race must not depend on the picture.

Widescreen, tested with 1280 x 720 and 1680 x 720:

- [x] Races show more at both sides, instead of less at the top and the bottom. The state of a race of 710 steps is the same as with 640 x 480
- [x] The display of the race (speed, map, places, weapon, results) keeps its shape and stays at the edges of the picture. Everything is
  still laid out for 4:3; an overlay or text with an `eScreenHold` is moved when it is drawn, for every renderer. The menus can use the same.
  Pictures with 4:3 are the same byte for byte
- [x] The parts of the display that no test showed: battles, bonus games, time trials, golden bricks and upgrades fit. The sign over a target
  was looked at with a temporary build, the signs for stealing weapons (the same way of drawing) were not
- [x] Menus, builders, selection of racers and cars, pause and text boxes keep their shape, in the middle. "Middle" is what every overlay starts
  with; one that reaches from edge to edge still does. The brick pattern behind the menus goes on at both sides, looked at up to 32:9
- [x] Loading screens fill the picture: their colour and lines go on up to the edges. Fades cover the whole screen; drops and flakes on the lens and the
  flares of the sun keep their shape, they always went by the shape of the view (drops and flakes grow with the width of the screen)
- [x] Two players: "/split 1" and "/split 2" start such a race; view and display fit in both. Side by side the text is tall and narrow, as the
  original lays it out for half the width; no menu of the original offers it
- [x] OpenGL starts with the size of the screen, or in a window with three quarters of it, as long as nobody has chosen a size. "Screen
  resolution" offers wide sizes too, as many as have room on the screen, and also works in a window. Full screen was tested on virtual
  screens in Linux: 16:9, 21:9, 5:4 and upright, which gets 4:3

High frame rates (the game calculates in fixed steps, the picture is to be drawn more often):

- [x] What is already smooth, measured with `/between 4` in nine races and games: everything with physics lies between its last two steps, so cars,
  their parts, other things that move, cameras and shadows. With OpenGL the picture waits for the screen and is drawn at its rate; nothing else
  limits it. In four of them the state is the same with 1, 2 and 5 pictures for each step, and nothing ran faster or slower. Only the random
  numbers for decoration fall differently. What follows still jumps 30 times a second. Not measured: lightning, lasers, weapons, menus
- [x] Smooth particles: `cParticleManager` keeps the place and size of each one step ago, and both renderers ask it where to draw. What is put
  somewhere else says so (`StartAnew`, `MoveOldPlace`). Measured in ten games: the movement of a step is spread evenly over its pictures. Colour
  and turning still change once per step. Snow, fireworks, geysers and gold bricks are done too, but no test drew them for certain
- [x] Smooth what turns or grows evenly without physics (`SubFrame.h`): the bands around the pickups of weapons and bonus games, the thunder ball,
  the tornado, the rings of the shockwave and of explosions, the shards of the gold brick, the vortex of the bonus games. Measured by following
  a point on each; gold brick and vortex were in none of the games used for that and are only calculated the same way
- [x] Wheels go up and down, cars rise in a wheelie and sit beside their physics between two steps, too (`cLegoCar::StoreOldPQ`). Measured in two
  races: the wheels jumped by up to 0.04 at the change of steps, now by 0.0001; the cars hardly jumped there, none did a wheelie. The
  tornado had another cause: it took its direction from the driver, not from the car
- [x] Shapes that are built anew with each step move evenly: the spreading shell of the thunder ball (more than a unit per step), the flying
  pieces of the ice spikes, the slizer's trail (its end was up to 2.3 units ahead of the slizer). The waves on the thunder ball before the
  blast jump at random with each step; that is how they are meant to look, so they stay
- [x] Water and rain move evenly: height and picture of the sea, water sheets, waves and flow of the streams, rain drops. Measured in seven games.
  Drops and splashes of the waterfalls are particles and were done with these
- [x] Drivers and other figures with a skeleton move evenly: `cSkeleton` keeps the bones of one step ago, and the skin is written for the picture.
  Measured in four games. The head is an object of its own and was even already, so it moved against the body before
- [x] Pictures that move over a surface: waterfalls (measured in four games) and the turning shine of shields, crystals and portals (measured by
  calling them directly, as none of the games showed one). The tracks of cars are a row of whole pictures, there is nothing in between
- [x] The ends of the flame trail and of the skid marks (also ice cracks and the corkscrew's furrow) follow the car that is drawn. Before, they
  trembled against the wheel by up to one step; now they keep the same distance as in retail (one step behind the wheel). Measured in two games
  with the flames, and in two with the skid marks, switched on for all cars
- [x] Display, menus, fades and the drops on the screen move evenly: all are overlays and texts, so `cOverlayManager` keeps them as they were one
  step ago and draws them in between. What gets another texture or text, or appears anew, is shown at once, and so is the pointer of the mouse,
  which must not lag. The flare of the sun is placed for each picture by itself. Measured in seven games with a driver and in the menus
- [x] Settings for both in `settings.ini`: `VSync` was there already, `FrameRate` is new (also `/framerate N`), a limit for screens without VSync or to
  save power

## Bug fixes and options (step 11)

- [x] Without the game data in its folder the game crashed; it says now what is missing, or which file is damaged or not complete, and where it looked
  (`src/file/GameFiles.cpp`). Compares the sizes in the lists with the files, which takes no time that one notices. It also starts without the folder "game data",
  then there is no music and no movie
- [x] Real force feedback for wheels and joysticks (spring, friction, direction of a push) through the haptic part of SDL, with the numbers the original
  gives DirectInput (`src/platform/sdl/Force.cpp`). `tools/forcetest` makes a wheel, a joystick and a gamepad with Linux' uinput and looks at what
  arrives there; `forcetest watch 30` does so while the game runs. In a race of 1700 steps the spring changed 185 times, the friction 14 times and there were
  16 jolts, and the calculations are the same with and without a wheel. Not tried with a real wheel, and on Windows with none at all
  - A race with `/demo N` has no forces: the computer drives all cars there. It needs `/drive 0`
  - SDL 3.4 forgets the name of each device it opens this way, 11 to 17 bytes each time a wheel is plugged in
- [x] Mouse in the menus: `cMouseControl`, its pointer and the places that ask it were complete, but switched off (`cSecondaryControls::SetControllerActive(3)`
  is never called). It works in all menus, the builders and the entry of names; the pointer shows from the first movement on, until a key is used
  - It reads the mouse itself and not as controller 3, which would have been recorded and sent over the network like a player
  - `/menukeys` files can move and click it (`src/debug/KeyScript.cpp`)
- [x] The pointer also in the pause menu and in the menu after a race: the original makes it only for the menus before a race, and frees its
  texture then. Now its texture loads with the race as well, and each menu in a race begins and ends the pointer
  - A click also closes the message after loading or saving, which took only a key
  - `/pausekeys` drives these menus in tests, and `/keys` works in battles and bonus games, too

## Speed (step 11)

The state of every race stays the same bit for bit. Nothing is changed before it is measured.

- [x] Measure where the time goes: `/times FILE`, figures and how to compare in [SPEED.md](SPEED.md). Drawing takes 90 % and more on every
  machine; all of the game logic is 1.4 of the 33 ms that a step has on a Raspberry Pi 4
- [x] Drawing with OpenGL, the part of the processor: nothing is set twice, and the layout of the vertices only once (`include/OpenGLState.h`). A picture
  takes 0.99 instead of 1.35 ms on a PC, and is the same to the byte
- [x] The figures of the Raspberry Pi 4 with nothing else running, without `/times`: 65 pictures a second at 640x480, 44 at 1280x720, where the graphics chip is
  the limit
- [x] The terrain was put together and sent again for each picture. Its points now stay on the graphics card (`MakeTerrainPoints`), only the indices of what is in
  sight are sent. "Objects" takes 0.18 instead of 0.29 ms on a PC, 4.3 instead of 5.6 ms on a Raspberry Pi 4; every picture is the same to the byte
- [x] The terrain and all models are sent to the graphics card at the end of loading (`SendEverything`), no longer when they come into sight. The start of a race
  stops a Raspberry Pi 4 for about 55 instead of 235 ms. `/times` lists the twelve longest pictures of the races with their parts
- [x] Each model sends its material and matrices one by one. On a Raspberry Pi 4 that takes 0.65 ms of a picture, the 500 draw calls themselves 6.3 ms, all of it
  in the driver. So uniform buffers would gain next to nothing; only fewer draw calls would
- [x] DirectX 8 needed 21 ms for a picture on the Windows laptop, as retail does: for each layer of the terrain the processor waited until the graphics card had
  drawn the one before. Now all layers are written at once, and a picture takes 7.6 ms and is the same to the byte
- [x] DirectX 8: points and indices that change were changed where the graphics card draws from, and the shadows' points even read back from there, which
  cost half of each picture. Now they are changed in memory and sent to a place that is free: 3 ms for a picture instead of 7.4, the same to the byte
- [x] The first two pictures of a race still take 40 to 60 ms on a Raspberry Pi 4, 20 ms of it for models that are sent already. Probably the driver, which builds
  its shaders when something is drawn for the first time. Left as it is: two pictures at the very start, before anyone can drive
- [x] The first picture of a race takes 120 ms with DirectX 8 on the Windows laptop and about three later ones 12 to 22 ms: the driver builds a program for each new
  combination of settings, 9 to 19 ms each, about ten times and never twice. Left as it is: most of it falls into the first picture, right after the loading screen
- [x] Changing models are sent about 20 times for a picture and indices 11 times: two thirds are figures that move, the rest shadows on the ground. Those send all
  there is room for; to send only what is used was tried and gains nothing measurable, neither on a PC nor on a Raspberry Pi 4. All of it takes 0.7 of 23 ms there
- [x] Loading: 1.3 s for the menus and 1.5 s for a race on a Raspberry Pi 4, 0.15 and 0.2 s on the Arch computer. No part stands out ([SPEED.md](SPEED.md))
- [x] Memory: how much the game needs at most, and what for ([SPEED.md](SPEED.md)). Without a picture 26 MB in a race with 6 cars, a quarter of it sounds. The Wii has 88 MB
  in all, the first PSP 32 MB. The original's block of 50 MB, which only the Windows program uses, is not asked for elsewhere any more.
  The 1.2 MB of menus is only what is loaded when one quits from there: after 20 times menu and race the game holds no more than after a few
- [x] Memory with OpenGL: the textures of a race are 34 to 49 MB, all uncompressed, and the terrain's points 19 MB, both on the graphics card. Of the 126 MB the system
  counts on a Raspberry Pi 4, 53 are libraries of the graphics driver ([SPEED.md](SPEED.md)). Nothing to do on such computers
- [ ] For a Wii or PSP, with step 13: packed textures (half a byte for a pixel without transparency, so an eighth), smaller points of the terrain (19 MB, 36 bytes
  each; half is possible), and the speed of the game logic, which is small on all computers of today. Three cubes for reflections are 10.5 MB of the textures

## The first release (step 12a)

Wanted by the user, after a really solid base. For all systems covered by then, at present Windows x64 and x86, Linux x86-64 and Linux aarch64 (Raspberry Pi).
The rules of the launcher are in https://github.com/elripalda/RecompLauncher (`docs/ADD-SUPPORT.md`, `docs/DEVELOPERS.md`), those of recomp.fyi at
https://recomp.fyi/spec. Read both again before starting, as they may have changed.

- [x] An option that says where they are: `--game PATH` or `--game=PATH`, a folder or a file in it, also with spaces and letters outside ASCII. It becomes the current folder, so
  the files of the test options and `crash.txt` go there too. The table of the archive was read before the program had started, from the wrong folder; now with the first block
- [ ] One of about 140 short races on the Arch box, with 8 of them started at once, did not end within 20 seconds (`--game=PATH`, `/renderer none /fast 5 /steps 300`), and its
  states were not all written. 129 more under the same conditions, and later 840 with 21 to 30 of them at once, were all the same and ended. Cause not known; seen once, on 2026-12-27
- [x] Saves and settings in a folder of choice: `--data PATH` or `RECOMPLAUNCHER_DATA`, the option first. Photos and the log of a crash (`logs/crash.log`) go there too, and on Linux
  a trace of all files shows nothing outside it but the shader cache of the graphics driver. `LR2.cfg` (the size of the screen) was read before the program had started: from the
  wrong folder, and with `--game` it left the list of the game's files empty. Now it comes after both folders are known
- [x] Packages for Linux: an AppImage for x86-64 and one for aarch64, which also run unpacked, with system and processor in the name (`tools/appimage.sh`), built by GitHub Actions
  for each pull request and each tag such as `v1.0.0`. Never with game data; the licences of the libraries go with them. 4 MB each; SDL is part of the program. Races with them are the
  same as with our own builds on Arch and on the Raspberry Pi, as a file and unpacked, with OpenGL and Vulkan
- [x] Packages for Windows: a zip for x64 and one for x86, a good 2 MB each, without a need for Microsoft's runtime library to be installed (`tools/package.ps1`). The DirectX 8 SDK
  cannot be on GitHub's computers, so the x86 one draws with Vulkan or OpenGL. Built by hand with `LR2_DX8_SDK` it has DirectX 8 too
- [x] For a tag such as `v1.0.0` GitHub Actions puts all packages into a draft of a release (`tools/release.sh`), with the text in `docs/RELEASE_NOTES.md`. Only the user publishes it
- [x] Started by a double click on Linux the current folder is mostly the home folder: then the game's files are also looked for beside the AppImage or the program
- [x] `recomplauncher.json` in the top folder and in every package: how to recognise the game data of the user, start, saves, settings, exit codes. Checked
  against the schema of the launcher and against the options the game knows (`tools/launchertest.py`), and started the way the launcher does it (`tools/launcherstart.py`)
- [x] `.recomp.json` in the top folder for recomp.fyi, checked against its schema
- [x] Each package of GitHub tried on its system from an empty folder: races the same as with our own builds with every renderer; through the menus into the character builder; beside
  the game's files; and started as the launcher does it. On Windows x64 and x86, on a PC with Linux and on a Raspberry Pi. The launcher itself: see "Waiting for the user"
- [x] After the first release: the status "released" in `.recomp.json`
- [x] The "Get it on RecompLauncher" badge in the README. It leads to the start page of the launcher until the game is listed there, then to its own page (see "Waiting for the user")
- [x] The release `v0.1.0-beta.1` as a draft with notes on what works and what does not (`docs/RELEASE_NOTES.md`), made by the tag. Its files race the same as our own builds. The user publishes it, and lists it on the site of the launcher if wanted

## Vulkan (step 12)

A fourth renderer, `/renderer vulkan`, beside DirectX 8, OpenGL and none. It is built on `cBasicRenderer` like the one for OpenGL and shows the same picture.

Decided beforehand:
- Vulkan 1.1 without extensions but those for the window, so that old drivers and MoltenVK (macOS) can run it. The library is loaded when the game starts, as with OpenGL: the
  program also starts where there is none.
- The headers of Khronos go to `third_party/khronos`. The shaders stand in the repository as text and as SPIR-V, so that building needs no Vulkan SDK; a script makes one from
  the other, and a check says whether they still belong together.
- What both renderers calculate in the same way (states, materials, lights, passes, what stands for what) is in `cShaderRenderer`, between `cNoRenderer` and the two, and not
  written twice. `cBasicRenderer` stays free of it: a Wii has no shaders.
- OpenGL stays the default where there is no DirectX 8 until Vulkan has proved to be better.

- [x] Loading the library, choosing a graphics card, a window with an empty picture in the background colour that can change its size; `/checkvulkan` with the validation layers
  - `/graphicscard N` takes another card than the fastest kind. `/checkvulkan` does not start without the validation layer, so that a check that checks nothing cannot look like a good one
  - Seen: Intel UHD and GeForce MX130 (Windows), RX 9060 XT and Mesa's Vulkan on the processor (Arch), V3D (Raspberry Pi 4): no message of the layer, also while the size of the
    window changes, and the race runs as with "none". The driver of the Raspberry Pi has no pictures for SDL's invisible screen, it needs a window (weston without a screen is enough)
  - The Vulkan SDK has the layer only for 64-bit programs; the 32-bit program ran without it
- [x] What both renderers share moves out of `OpenGLRenderer.cpp`. The pictures with OpenGL stay the same to the byte
  - `include/ShaderRenderer.h`. What something is drawn with (depth, blending, culling, stencil) is one structure now, `sDrawState`: OpenGL sets it before each drawing, Vulkan
    can choose its pipeline by it. A renderer only adds clearing, reading, textures and drawing
  - Compared on Arch Linux with the program before: 209 of 210 pictures of races, battle and split screen are the same (the other one is from before the
    start and differs between two runs of the old program as well), and all of 60 with `/overdraw`, `/halfpixel`, `/opengles`, `/mirror` and split screen, 36 of the menus and 45
    of a bonus round. The last two run by the clock, so both programs got an artificial one. Same speed on the Raspberry Pi 4 (16 ms at 1280 x 720)
- [x] The game's own picture and the copy to the window, `/pictures`, `/shown` and photos
  - Clearing costs nothing if it is the first thing in a picture, which is what chips that draw in tiles want
  - Checked with four coloured corners painted into it: at the right place at every size of the window, the rest black, the right way up in the window and in the saved picture.
    Changing the size in the menu works as with OpenGL
- [x] Memory: buffers and textures in few large blocks, sending through a buffer of its own, waiting for nothing that is still in use
  - `include/VulkanMemory.h`: blocks of 32 MB for textures and 8 MB for points, two buffers of 4 MB for sending, and memory for what changes with every picture.
    What the game deletes is kept until the pictures that may use it are done
  - Tested without a picture: `/texturesums` reads every texture back from the graphics card. All sizes of all textures are the same as with OpenGL in the five demo races,
    a battle and with two players (Arch), four of these on the Raspberry Pi 4, one on Intel UHD and GeForce MX130 (Windows). No message of the layer, its check for missing waits included
  - 13 races after each other in one program: the memory stays the same, 79 MB with Vulkan and 144 MB with OpenGL (Arch; Vulkan draws nothing yet, so this will grow)
  - `gametest` takes and gives back 20 000 pieces at random with functions that stand in for the driver, and lets the memory run out
  - The surroundings for models and the points of the terrain are now updated in the shared class when a level is loaded, before only with OpenGL
- [x] Overlays, texts, particles and polygons: the menus look as with OpenGL
  - `include/VulkanPipelines.h`: a pipeline for each combination of settings, made when it is first needed. The place on the picture, the stencil value and the shift of the
    depth are set while drawing, so they need none of their own
  - The shaders are in `src/render/shaders`. After a change `tools/shaders.py` compiles them (Vulkan SDK or the packages glslang and spirv-tools); CMake stops if that was forgotten
  - Compared: 6 menus on Arch Linux and the Raspberry Pi 4, one without moving parts on Intel UHD and GeForce MX130 (Windows). No colour differs by more than 2 of 255, but for up to 3 pixels in a picture. They
    lie at the edges of pictures without soft edges, where what is less than half opaque is left out: there a rounding decides. The driver and the heads in the builder,
    the map, sun rays and sparks are there, too; what is made of models is still missing
- [x] Models: the shaders of OpenGL, one pipeline for each combination of settings. With them come the sky, the sea and reflections
  - What does not change while something is drawn (light or not, how textures are combined, which parts its vertices have) is fixed in the pipeline, so the graphics chip
    has fewer decisions to take for each pixel
  - Vertices and indices that never change are sent while loading, the others anew for each picture
  - Compared with OpenGL on Arch Linux: 36 pictures of the menus with the builder have at most a few pixels that differ visibly, where a rounding decides. In a bonus round
    everything but the terrain looks the same. No message of the layer (Radeon, Mesa's Vulkan on the processor, Raspberry Pi 4). 13 races after each other: 86 MB and no more
- [x] Terrain
  - Its up to four textures are added up in one go, as with OpenGL. With the light that makes five sets of descriptors. Vulkan promises only four, but the graphics cards
    here have more; one with fewer is not chosen
  - Compared with OpenGL on Arch Linux: 130 pictures of 10 races, a battle and split screen among them. In a picture with 307 200 pixels 30 differ by more than 2 of 255 on
    average, 200 at most, scattered along edges. No message of the layer (Radeon; Raspberry Pi 4 with one race)
- [x] Pipelines made in advance: each was made when it was first needed, which held up a picture by up to 75 ms on a Raspberry Pi 4 and 13 ms on the Arch Linux PC
  - `src/render/VulkanLooks.h` lists the 48 that the levels, battles, bonus rounds, split screen and menus use. A thread makes them from the start of the game on. In the
    races measured none was made while drawing any more
  - No file of our own: the drivers keep what they made themselves. The thread takes 0.8 s at the first start and 5 ms from then on (Raspberry Pi 4), 154 and 7 ms (Intel UHD),
    57 and 4 ms (GeForce MX130), 0.1 s and 1 ms (Radeon)
  - `/checkvulkan` prints one that is not in the list, `tools/vulkanlooks.py` adds it. To be done again after shadows and movies
- [x] Shadows with the stencil buffer
  - They need the highest detail in both sliders of the graphics menu. `/effectsdetail N` sets the second one for tests, as `/graphicsdetail N` the first
  - Compared with OpenGL: 130 race pictures on Arch Linux with 70 different pixels on average, 1702 at most, six on the Raspberry Pi 4. The most are the stripes that DirectX and
    OpenGL have as well where the side of a car and the edge of its shadow have the same depth. The overdraw map is the same too
- [x] Movies: a texture that is sent anew for each picture. On Arch Linux the pictures are the same as with OpenGL, bit for bit;
  on the Raspberry Pi 4 they differ by 1 of 255 at most
- [x] All pictures of races, battle, split screen and bonus round compared with OpenGL, no message from the validation layers; Windows, Arch Linux, Raspberry Pi 4
  - Ten races each (five levels, two driven, battle, split screen, 16 cars), 640 x 480. Pixels that differ by more than 2 of 255, out of 307 200:

    | | Pictures | On average | At most |
    |---|---|---|---|
    | Arch Linux, Radeon | 130, and 81 of menus and a bonus round | 23 | 200 |
    | Windows, Intel UHD | 70 | 13 | 137 |
    | Windows, GeForce MX130 (three races) | 21 | 37 | 227 |
    | Raspberry Pi 4 | 70 | 28 | 243 |
  - The state of the race is the same with both everywhere. A bonus round on the Raspberry Pi 4: 73 to 353 pixels once the camera stands still; before that the two runs are not at the
    same moment, as the clock of the test goes on with each question for the time
- [x] Speed against OpenGL on all three, above all the 500 draw calls on the Raspberry Pi 4. Then decide which is the default
  - Vulkan is faster: Raspberry Pi 4 9.0 instead of 13.1 ms for a picture, Windows laptop 1.7 instead of 3.0, Arch Linux 0.67 instead of 0.71 (640 x 480, [SPEED.md](SPEED.md))
  - Points and indices are written straight into the memory of the graphics card where that is possible. Before, each race on the Raspberry Pi 4 stopped once for 0.1 s
  - Decided: Vulkan becomes the default where there is no DirectX 8, that is on Linux and 64-bit Windows, once the next box is done. 32-bit Windows stays with DirectX 8
- [x] Losing the graphics card or the window (driver restarted, computer asleep, window made as small as it gets)
  - Before, the last picture stayed for good while the game went on. Now Vulkan starts again from nothing: files are read again, points and terrain come from the game's memory, only the
    letters of the fonts are kept as a copy. If that fails, the game goes on without a picture and tries again each second, ten times in a row at most
  - Tested with `/losecard N`: after each loss the pictures of races are the same to the byte as without, on Windows (both cards), Arch Linux and the Raspberry Pi 4; also menus, a bonus round
    and movies on Arch Linux. Not tested: a driver that really restarts, a computer that really sleeps
  - A window without height, minimised and back, 3 times in a race on Windows: no error, no message, the same race. That worked before
- [x] Vulkan as the default on Linux and 64-bit Windows, and OpenGL by itself where Vulkan does not start
  - Tried on 64-bit Windows, Arch Linux and the Raspberry Pi 4: no Vulkan library, no driver or no such graphics card, and only the processor to draw. OpenGL draws the same picture then as with
    `/renderer opengl`. With `/renderer vulkan` the game says what is missing instead
  - `/opengles` and `/checkopengl` choose OpenGL by themselves

## macOS (step 13)

Tried on a MacBook with an Intel processor and macOS 26, with Apple's Clang 21 and SDL 3.4.22 built from source.

- [x] It builds with the strict settings. Apple rejects `sprintf`; `snprintf` with `std::size` stands in for it everywhere
- [x] Same results: 71 of 71 functions as in the original, and races in all five worlds and with a driver are the same bit for bit as on Windows
- [x] OpenGL 4.1 without errors. There is no Vulkan without MoltenVK, the game then takes OpenGL by itself
- [x] macOS sends from an IPv4 address the computer has lost, so a network game would have stopped when it changed. The game asks before now
- [x] Menus, both builders, a movie, weapons, the bonus game and split screen, looked at as pictures
- [ ] Sound, controllers, full screen and a network race against the other systems
- [x] An application (`.app`) looks for the game's files beside itself, as the AppImage does
- [x] macOS blocks packets to the own network until the player allows them. A program without a certificate is known to it by its code, so each new version was blocked again. Signed with
  `codesign -s - -i racers2-pc-sdl -r='designated => identifier "racers2-pc-sdl"'` the permission stays. The program itself has to be the main one of the application, no script
- [x] A network race of an application against Linux, through the server
- [ ] An application with an icon, made by GitHub for Intel and Apple processors. So far it is made by hand
- [ ] A Mac with an Apple processor
- [ ] `/renderer vulkan` and `modern` with MoltenVK

## Multiplayer (step 10)

- DirectPlay is replaced by own network code behind a header of its own, like the rest of the platform layer.
- Local network: games are found by themselves, and joining by address works too.
- Internet: joining has to work without setting up the router. How players find each other and connect (a small server, a relay) is still open.
- Steam, if possible: invitations, lobbies and Valve's relay as a second way to connect, never needed for playing. To be settled first: the
  Steamworks SDK is not free software and needs an app ID; it must fit the licence of this project and stay out of the repository. It
  does not exist for all the systems of step 13.
- As in retail only the inputs are sent, so every build has to calculate the same bit for bit. Players on different systems can then
  race each other; the state hash finds a game that has drifted apart.
- Crossplay is a requirement: every system of this port can race every other one, the Wii and the PSP of step 13 included. For that:
  - One protocol for all, described in `docs/NETWORK.md`: every field with a fixed size and byte order, no structure as it is in memory.
  - Only `src/platform/` knows the network functions of a system. One without BSD sockets gets its own file for `PlatformNetwork.h`,
    with nothing changed above it. So the header asks for no more than UDP over IPv4, and what a system may lack (names, the list of
    networks) is allowed to find nothing.
  - No threads needed, and little memory: fixed limits instead of buffers that grow.
  - Joining compares the version of the protocol and a checksum of the race data, and says what differs instead of drifting apart later.
  - Steam or another service is only one more way for the same packets. A game opened through it must not shut out the other systems
    without saying so.

Steps, each small enough for one branch. The local network has to work properly before anything about the internet is started:

- [x] Packets: `include/PlatformNetwork.h` with the sockets of the system (Winsock or POSIX), tested by `platformtest` between two sockets
  of the same computer. It also knows the broadcast address of every local network, for finding games
- [x] Connections on top of the packets (`include/NetConnection.h`, described in `docs/NETWORK.md`, tested by `tools/nettest`): messages that must arrive and in order, messages that may get lost, large ones in pieces (the car
  alone has 764 bytes, a packet holds 1200), and noticing that the other side is gone. Independent of the game, with a test that loses,
  doubles and swaps packets, from a fixed seed
- [x] The messages of the game in a fixed byte order (`include/NetMessages.h`, described in `docs/NETWORK.md`). The game sends its structures as they are in memory; between a
  PC and a big-endian system (Wii) that fails. Tested against fixed bytes, so that every system proves it writes and reads the same
- [x] Joining compares the version of the protocol and the race data, with a message that says what differs, in the nine languages of the game. The program
  itself is not compared: it is another one on every system. All 1857 files that a race depends on are read when the network is used for the first time
  (97 MB; 0.2 s on a PC, 0.7 s on the Raspberry Pi 4). For the Wii and the PSP that takes too long: calculate the sum when the data are converted
- [x] A game over the network (`include/NetSession.h`): opening, finding, joining, leaving, who is in it, messages between the players.
  Tested by `tools/nettest` with calculated computers, up to eight players in a bad network
- [x] `cNetworkManager` with this session in place of DirectPlay, on every system: sockets, the list of games, the player list
  with its game IDs, a player who leaves. `NoNetwork.cpp` and the DirectPlay code are gone. `tools/gametest` has three of them play with real
  packets on one computer
- [x] The receiver for the game's messages, which retail does not have (docs/BUGS.md, last entry), designed from the senders and the states in
  `NetworkControl.cpp`, with the names of `LR2.MAP`; described in docs/NETWORK.md. In four steps:
  - [x] The lobby (`src/network/NetworkReceiver.cpp`): names, cars, figures and chat of the others, the race chosen by the host. All values from
    outside are checked first. `cNetworkControl` starts and ends the network. Tested by `tools/gametest` with four computers in one program
  - [x] The start: preparing, the answer from which the host calculates the delay of the inputs, loaded, and the start with the players as racers,
    the same order, random numbers and catch-up everywhere. When the list of blocks is loaded, a car with blocks that do not exist is replaced.
    Tested by `tools/gametest` with four computers, up to the message that the level is loaded; no level has been loaded this way yet
  - [x] The race: beginning together, inputs, a player who has gone, the host gone, finish. `/host N` and `/join` play one without the menu. Copies of
    the game on one computer had the same state for 1000 steps each: two, three and eight players, a battle, five tracks, a player and a host who vanish,
    GCC with Clang
  - [x] Afterwards: the end, the next race of a league, the same race again, back to the lobby, where new players can join. Copies that drive by themselves
    (`/autodrive`, `/after`, docs/NETWORK.md) went through all of it: two, three and eight players, a league, battles to the last car, a player who joins later,
    a player and a host who leave. The state is the same up to the last finish. The results now have room for 7 and 8 players
  - [x] What else differs between computers and changes the race: the detail of the graphics (boulders come less often below 5, `cBoulderSpitter`; objects
    are left out at 1, `LoadWorld.cpp`). In a network race both are as at the highest detail, for everyone; the picture keeps the own setting. Copies
    with details from 1 to 10 (`/graphicsdetail`) had the same state on all five tracks and in battles; before, most differed from the first step on
- [x] The host starts without a player whose data does not come or is not allowed, or who is never ready: after 10 seconds it ends that connection. Alone, it goes
  back to the lobby. Who is sent away reads "lost connection", as retail has no other text for it
- [x] The menu, as close to retail as possible (decided by the user): the pages of the original without any change to places or alignment
  - "2 Player" opens page 3 (Splitscreen / Internet / Network). "Internet" says what to do if there is no server in `settings.ini`
  - A league opens the lobby. Escape leaves the list of games and the lobby, and gives up a line of chat. The list of players has no gaps. A battle shows no track
  - Found with it: the name of a game could be longer than its place in the list, so a host could crash everyone who looked; and with 64 bits the menu was
    not locked while somebody was typing
  - The panel with the race in the lobby goes beyond the right edge at 4:3 and fits at 16:9. It stays so
- [ ] The menu, to be asked first because retail has nothing for it: a place for joining by address, leaving a running race (there is no pause),
  "Waiting for Players" for the guests (text 0x10f is there), a check that "Start game" is not used alone, the number of cars with computer drivers
- [x] Computer drivers in a network race, up to 8 cars together with the players. The host starts the game with `/cars 4`, `6` or `8` (as in retail without a
  network) or `/racers N`; without that only the players drive. The start says how many there are, every computer calculates them itself. Same state in all five
  worlds, in a league, with lost packets, and after a player or the host has left. Not in a battle: the computer cannot fight one, in retail neither
- [x] A race between copies of the game on one computer, without a window in front: all state hashes are the same (Linux, see above)
- [x] The same between systems, over a real network (WLAN and cable): Windows with 32 and 64 bits, Linux on x86-64 and on aarch64 (the Raspberry Pi), up to
  four together with computer drivers. Each of them was the host. Same state in all five worlds, a league, repeated races and a battle. Found with it: the
  host timed the answers in steps of the game, so where the lobby ran too fast all got the longest delay of the inputs, over a second instead of a third
- [x] A network race driven to its finish on all computers, with the results: copies on one computer, see "Afterwards". Nobody has looked at the results on
  the screen yet, that comes with the menu
- [x] A race while packets get lost and come late, and one in which a player disappears: seven races on Linux with 3 to 25 % of the packets lost, 40 ms delay that
  changes by 30 ms, packets doubled and in another order, all with the same state. Found with it: messages that must arrive were lost when the
  connection was full, repeated inputs were sometimes empty, and the lobby asked for missing data far too often when the game runs fast
- [x] While the game waits for the inputs of the others (`cNetworkManager::StopForData`), its window can be closed and a signal ends it: in less than 0.1 seconds
  instead of up to 10, with one of the others frozen (Linux, with and without a picture). The others hear of it and go on
- [x] The connections while a level loads: each update of the loading screen keeps them going (`cNetworkManager::KeepAlive`). The messages wait until the level is
  there. With a copy that needs 24 seconds to load, the others raced without it before; now all begin together. The longest silence in a level is 0.1 seconds on the
  Raspberry Pi. A computer a hundred times slower would still be too quiet for the 10 seconds
- [x] Joining by address: `/address NAME`, with or without a port. The search then asks only there, so the list in the menu shows the game of that computer, and `/join`
  takes no other. Tried with a host in another network, which the usual search does not reach. A place for it in the menu is in the list to be asked first
- [x] IPv6 in `PlatformNetwork.h`, beside IPv4: many connections at home can only be reached that way, and there no router has to be tricked,
  only its firewall. A host listens on both, `/address` takes both. Races over IPv6 alone: Windows, Arch Linux and Raspberry Pi in turn as host. The search
  in the local network stays with IPv4, which every such network has. Nothing above the platform layer looks into an address, it only compares and passes on
- [x] A host with several IPv6 addresses answers from the one that was asked. The system often chose another one, seen on the Raspberry Pi, and the firewall of
  the guest does not let that answer in. The address that a packet came to is now kept with its sender. Asked over the real network at each address:
  Windows and Raspberry Pi
- Encryption of the connections (wanted by the user), so that nobody on the way reads or changes them. No encryption of our own making: the handshake
  `Noise_NK_25519_ChaChaPoly_BLAKE2b`, https://noiseprotocol.org/noise.html, with the library Monocypher. Without certificates, so it also works in a local network.
  - [x] The library in `third_party/monocypher`, and the handshake in `include/NetCipher.h`. It gives the published values on x86, x86-64, aarch64 and big-endian PowerPC
    - The 32-bit compiler of Microsoft (19.52) makes a wrong program from it with `/O2`: if a loop copies 16 or more bytes or 16-bit numbers and one of them is
      changed right after that, the change gets lost. Half of all keys were wrong. The library is built with `/O1` there, which `nettest` checks. The list of all loops that the
      compiler converts in this way (`/Qvec-report:1`) has none of this kind in the game itself, and the 64-bit compiler does it right
  - [x] Random bytes for keys from the system in the platform layer: `PlatformRandomBytes`, `BCryptGenRandom` on Windows and `getentropy` elsewhere
  - [x] The connections with it, `NET_PROTOCOL` 4: the offer names the public key of the host, a new one for each game. The first packet of the guest and the first of
    the host are the handshake, then each packet is sealed and has a counter, the end of a connection too. See docs/NETWORK.md
    - Found with it: a single packet with a forged sender ended the connection of the player with that address. Now the old connection stays until the new one has joined
  - [ ] How a player knows that the key belongs to the host and not to somebody in between: a code that the host gives to its friends, see docs/INTERNET.md.
    Waits for the user
- [x] Internet without setting up the router: the ways compared, with costs and a proposal, in docs/INTERNET.md
  - Valve's GameNetworkingSockets 1.6.1 was looked at on 2026-12-26 (BSD licence, maintained, works without Steam). Not as the base of all
    systems: it needs protobuf and OpenSSL or libsodium, its own source says that no big-endian system is supported, and the code for
    consoles is not public. Two systems can only play together if both speak its protocol, so using it on PCs alone would end crossplay.
  - To be taken from it: the way through routers (ICE, with STUN and TURN servers as fallback). It too needs a small server of our own
    that introduces the players, and a relay for those who cannot reach each other
- The internet after that proposal:
  - [x] The packets between players and the server (`docs/NETWORK.md`), and the server as a program without game data (`racers2-server`): a host signs in, a guest asks,
    both hear each other's address. It needs nothing but the system, no SDL either. Asked from Windows and Arch Linux while it ran on the Raspberry Pi, over IPv4 and IPv6
  - [x] The game with it (`include/NetIntroduction.h`): host and guest send to each other until one gets through. Tested on one computer with two networks behind routers
    of our own (Linux network namespaces): IPv6 with a firewall and IPv4 with NAT work, a router that uses another port for each destination needs the relay. And with
    the server on the Raspberry Pi, a host on Windows and a guest on Arch Linux. From the command line only, see docs/INTERNET.md
    - Found with it: a computer with several IPv4 addresses did not always answer from the one that was asked, as with IPv6 before. And joining a game closed the socket of the search,
      for which the routers were open
  - [x] The relay in the server, for those who do not get through: the same port, the server cannot read what it passes on, and it has limits for one guest and
    for all together. Tested with the two routers that do not get along, with two and with eight players
    - If the server stops during a race, the relayed guests are lost; the others do not notice
  - [x] The server as a service that starts by itself, without rights and without files of its own, and the name that follows the changing address of a connection at home
    (`tools/server`, docs/SERVER.md). The units are checked with systemd on the Raspberry Pi, the update of the name against a service made up for the test
  - [x] The name of the server in `settings.ini`, and "Internet" in the menu: the list of all games open there, without addresses, on the pages of "Network". Tested with keys of the menu only,
    host and guest in networks that reach each other only through the server
  - [ ] The page has five lines. With more public games it shows the first five that can be joined
  - [ ] If the server does not answer, the list is only empty. Retail has no text for that
  - [ ] The server on the Raspberry Pi, tried from a connection outside. It is installed since 2026-12-28; the name and the port in the router wait for the user
  - [ ] Players with IPv4 only: the server through a provider with IPv4, and the own address from a STUN server. Waits for the user
- [ ] Steam: see "Waiting for the user"
- More than 8 cars, players and computer drivers together. Only after everything else of multiplayer works; races with up to 8 stay as they are
  - [x] What stands in the way:
    - Starting places: every one of the 20 race tracks has exactly 8 (`Track N Pos 1` to `8` in the level data), in two rows, about 6 to 9 units from one pair to the next.
      Each battle arena has 8 as well, spread over the arena. More have to be calculated: on a track further back in the same two rows, on the ground there
    - Speed is no obstacle: on the Raspberry Pi 4 one step takes 0.36 ms with 2 cars and 1.0 ms with 8, so 0.1 to 0.15 ms for each car, of 33 ms that there are.
      With a picture of 640x480 for each step it is 16 to 17 ms, whether 2 or 8 cars. What the cars themselves cost there when all are in view is not measured
    - Lists of 8: the race data (cars, players), controllers and records of the game manager, laps and places (`cCheckPointSupervisor`), lap timers, battle, network
      players, start message and connections, points on the map, names in the results, the weapons that ask for each car, clothes of the computer drivers
    - Made for 8: the chances of the weapons by place, the number of weapons in store (80 at most), the words for the places 1 to 8 and 8 names of computer drivers.
      The list of the AI has room for 32
  - [x] One constant instead of the 8 in all of these lists (`include/MostRacers.h`), with the value 8. A copy with room for 16 calculates every race with up to 8 the
    same: all 20 tracks, battles, demo races, bonus game, time trial, two players on one screen. Found with it: the list of controllers has room for 12, one for each car and 4 more
    - The players of a network game are another number, `NET_MOST_PLAYERS`. So with 16 cars and 8 players the form of the messages can stay as it is
  - [x] Up to 16 cars with `/racers N`, for races against the computer. The 9th and further ones stand behind the 8 places of the track, 5 units from row to row like
    on the shortest original grid, at the height of the ground. All of them stand and drive off on all 20 tracks and the same race comes out twice. The people of the
    world drive them (in Xalax the drivers of the other worlds); the weapon chances of the 8 places are spread over all places. A battle stays at 8, its arena has no more places
    - World 0, track 2: about 1 car of 200 is pushed into the wall beside the grid after the start and does not get out for long; the rescue of the original
      can put it back facing the wrong way. Not seen in 192 drives with 8 cars
  - [x] The display, map and results with more than 8: places from 10 on have two of the original digits, "You came 14th" is made of the text for the 8th place in all
    nine languages (`src/hud/PlaceText.cpp`). Looked at in 640x480 and 1280x720. Two players on one screen race alone, so nothing changes there
  - [x] Over the network: up to 8 players and computer drivers up to 16 cars, `/racers 16` at the host. The results show all of them, with smaller lines from 11 on. Only
    the inputs of the players are sent, so 16 cars need as much as 8 (about 4.2 MB for 7 guests through the relay in 900 steps, with and without). 8 players and 8
    computers have the same states directly over IPv6 and all through the relay, host and guest for a whole race. The number of the protocol is 6 now
    - More than 8 players: not planned. It would need another form of the messages and of the list in the lobby
  - [ ] Where the player chooses it: to be asked first, retail has no place for it
