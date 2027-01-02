# Differences from the retail game

Everything in which this port behaves differently from the PC release of 2001. Every change that a player could notice, or that
could change a result, gets a line here in the same commit. Fixed bugs are described in [BUGS.md](BUGS.md); problems of the decomp
that the retail exe does not have are in [DECOMP_BUGS.md](DECOMP_BUGS.md).

"Affects the race" means: with the same input a race can turn out differently than in retail.

## Behaviour

| What | Retail | Port | Affects the race |
|---|---|---|---|
| CD check | Asked for the disc at the start, before races and on the way back; refused to run straight from the disc | Removed | no |
| Folder of movies and music | Read from the registry (`moviespath`) | The game's folder | no |
| Movies | Played with DirectShow; the picture always one behind; the window does not react meanwhile; Escape also counts while another program has the focus | Decoded by the port; the window can be moved and closed; Escape only with the focus, and a button of a controller (yes or Start) does the same. At the start of the game Enter and the space bar do too, and the LEGO movie can be skipped like the other two. None with `/renderer none`, `/demo` and `/nomovies` | no |
| Window without the focus | Draws nothing | Is drawn; full screen as in retail | no |
| Music and commentary files | Opened exclusively | Opened for shared reading | no |
| Clock | The CPU's cycle counter, measured against the system clock for a quarter of a second at the start | The system's clock | no |
| Detail of a new game | From the measured speed of the CPU, different from start to start (5 or 6 of 10 on a PC of today) | The highest | yes, as when set by hand: up to 2 it means 4 cars, up to 4 it means 6, and boulders depend on it |
| Second copy of the game | `/multi` lets it start beside a first one, but the copy with `/multi` keeps out later ones without it. If the first one has no window, the second ends without a word | A copy with `/multi` keeps nobody out. A message if the first one has no window | no |
| No window or no usable graphics card at the start | Ends without a word | Ends with a message that names the cause | no |
| Priority of the process | High during the measurement, then normal | As it was started | no |
| File that another program holds | Waits for ever until it is free | Gives up after two seconds, as if the file were missing | no |
| World file that ends too early or has no layer manager | Reads past the end of the data | Ends with a message | no |
| Folder for saved games | Documents, by a path in the system's code page | The same folder, by a path in UTF-8; the game's folder if the path is too long (the original wrote past the end of its buffer) | no |
| Folder of choice for saved games, settings, photos and the log of a crash | - | `--data FOLDER`, or the variable `RECOMPLAUNCHER_DATA` that RecompLauncher sets | no |
| Settings | Language in the registry; rendering options in the registry, read only when `/options` opened their dialog | `settings.ini` in the folder for saved games, created with the defaults if it is missing, read at every start; no dialog. What the registry holds is not taken over | no |
| Picture in a window | The window with its borders is as large as the screen mode, so the picture is smaller (620x437 of 640x480) | The picture has the full size | no |
| Window with a scaled desktop (125 % and so on) | Enlarged and blurred by Windows | Not enlarged | no |
| Keyboard | Only the keys that are down when it is read; a shorter press is lost | A press between two reads counts for one read. Media and power keys have no number | with such a short press, as if it had been longer |
| Controllers | Numbers and directions as the device reports them; only those present at the start; directional buttons (POV) ignored | Buttons in a fixed order (`src/platform/sdl/Input.cpp`), directional buttons work like the left stick, triggers are buttons, new ones work while the game runs, the first tenth of a stick counts as its middle. A gamepad drives without being chosen in the menu, beside the keyboard, the first one for the first player and the second one for the second. Its default layout is that of the PlayStation 2, plus the right trigger to accelerate and the left one to reverse; look back, there on the left trigger, is a press on the right stick. The buttons have names in the menu (A, RT) and in the hints. Back in the menus is button 2 instead of 5, also for a wheel or joystick, and turning a brick to the right 11 instead of 3. Without a known layout: the numbers of the device, as in retail | no, other input only |
| Mouse in the menus | Everything for it is there, but nothing switches it on | Works, also in the pause menu, after a race and for the message after saving. The pointer of the original shows when the mouse is moved, and goes when a key or a controller is used. It is where the hand is and not pushed on by the movement | no |
| Force feedback | Forces with a direction, for wheels and joysticks | The same for wheels and joysticks; spring and friction of a joystick with two axes work on each axis, not along the diagonal. A gamepad uses its two motors, without spring and friction | no |
| F10 (photo) | Also when another program has the focus | Only with the focus. With `/renderer pathtracing` a photo in the pause waits until the light is clean and has no menu and no display in it | no |
| Photos whose width is not a multiple of four | The rows are not filled up as a bitmap needs it, so they look slanted | Filled up | no |
| Memory freed while a movie plays | Given to the system, also what is part of the game's own block | Goes back where it came from. The game crashed when the graphics card was lost during a movie | no |
| Memory outside Windows | One block of the game's own | From the system for each request, because there a program's `operator new` also counts for the graphics driver | no |
| Sky | Coarse with 2 GB of memory or more | Always sharp | no |
| "Screen resolution" with OpenGL | The screen changes its mode; its 16 and 32-bit modes are offered, only some sizes and none of them wide. In a window it does nothing | The screen keeps its mode and the picture is enlarged to it. Offered are the sizes of the original from 640 x 480 on, on a wide screen also 720, 900, 1080, 1440 and 2160 lines in its shape, and the size of the screen itself, as far as they have room there, all with 32 bits. A window changes its size | no |
| Size of the picture at the start | 640 x 480 in 16 bits, later what was saved with a game | The size of the screen, or in a window three quarters of it. A size chosen in the menu in full screen is kept in `settings.ini`; one saved by the original does not count, and its file is not changed. Screens higher than 5:4 get 4:3 | no |
| Graphics at the start | The first slider after the speed of the processor, 8 of 10 and 3 of 5; it draws with 8, 8 and 3 until a game is loaded or the menu changed | The best: 10, 10 and no compression of textures, and it draws like that. So shadows have exact edges from the start. Changes in the menu are kept in `settings.ini` at once; what a saved game says about it does not count | no |
| Races on a screen wider than 4:3 | The view is as wide as with 4:3 and loses its top and bottom | It keeps its height and shows more at both sides. With 4:3 and narrower screens nothing changes | no |
| Display of the race on a screen wider than 4:3 | Stretched with the screen | Keeps its shape, at the left and right edge of the screen; results in the middle | no |
| Menus and loading screens on a screen wider than 4:3 | Stretched with the screen | Keep their shape, in the middle of the screen. At both sides of the menus the bricks of the background are drawn on in the same grid; beside a loading screen its edge goes on | no |
| Dust, smoke, sparks, snow and other particles with more than 30 pictures per second | They move only with each step of the game, 30 times a second | Their place and size lie between the last two steps, like those of the cars. With 30 pictures nothing changes |
| Pickups, thunder ball, tornado, rings of the shockwave and of explosions, gold brick, vortex with more than 30 pictures per second | They turn and grow only with each step | They are drawn as far turned and grown as fits the time between two steps |
| Wheels and wheelies with more than 30 pictures per second | How far the wheels are down and the car is up changes only with each step | They lie between the last two steps, like the car itself |
| Shell of the thunder ball, pieces of the ice spikes, slizer's trail with more than 30 pictures per second | They change only with each step; the trail ends ahead of the slizer | Size and place lie between the last two steps; the trail ends at the slizer |
| Sea, water sheets, streams and rain with more than 30 pictures per second | They move only with each step | They are drawn between the last two steps; the points of the water are written for each picture |
| Drivers and other figures with a skeleton with more than 30 pictures per second | Their pose changes only with each step | The bones lie between the last two steps; the skin is written for each picture |
| Waterfalls, shine of shields, crystals and portals with more than 30 pictures per second | Their picture moves only with each step | It lies between the last two steps; that of a waterfall is moved in the model before each picture |
| Ends of flame trails, skid marks, ice cracks and the corkscrew's furrow with more than 30 pictures per second | They move only with each step | They lie between the last two steps, like the car |
| Display, menus, texts, fades and drops on the screen with more than 30 pictures per second | They move, grow and fade only with each step | They are drawn between the last two steps, except the pointer of the mouse |
| Tornado hanging behind a car | Drawn behind the direction of the driver, which is up to 1.5 degrees off while the car turns | Behind the direction of the car; it differs by less than 0.1 units |
| Compressed textures | DirectX keeps some of them compressed, with a small loss | With OpenGL none are | no |
| Picture with OpenGL | - | Stands in where Vulkan does not start. It is sharper: with DirectX they are half a pixel off, so that each pixel is the mean of four. In full screen the screen keeps its mode, and the picture its shape, with black bars. The window can be made larger or smaller | no |
| Terrain with OpenGL | Drawn again for each of its up to four textures. Where two triangles are exactly as far away, a single pixel can be too bright | Drawn once, the shader adds up the textures; colours differ by 1 of 255 at most places | no |
| Error messages | Stay in front of all windows | Ordinary message box | no |
| Windows messages | One, then the next only if there is none; may delay the game | All waiting ones before each picture | no |
| Command line | The first 256 characters are searched | All of it | no |
| Folder of the game | The current folder | The same, or the one given with `--game`. If none of the game's three files is there: the folder of the program or of its AppImage | no |
| Sound | DirectSound | Own mixer, always 44100 Hz stereo; a new volume is reached within 6 ms instead of at once; when all sounds together are too loud, they get quieter for up to half a second. The quality "3D" is calculated after measurements of DirectSound on Windows 11 (within 0.15 dB); sound cards of that time with 3D sound of their own may have sounded different. | no |
| Music | After a pause it goes on up to a buffer further on, and it can repeat old parts when the computer is too busy | It goes on exactly where it was; a computer that is too busy gives a short silence | no |
| CD player and race commentary | There, but never started | Removed | no |
| Missing or damaged game data | Crash | A message says which file and in which folder | no |
| Crash | Message only | Also writes the call stack into `logs\crash.log` in the folder for saved games, or in that after `--data`; on Windows with all modules that are loaded | no |
| Log | A few messages in `DBUG` | `logs\game.log` in the same folder: the system, the graphics cards and their drivers, what the game does at the start, worlds, movies and what goes wrong. The run before is `game.old.log`. The folder of the user becomes `~` in it. With `/multi` it is `game.log` in the current folder | no |

- The game over the network: retail cannot reach it. What the port does in another way is said in each section of `docs/NETWORK.md`. Besides: the look-back key of a car
  that has finished does not turn the disc weapon around in a network race, because only the own computer knows that key.
  The main menu says "Singleplayer" and "Multiplayer", in the nine languages of the game, where retail says "1 Player" and "2 Player".
  "Multiplayer" opens the page Splitscreen / Internet / Network, which retail has but never opens; "Internet" is a text that retail does not use. It opens the same pages as "Network", but with the public games of the server in `settings.ini`.
  Without a server there, or with one that does not answer for 6 seconds, a box says so in the language of the game; retail has no such texts.
  The computer can drive cars in a network race if the host asks for it ("Race options" in the lobby, `/cars`, `/racers`); retail has the players only.
  The list of games has the line "Refresh", and it goes on when a player who had become the host comes back to it.
  In the lobby the host can choose another track ("Track"), and everybody another driver or car, or build one ("Garage"), on the pages of the original. In retail a new game has to be opened for that.
  What is built and chosen for games over the network is in a file of its own, `NetworkGarage` beside the saved game, and never gets into the saved game. It begins as a copy of the garage there.
  The page "Race options" is new, with the strength of the computer drivers (0.6, 1 or 1.4 times that of the world), the catch-up and the laps.
  The host closes the steps of the race and waits for nobody, and each player has a delay of its own that follows the network; retail waits for the slowest and always has 5 steps.
  A new game under "Internet" runs in a room of the server, which closes the steps instead of a player. If the one who chooses the races leaves there, the next player does; retail ends the game for all.
  If nothing comes from a player for a second, the computer drives the car until the player is back, within 20 seconds, and that player sees a message; in retail the race stands still for all.
  Escape, or the pause button of a controller, opens a menu during a network race: resume, the volumes, and leaving the race alone. Retail does nothing there and has no way out.
- "Port" in the game options, a line retail does not have, opens three pages for what the port adds: picture (renderer, quality, upscaling, FSR, HDR, motion blur, depth of field,
  ray traced reflections), screen (full screen, vertical sync, pictures per second) and game (restored content, smart bosses, everything open with several players, bricks per car, skip intro).
  They look and work like the pages of the original. What the renderer or the graphics card cannot do is grey, and a star says that a line counts from the next start
- `SkipIntro = 1` in `settings.ini`, "Skip intro" in the game options or `/skipintro`: the three movies at the start are not shown. Off by default, as in retail.
- `UnlockMultiplayer = 1` in `settings.ini` or `/unlockmultiplayer`: all worlds, tracks and cars can be chosen in games with several players. The saved games do not change.
  Two messages are new, for a host with another version or other game data; retail only says that it did not work.
  Boulders and objects of the track are there as at the highest detail, also when a player has set less.
- A car from the builder may have 36 bricks with its chassis, retail stops at 20 (`cCarBuilderManager::SetBricksLeftText` 0x00469fc0 and others). The car, the saved game and the network
  message have room for 36, and the Outpost Vehicle has as many. `CarBricks = 20` in `settings.ini` is as retail. More bricks do not make a car stronger, they
  only fall off in smaller steps. Such a car can be raced without the setting too
- `Restored = 1` in `settings.ini` or `/restored`: more cars, drivers, bricks and music from the files of the original, [RESTORED.md](RESTORED.md). Off by default
- The original's renderer with DirectX 8 is gone since 2026-12-31; it was in the 32-bit version for Windows up to 0.1.0-beta.8 (last in the commit cd24d54). That version draws with
  Vulkan or OpenGL now, like all others.
- Keys and controllers: retail stores the inputs of a step when the time of the step before has come. The port reads them again when the step begins (`cControlInterface::ReadAgain`), which
  saves up to a 30th of a second; in a network race before they are sent.
- `LessLag = 1` in `settings.ini` (standard; `/nopictureahead` switches it off, `/pictureahead` on in tests): retail shows objects on their way to the last step, a 30th of a second behind the
  calculation. The port shows them on their way to where they are expected after the next one (`PictureAhead.h`). After a crash an object may be seen up to one step too far. The race stays the same.
- Input lag: retail reads the keys, calculates, draws and then waits for the screen. The port waits first and reads the keys as late as the screen allows (`ScreenPace.h`); the race is
  calculated as before. From the keys to the screen at 60 Hz with vertical sync 67 ms before, 8 to 13 now (Vulkan and modern, Radeon RX 9060 XT), and with OpenGL
  23 instead of 33. Where drawing takes about as long as the screen gives, one picture waits, so that they come evenly.
- Input lag in network races: a thread takes the packets from the network when they come (`NetInbox.h`), so the time until the game looks for them does not count as time of the network;
  each player has a delay of its own, as short as its own network allows, and nobody waits for the connection of another one (`NetSteps.h`). Protocol 8: does not play with 0.1.0-beta.9 and older.
- `SmartBosses = 1` in `settings.ini` or `/smartbosses`: the bosses of Mars and the Arctic steer around obstacles and use the checkpoints
  ([BUGS.md](BUGS.md)). Off by default. It changes only the races against these two
- `/racers N` takes up to 16 cars in a race, retail has 8 at most. Without the option everything is as in retail. The 9th and further
  cars have calculated starting places, other people of the world as drivers and the weapon chances of the 8 places spread over all. A network race has up to 8 players and the computer drives the rest. Still 8 at most in a battle.
  The display shows places from 10 on with two of the original digits, and the results have words for them in all languages.

## Fixed bugs of the original

| What | Function | Affects the race |
|---|---|---|
| Typed names are replaced with "1UP" and "2UP" when a game is loaded or the language changes | `cSecondaryManager::SetNewLanguage` 0x0042a6b0 | no |
| Room for 16 active weapons and 1500 objects without a check | `WeaponIsActive` 0x00490170, `AddObjectToList` 0x004a3290 | only where retail overwrites memory |
| Oil slicks, the slizer's trail, the arrow in battles, the taxi's passenger on the map | see BUGS.md | no |
| No beeps in the Arctic's bonus game, stuttering shockwave, volume after a fanfare | see BUGS.md | no |
| Lap times missing in a league after the same track with fewer laps | `RegisterObject` | no |
| The cheat for all cars does not reach "Choose Car" in the adventure | `ActivateCheat` 0x00411eb0 | no |
| The car of the Rocket Racer is not unlocked by beating them | `cStoryManager::InformRaceResult` 0x00411b10 | no |
| Hangs when a music file cannot be opened | `cStreamingMusic::ReleasePlaybackBuffer` 0x004f1bc0 | no |
| Random orientation of a skeleton whose forward and up directions are the same | `cWalkerSkeleton::MoveWalkerSkeleton` 0x004525b0 | yes, in that case; retail's result depends on leftovers on the stack |
| Deleted memory is used when a race or the game ends | `cLegoCar::ShutDownObject` 0x004425a0, `cThrusterMobile::ShutDownObject` 0x004520d0, `cParticleManager::FreeParticle` 0x004bd590, `ShutDownEngine` 0x004f6360 | no |
| A name of a player with more than 9 letters is written past its end | `sPlayerName::sPlayerName` 0x0040af10, 0x0040af30 | no |
| `/highqualitysound` and `/lowqualitysound` do nothing | `cSecondaryManager::SetSoundQuality` 0x00427970 | no |
| No sharp shadows on mirrored tracks | `cPS2Renderer::RenderShadow` 0x004e00d0 | no |
| Input thread and main thread use the same data without a lock | `cControlInterface` 0x004b7f60 and others | no |
| Click at the start of every sound, its last 8 bytes missing | `ParseAiff` 0x00502d10 | no |
| Crash when a sound file is missing | `cPS2SoundInterface::UpdateEffects` 0x004af980, `GetSoundStatus` 0x004b0290 | no |
| Unset size in rays against flat collision trees | `ScAABBtreeRayIntersection.cpp` | yes, in that case; as above |
| All copies of the game share one lock for the input | `cPS2ControlInterface::LockControlInterface` 0x004b94c0 | no |
| Crash now and then when the car builder opens | `cScrollingMenu` 0x004609e0 | no |

## Calculations

The aim is the same result bit for bit; `tools/retailtest` and `tools/mathtest` check it, on systems
other than 32-bit Windows with the checksums in `tools/retailtest/reference.txt`. Known exceptions:

| What | Difference | Affects the race |
|---|---|---|
| 0 and -0, kinds of NaN | Not told apart by the tests | no case known |
| Very large and very small numbers | The FPU keeps a larger range between two steps than a float has. Seen in `Quaternion_CreateReorientationQuat` and `Matrix_CreateReorientationMatrix` (59 and 67 of 20000 extreme values, none of the ordinary ones) and once in 200000 in `Matrix_Invert` | no case known |
| `sin`, `cos`, `tan`, `atan`, `atan2`, `acos` | Own functions (`src/maths/PortableMaths.cpp`) instead of the FPU, with the same result on every system. The same as the FPU after rounding to float in 800000 calls of each (`tools/mathtest`); where the original goes on with the unrounded value (`RotAnglesToMatrix`, `RotVectorAroundAnAxis`), its end results are compared. `atan2(-0, x)` is -0 instead of 0, which no caller can notice | no case known |
| Triangle number of a contact | Not always set in either version, never read, left out of the test | no |

Not tested against retail: everything the tests do not name, among them AI, weapons, placing bricks (0x0043eb90) and building
the terrain's grids (0x004c95b0).

## Added

Command line: `/renderer NAME` (`vulkan`, `opengl`, `modern`, which is being built, see docs/renderers/RASTER.md, and takes Vulkan where the graphics card cannot do it, `pathtracing`, which has only begun, see docs/renderers/PATHTRACING.md, and takes `modern` there, `metal`, only on macOS, `metalmodern`, the same for the look of `modern` with the levels low and middle, which is "Modern" in the menu there, see docs/renderers/METAL.md, or `none`, which draws nothing and opens no window; without it Vulkan, on macOS Metal, and OpenGL if that does not start), `/opengles` (OpenGL ES 3 even if there is OpenGL 3.3), `/checkopengl` (prints the version of OpenGL and the errors it reports), `/quality NAME` (`low`, `middle`, `high` or `highest`: how much the picture of `modern` may cost; without it what a test of a quarter of a second at the first start finds out, highest only on graphics cards that can follow rays; it is kept as `TestedQuality` in `settings.ini` for this card and size of the picture, `/speedtest` repeats it, and tests such as `/fast` take highest, high or low by the kind of card; single options come first), `/upscale NAME` (`quality`, `balanced` or `performance`: `modern` draws the world with 1/1.5, 1/1.7 or half of the pixels each way and enlarges it; displays and menus stay sharp), `/fsr` (`modern` takes AMD's FSR 3.1 for smooth edges, and for enlarging if there is `/upscale`; it flickers less and takes longer), `/noreflections` (`modern` lets nothing mirror its surroundings but what did in 2001), `/nowater` (`modern` shows sea, lakes and rivers as in 2001, without waves, reflections and foam), `/nolava` (in `modern` lava does not light what is around it; `/lava`: it does so on a graphics chip in the processor, too), `/noice` (in `modern` ice mirrors nothing, and ice and snow let no light in), `/hdr` (in `modern`: lights brighter than white where the system offers a window for HDR10; photos and `/pictures` stay as without it), `/hdrwhite` and `/hdrpeak CANDELA` (instead of what the system says about the screen), `/hdrfile FILE` (at each of `/pictures`, instead of it: the picture for the window as it is, four half floats for each pixel), `/probes` (in `modern`: the light from everywhere is found with rays instead of the values of 2001, as with `/quality highest`; `/noprobes` turns it off), `/puddles PERCENT` (in `modern`: how far puddles have grown, else they do that during the first two and a half minutes of a race), `/norain` (in `modern` the ground stays dry in the rain, and the drops are as faint as light is), `/flatparticles` (in `modern` smoke, snow and spray get no light and end hard where they meet something, and the marks of tyres do not shine), `/nobeams` (in `modern` neither the sun nor lamps shine through the haze), `/nobloom` (in `modern` bright things do not glow around themselves; `/bloom` turns that on for graphics chips in the processor), `/rayreflections` (in `modern` rays find what is mirrored but not in the picture, for cards that can), `/motionblur` and `/depthoffield` (in `modern` what moves is smeared, and what is far away is soft), `/nobumps` (ground, rock, snow and igloos without the bumps that they have with OpenGL, Vulkan and `modern`), `/viascene` (Vulkan draws each picture from a list of everything in it when the picture is complete, to test that list; it looks the same), `/scenebefore` (the same, but everything stands where it was in the picture before), `/scenewhole` (the list also has what is not in sight; it looks the same), `/scenebehind` (shows the world behind the camera, from that list), `/scene FILE` (writes how much is in the list, where the cameras are, all lights, all materials and which models have light in their vertices, for each of `/pictures`), `/nosunshadows` (the modern renderer without the shadows of the sun, with those of the game instead), `/noskylight` and `/noocclusion` (corners are as bright as the rest, with `modern`), `/occlusion` (they are darker also on a graphics chip in the processor, where that costs a lot), `/nobounces` (things throw no light onto what is next to them, with `modern`), `/rays` (makes the structures to follow rays with, for the path tracer that is being built, with `modern`), `/reference N` (the path tracer follows N paths of light for each pixel, however long that takes, and goes on adding while nothing moves; with `/pictures` only for those), `/answer N` (tests for `/reference`: small scenes whose light is known, see `tools/answers.py`), `/light FILE` (writes the light of a saved picture of `/reference` as floats, PFM), `/furnace` (a test for `/reference`: all is white in even light, so nothing may be seen), `/surfaces N` (what things are made of instead of how they are lit: 1 texture, 2 facing, 3 object, 4 texture with everything that is clear; with `modern` and `pathtracing`), `/checkrays` (follows the rays of the camera and prints how many meet what was drawn there, with `modern`), `/noantialias` (edges stay jagged, with `modern`), `/antialias` (they get smooth also on a graphics chip in the processor, where that costs a lot), `/nohaze` (no light of the sky's own colours and no haze, with `modern`), `/nolampshadows` (lamps throw none), `/testlamp` (a lamp hangs above the camera), `/nodepthfirst` (it draws nothing as depth first; only the speed differs), `/testgraph` (the modern renderer shows one colour that has gone through five more images, to test how they share memory), `/exposure N` (the modern renderer always takes N percent of the light instead of measuring how bright the picture is), `/losecard N` (with Vulkan: each Nth time that commands are sent, the graphics card counts as lost, for tests), `/halfpixel` (OpenGL draws half a pixel off like DirectX, to compare pictures), `/background` (the window opens behind the others and does not take the focus), `/demo N` (starts demo race N at once), `/multi` (allows a second copy), `/address NAME` (network games are looked for only at this computer, a name, an IPv4 or an IPv6 address, with or without `:PORT`), `/server NAME` (the server that introduces players over the internet to each other, docs/INTERNET.md; written like an address), `/code CODE` (looks only for the game with this code), `/codefile FILE` (a host writes the code of its game into it), `/nomovies` (skips the movies), `/moviepicture N` (saves picture N of each movie as `movie_1.bmp` and so on), `/seed N` (the same random numbers
on every track, for the race and the decoration; changes the race on purpose), `/graphicsdetail N` (the detail of the graphics, 1 to 10, without changing what is saved), `/effectsdetail N` (the same for the second slider: clouds, sun, and with both above 9 and 8 shadows with exact edges), `/between N` (N pictures for each physics step, evenly spread between it and the one before, without waiting), `/framerate N` (at most N pictures per second, instead of `FrameRate` in `settings.ini`), `/crash` (crashes after the first picture, to test the log), `/fast N` (N physics steps for each picture without waiting
for the clock, and with OpenGL not for the screen either, for tests), `/statehash FILE` (writes a hash of the state for each
physics step), `/pictures 300,600` (saves the picture after so many steps as
`picture_N.bmp`), `/shown 5,80` (saves the 5th and 80th picture since the start, also of menus, as `shown_N.bmp`), `/texturesums FILE` (with `/pictures`: a checksum of each texture that is loaded then), `/keydelay` (the log gets the time from the keys to the screen, with Vulkan), `/ahead N` (so many pictures may wait for the screen, 9 as it was before), `/evenness FILE` (the time of each picture of a race at real speed, and which pipelines were made meanwhile; unknown ones are printed for `tools/modernlooks.py`), `/times FILE` (writes down where the time goes, docs/SPEED.md), `/steps N` (with `/statehash` or `/times`: ends after N steps of a race), `/detail N` (also lists every body for the first N steps), `/drive N` (with `/demo N`: a game with
a human driver instead of the demo; 0 or nothing a single race, 3 a battle, 4 a bonus game, 5 a time trial, 6 a race of the adventure, with `/track 5` that against the boss), `/story` (with `/drive`: with golden bricks and upgrades), `/split N` (with `/drive`: two players, 1 one above the other, 2 side by side), `/keys FILE` (sends the key presses in FILE at given steps of the race, for tests; the controls are
then read once for each step and not by the clock), `/menukeys FILE` (the same for the menus and the car builder, counted from the first step of the menu; both also take `STEP mouse X Y`, `STEP press 0` and `STEP release 0`), `/pausekeys FILE` (the same for the pause menu and the menu after a race, counted in pictures of these menus), `/soundfile FILE` (writes the sound of the races into a WAVE file instead
of playing it, one step of sound for each step of the race, whatever the clock says).
