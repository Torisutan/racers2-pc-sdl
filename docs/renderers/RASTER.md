# The modern renderer

`/renderer modern`: rasterisation as far as it goes, with rays as help where the card has them. Read [LOOP.md](LOOP.md) first.

## Goal

LEGO Racers 2 as one remembers it, not as it was: real plastic, sun with soft shadows, bounced light, sky, water, haze, no jagged edges. 60 pictures per second at 1920 x 1080 on
the best level of a mid-range card (Radeon RX 9060 XT: 120), and on a small one (Intel UHD) with a low level.

## What the game gives

- `cRenderer` is called object after object, like Direct3D 7: set lights, matrix, blending, then `ProcessAndRenderGeometry(cRenderGroup &)`. `cShaderRenderer` turns that into
  `sDrawState`, `sModelDraw` and `sModelValues`. Roughly 500 calls for a picture, few triangles.
- **Only what is in sight is drawn**, terrain too (`sTerrainPicture`). Shadows, reflections and bounced light need the rest as well.
- Lights are chosen for each object (8 at most, `SetupLights`); there are up to 32 at a time (`cBasicRenderer::MAX_LIGHTS`). All work is done for each vertex, colours are not linear.
- Caves, tunnels and the forest have light painted into the colours of their vertices (`sModelMaterial::glow.w`), and the lights of the game come on top. `numLights == -1`: the colour is final
  (blob shadows, skid marks, water).
- A material has glow, ambient, diffuse, specular with a power, and textures of ten kinds (`eMapType`): no roughness, no metal, no normals.
- The physics has 30 steps a second, pictures come in between with `gSubFrame` (`include/SubFrame.h`). That is where speeds of points on the picture can come from.
- `VulkanDevice`, `VulkanMemory`, `VulkanScreen`, `VulkanPipelines` exist, shared by both. `/losecard`, `/checkvulkan`, `/pictures`, `/shown` and `/times` have to work here too.

## Decided

| | Why |
|---|---|
| Its own class beside `cVulkanRenderer`, both below `cShaderRenderer`; device, memory and screen are shared | The old picture stays as it is |
| At least Vulkan 1.3: dynamic rendering, synchronization2, descriptor indexing, timeline semaphores | Much less code; Intel UHD of 2019 has it. The Raspberry Pi keeps `/renderer vulkan` |
| Forward shading after a pass for depth, normals, roughness and movement; each thing has a list of the lamps that reach it (no clusters: no track has more than five lamps) | Much is transparent here; few triangles, so a visibility buffer would gain nothing |
| Shaders stay GLSL, compiled by `tools/shaders.py` | It is there and works. Slang (Apache 2) only if it saves a lot |
| Our own upscaling with `/upscale`, FSR 3.1 from FidelityFX 1.1.4 only with `/fsr` | FSR flickers less, but costs more than the fewer pixels save as long as the world is this cheap (D1b). It is MIT, with source and Vulkan. FSR 4 (SDK 2.4) has Vulkan, but only as signed DLLs for Windows |
| Descriptor heap not yet | An EXT still meant to change; look again before step F |
| Own tone curve: nothing changes up to 0.8, above that the shape of Khronos PBR Neutral | Compared with AgX on LEGO colours: brick red C91A09 stays that, AgX makes C34734 of it |
| Everything in linear light, 16 bit floats, exposure and tone mapping at the end; menus and overlays after that | Else no light can be right |

## Steps

**D. Bells and whistles**
- [ ] D3d Depth inside the ice, wanted by the owner: cracks and bubbles below the surface that shift with the view (parallax), bluer further down. Patterns made by our own code, no game data. `/noice` turns it off too
- [ ] D6 Particles that are soft where they touch things and take light; skid marks as decals with a sheen
- [ ] D7 Rain and snow: wet ground, puddles, drops on the lens as in the original
- [ ] D8 HDR screens (HDR10, scRGB)

**E. Bounced light and speed**
- [ ] E1 Light probes in the world, updated by ray queries. Compare a plain grid (DDGI) with split radiance cascades, against the reference picture
- [ ] E2 The same without ray hardware: fewer probes, traced on the processor or baked at loading
- [ ] E3 Levels low, middle, high, highest from measurements (is `/fsr` worth its time by then?); the first start picks one by a short test
- [ ] E4 Steady pictures: pipelines made in advance, no picture over twice the average in ten races, small delay from key to picture

**F. Newest, only if measurements say so**
- [ ] F1 Culling on the card, mesh shaders, device generated commands: only if the processor or triangles are the limit
- [ ] F2 Descriptor heap once it is KHR
- [ ] F3 Sharper textures made by our own rules (bricks, studs, ground), as a separate pack that needs no game data

## How good it is

`tools/places.py`: error against the path traced reference at twenty places (0 = the same, 1 = black against white) and how much more light there is. `tools/picturediff.py` with two pictures of a standing camera gives the flicker.

| Error, light | Sandy Bay | Arctic | Dino Island | Mars | Xalax | All |
|---|---|---|---|---|---|---|
| `modern`, all of C and D2a | 0.306, -12 % | 0.340, +17 % | 0.489, +90 % | 0.344, +35 % | 0.455, +53 % | 0.387 |
| before D2a | 0.311, -12 % | 0.357, +20 % | 0.481, +80 % | 0.343, +34 % | 0.461, +52 % | 0.391 |
| `vulkan`, the look of 2001 | 0.245, +3 % | 0.476, +53 % | 0.512, +96 % | 0.413, +61 % | 0.488, +76 % | 0.427 |

Without the light of the sky, occlusion and near bounced light `modern` has 0.383: what is wrong is mostly too much light from everywhere, which the reference does not have (it leaves out painted light, PATHTRACING C0). E1 has to
bring this down.

| World | ms, RX 9060 XT, 1920 x 1080 | ms, Intel UHD, low, 1280 x 720 |
|---|---|---|
| Sky and haze (C5), old and new in turn, only the pass World | C1 to C5 together, the whole picture while driving with eight cars: Sandy Bay 0.7, Arctic 0.7, Dino Island 0.8, Mars 0.6, Xalax 1.2 (World 0.4 to 0.9, Shadows 0.1 to 0.3) | Sandy Bay 14.5, before 13.9; Arctic 9.5, before 9.2. GeForce MX130, 1920 x 1080: 11.0, before 10.5 |
| All of C, the whole picture while driving with eight cars | Sandy Bay 1.2, Xalax 1.8, before the hills threw shadows (World 0.5 to 1.0, Shadows 0.1 to 0.3, Steady 0.2, Occlusion 0.1) | without C6 to C8 as before. GeForce MX130, 1280 x 720: Sandy Bay 10.1, Xalax 15.8 |
| Hills throw shadows, the pass Sun shadows | 0.1 to 0.3 before; full detail 0.3 to 0.5 | 1280 x 720, driving: Sandy Bay 1.7, before 0.9; Mars 1.2, before 0.5. GeForce MX130: 2.4, before 1.2; 2.1, before 1.0 |

## Known

- **A number that goes from a vertex shader to a pixel shader may be wrong.** With 35 races at once on an RX 9060 XT (Mesa 26.3.3) one in about 250 lost the card: `object.frag` took 0.67, a colour, for the number of an object. Mesa waits for such values on the kind of card before it (`has_attr_ring_wait_bug`), not on this one. So every number that picks something from a table is limited there (`lastObject`, `lastMaterial`). New shaders have to do the same
- `cBasicRenderer::BeforeOpen` keeps the vertices of a scene as they were: the game changes some between two draws of one picture, and water and animated materials open them
  "for reading" and write all the same.
- The game deletes textures and vertices while a picture is begun, but only when nothing except its clearing is written down; that is drawn early then (`m_earlyScenes`).
- Pictures of Vulkan are the same in each run of the same program; those of OpenGL differ now and then right after loading.
- The game asks for the sky's surroundings (`CopyDefaultSkyBox`) before it draws; reflections of old materials come from there.
- Split screen has two cameras: everything that remembers the picture before exists once for each camera.
- XeGTAO (MIT) is archived since 2024; good to read, nobody repairs it.
- On Windows `new` takes from the one block of 50 MB the original has for the whole game; a whole scene filled it and 32-bit Windows crashed. What a renderer collects is a
  `cSystemVector` (`include/SystemVector.h`).

## Sources

Read on 2026-12-28 unless noted. "Look" = found, not read yet.

- [Vulkan Roadmap 2026 and descriptor heap](https://www.khronos.org/blog/vulkan-introduces-roadmap-2026-and-new-descriptor-heap-extension): heap is to replace descriptor sets and become KHR later
- [AMD FSR SDK 2.4](https://gpuopen.com/amd-fsr-sdk/): signed DLLs, Vulkan for upscaling and frame generation, ray regeneration only with DirectX 12
- [FidelityFX SDK 1.1.4](https://github.com/GPUOpen-LibrariesAndSDKs/FidelityFX-SDK/tree/v1.1.4): MIT licence read
- [Visibility bitmasks](https://arxiv.org/abs/2301.11376): 0.02 ms more than GTAO, no dark halos behind thin things
- [XeGTAO](https://github.com/GameTechDev/XeGTAO): MIT, 0.56 ms at 1920 x 1080 on an RTX 2060
- [Split radiance cascades](https://arxiv.org/abs/2607.20384) (October 2026): probes in a sparse hash table; only the summary read, no times in it
- [Khronos PBR Neutral](https://github.com/KhronosGroup/ToneMapping/tree/main/PBR_Neutral) (2026-12-29): the text is CC BY 4.0, its sample code names no licence, so ours is written from the formula, without the 0.04 it takes away
- Look: [Advances in Real-Time Rendering 2026](https://advances.realtimerendering.com/s2026/index.html), [Slang](https://github.com/shader-slang/slang)

## Done

- A1 `cScene` (`include/Scene.h`): `cShaderRenderer` writes a picture down, `FinishScene` draws it. `/viascene` does so with Vulkan, the same to the byte (PR 127)
- A2 `cScene::Connect` finds each model again in the picture before: `number`, `worldBefore`, `pointsBefore`, and `before` of its camera. `/scenebefore` draws everything where it was, to test that. What just came into sight has no place before, unless the scene is a whole one
- A3 `/scenewhole`: layer `SCENE_UNSEEN` has every object no camera sees (hidden, behind, too far), each once; `m_wholeStrips`, `m_wholeIndices` the terrain, made once a level. About 0.3 ms for 800 models. `/scenebehind` shows it. Known: drawing something must not call `PreRenderFunc` or `cMaterial::Animate` a second time, both change what comes later; so an unseen driver stands as last seen
- A4, A5 `cScene::m_allLights`, `m_sun` (the brightest directional one), `m_ambient`; `/scene FILE` writes a summary for each of `/pictures`, the same with every compiler. Known: each world has 2 or 3 directional lights and up to 5 others; diffuse goes up to 300 and can be negative (Arctic: a light that darkens), headlights that are off are black. The sun of the lights and the one in the sky are set apart, compare them in C3
- B1 `src/render/ModernRenderer.cpp` (`cModernRenderer`) on `cVulkanDevice::Start(VULKAN_MODERN)`: `s_needs` in `VulkanDevice.cpp` is what a card must have, `m_abilities` what it may have (rays, mesh shaders, 16 bit floats, times; `/checkvulkan` prints it, to use one it still has to be switched on in `StartDevice`). `m_scene` is always a whole one there. Else `vulkan` stands in, but not with `/checkvulkan`: a check must not go well because something else ran.
- B2 `cVulkanGraph` (`include/VulkanGraph.h`): passes and images are named once for each size of the picture (`cModernRenderer::MakePicture`), waits and shared memory come from that. `/times` has a table "On the graphics card" with each pass. `/testgraph` sends a colour through five more images (17.5 MB in 6.2 MB). A new pass: test it with `VK_LAYER_VALIDATE_SYNC=1`, that is what finds a missing wait
- B3a `cVulkanTextures` (`include/VulkanTextures.h`): all textures in one set, `GetPlace` says where; shaders see linear light. The game deletes and loads textures while a picture is drawn, so a place is only used again when that picture is done. Test: `/texturesums` the same as with `vulkan`
- B3b `cVulkanObjects` (`include/VulkanObjects.h`): `DrawWholeScene` turns a scene into tables for cameras, objects, materials (`shaders/scene.glsl` has the same layout) and few indirect commands, sorted by what needs another one (`sDraw::way`). Vertices are fetched by the shader through their address, strips and fans are lists. `/checkvulkan` with `/pictures` prints how many. Shaders of this renderer: list `MODERN` in `tools/shaders.py`.
- B4 Everything is drawn: passes "World" (linear light, 16 bit floats), "Finish" (`finish.frag`, a `cVulkanScreenPass`), "Overlays" (over the finished picture with the colours of the original, `onScreen`). Only opaque things that follow each other are sorted, the rest keeps the order of the game; shadows are still counted volumes until C3. Known: alpha mixes brighter in linear light, so dark things need more of it (`darkens`); the shine of old materials belongs on the visible colour; glowing things add up more softly than in 2001, bloom (D5) has to make up for it. The brightness is within 5 percent of `vulkan` in worlds, menus, movies, bonus game and battle, and up to 8 percent darker where much glows, as in the arena of Xalax
- B5 Exposure (`exposure.comp`, a `cVulkanComputePass`): each view of a world is measured at 48 x 48 places and the eye takes half a second, at a new level none. Curve and dithering in `finish.frag`. Menus, movies and displays are left as they are: `FindViews` takes only cameras that show ground or sky. `/exposure 100` holds it still, for comparisons; `/checkvulkan` prints it
- C1 Materials: `light.glsl` lights each pixel (GGX, plastic with 0.045), what comes from everywhere stays with the vertices. Each light is as strong in linear light as the difference it made for the screen in 2001. `cMaterialRules`: roughness from the old shine, exceptions by the names of textures (`s_ownRules`, then the player's `materials.ini` beside `settings.ini`). Exposure may darken as far as the brightest part stays white. Known: the lights of the game are together far brighter than white, models are cut off there or red turns pink, the ground only after its weights; metal mirrors nothing yet, that needs C5. A shader must never copy a whole structure from a buffer (`const sObject object = ...`): that alone cost the Intel chip 7 ms. What shines has a shader of its own (`sLook::shines`), all else gets its light at the vertices. A rule by name also hits what only has the word in it: the rock of the volcano on Xalax is called SCRUB_LAVA and glowed in turquoise. After a new rule look at the names of all worlds (`/texturesums FILE /pictures 20`)
- C2 Painted light: `sCardMaterial::sun` says how much of the light from directions counts. Painted models (`/scene FILE` lists them) get it as far as the paint is bright (`GetOpen` in `light.glsl`), never less than `BOUNCED`, else one drives in the dark; the paint itself is light from everywhere. Where the paint is all the light (tunnel of Sandy Bay, diffuse 0) the sun is in it and only lamps come on top. For C3: caves have a ceiling, so real shadows may take the place of `GetOpen`, not come on top of it; for C5: the paint also says how much sky gets there
- C3 Sun: `cSunShadows` (`include/SunShadows.h`, tested in gametest) puts 4 tiles for each camera into one image (4096 pixels, 2048 on a chip in the processor); radii 9, 28, 90, 300. `cVulkanObjects::AddCaster` takes what reaches a tile, seen or not, and the whole terrain in parts of 600 indices, for the two wide tiles in its third level of detail. Until step PATHTRACING A1 the terrain was lost as its points came after its triangles, so hills threw no shadow. Far ground is drawn with fewer points than what throws its shadow, so `object.frag` looks it up a little above. `shadow.glsl`: five looks for what stands in the way, then nine for an edge that widens with the distance; small chips four at a fixed width (`soft`). `GetLight` keeps the sun apart (`sLit::sun`). `SKY`: half of the light from everywhere of 2001 belongs to the sun as well, `DARKEST`: a shadow is at least that much darker, as Dino Island has two suns brighter than white each. The shadows of the game (layer `SCENE_SHADOWS`, pictures in a folder SHADOW) are left out then. Solid things that follow each other are drawn as depth first: 3 to 4 ms less on the Intel chip. `/nosunshadows` and `/nodepthfirst` for comparisons. Known: glass throws no shadow; what fades out far away still does; a car deep in a cave gets its shade only from the walls
- C4 Lamps: counted on every track (`/scene FILE`): at most five, and races only meet the green light at the start, the rest hang in caves and beside the track. The original gives a thing at most four lights, suns among them, and the ground the nearest to the camera, so lamps went on and off there. Now `cVulkanObjects::FindLights` gives each thing all lamps that reach it. The strongest where the camera looks (`cSunShadows::AddLamp`, tested in gametest) throws shadows, one for each camera, in a row below the tiles of the sun. The shadow of the sun does not darken the light of a lamp. Tests: `/testlamp`, `/nolampshadows`. Known: code in a shader that never runs still cost the Intel chip 7 ms, so what is rare gets its own variant (`sLook::byLamp`); `sColour` starts with random numbers, also after `= {}`
- C5 Sky: `cSkyLight` (`include/SkyLight.h`, tested in gametest) looks at the pictures of the level's own sky in 8 x 8 and works out how much light comes from which side (four numbers for each colour, on average as bright as before, so a world keeps its look), and the colour at the horizon, which the haze takes. Only when the sky changes, and only for the textures of a sky box: Xalax and Mars have large moving things in the layer of the sky, which cost 0.3 s for each picture. No probes: one sky is the same everywhere, near bounced light is C8 and E1. `GetSky` in `light.glsl`, not under a roof (`GetOpen`). Haze is worked out for each vertex (`GetHaze` in `object.vert`): for each pixel it cost Intel 2 to 3 ms. `/noskylight` (also without haze), `/nohaze`
- C6 Occlusion: passes "Solid" (`cVulkanObjects::DrawSolid`, the depth of what is solid, half the size), "Occlusion" (`occlusion.frag`, visibility bitmask, 2 planes with 8 looks), "Smooth" (`smooth.frag`, 4 x 4). `sScreenRays` (tested in gametest) leads from the picture back into the world. Only the light from everywhere gets less (`GetFree`, `GetBounced` in `object.frag`), never sun or lamps. What is not solid, like smoke, is not in the depth and stays bright. 1920 x 1080 on an RX 9060 XT 0.15 ms; 1280 x 720 on a GeForce MX130 1 to 2 ms, on the Intel chip about 3 ms of 17, so chips in the processor only have it with `/occlusion` (`HasOcclusion`), else the shaders are made without it. Known: things are thick away from the eye, and that may lead under the surface itself to its other side: without `end` in `Place`, flat walls seen at a slant were black
- C7 Smooth edges over time: every picture is moved by a part of a pixel (`sWorldViews::jitters`); pass "Moved" (`moved.vert`) writes where things that move themselves were, all else follows from depth and camera (`sScreenMovement`, tested in gametest); pass "Steady" (`steady.frag`) mixes with the picture before, two lasting images change places (`cVulkanGraph::WillSwap`, `Swap`: both need the uses of both, else pictures turn black on AMD). The alpha of that image keeps how near a place was: what has just come out from behind a car starts anew, else a trail follows the driver. The movement of a nearer neighbour only counts at a real edge in the depth, else the ground creeps. 0.13 ms on an RX 9060 XT (1920 x 1080), 2.1 to 2.4 on a GeForce MX130 (1280 x 720), 6 to 10 on an Intel UHD, where it only comes with `/antialias`; `/noantialias` leaves it out. Measured at edges against a picture drawn 4 x 4 as large: with the camera nearly still the error is a quarter smaller, but a little more flickers; while driving only 5 % less error and 14 % less flicker, where drawing 2 x 2 as large gives 61 % and 59 %. So D1 is worth it. For such comparisons: `/fast 1`, else the picture before is half a second old, and average light, not the numbers of colours
- C8 Near bounced light: what hides a direction in `occlusion.frag` throws the light it had in the last picture (`m_last`, found with `sMovement::toBefore`), only for bits nothing nearer has taken. The images of occlusion then have four numbers: how free, and the light; `GetFree` in `object.frag` gives both, and `GetBounced`, the guess of C6, is only for cards without it. Needs C6 and C7 (`HasBounces`, `/nobounces`). RX 9060 XT 0.03 ms, GeForce MX130 0.2 to 0.3. It shows close by: under a roof, in wheel arches. A wall that faces the camera gets nearly nothing, as the ground before it is not in the picture; reaching further (16 units, 80 pixels) cost more and looked the same, so that is for the probes of E1. The short rays for contact were left out: shadows meet the wheels already. To look at the gathered light alone give it a fixed source, else what is shown is the source of the next picture and turns black
- D1a Fewer pixels: `/upscale quality`, `balanced`, `performance` (1/1.5, 1/1.7, 1/2 each way, as in FSR; `GetWantedPart`). The images stay as large as the screen and the world is drawn into their corner (`GetDrawnArea`), only in pictures that show one: menus and the car builder keep every pixel, and nothing is made anew.
  Pass "Enlarge" (`enlarge.frag`) after "Steady"; textures are as much finer as pixels are missing, and there are 8 places in each pixel of the screen (`FindPixelPlace`). What lies over a world never needed its depth. RX 9060 XT, 1920 x 1080, all passes: Sandy Bay 1.20 ms, quality 0.86, performance 0.71; Xalax 1.78, 1.21, 0.95.
  1280 x 720, Sandy Bay: Intel UHD 16.6 ms, quality 12.9, performance 11.2 (it enlarges with one lookup: the curve cost 1.7 ms, that 0.75); GeForce MX130 about 11, 7.7, 6.3
- D1b FSR 3.1: `/fsr`, also with `/upscale`, takes the place of "Steady" and "Enlarge". `cFsr` (`include/Fsr.h`) has the images, sets and order, `fsr.comp` is a wrapper around AMD's files, which are unchanged: it reads light, depth and movement straight from our images, so split screen and the
  movement of the camera need no pass of their own. Near light (C8) takes the light of the picture before as it is then. Known: AMD's header says rgba8 for an image that has 16 bit floats (`lumaHistory`); the first brightness has to count at once (`INFO`); a chip with fewer than 21 writable images for a shader (Intel UHD: 16) cannot.
  Against pictures 4 x 4 as large, 960 x 540, five worlds, driving with `/fast 1`. Error (FLIP) and flicker (wrong change from picture to picture, of 255): every pixel, "Steady" 0.040, 1.69; FSR 0.042, 1.75. Quality 0.050, 2.52; FSR 0.050, 2.29. Performance 0.063, 3.15; FSR 0.059, 2.70, and visibly sharper.
  All passes, Sandy Bay: RX 9060 XT, 1920 x 1080: every pixel 1.20 ms; quality 0.87, FSR 1.52; performance 0.72, FSR 1.32. GeForce MX130, 1280 x 720: 12.0; FSR quality 16.9; performance 6.9, FSR 10.9 (once each). AMD's faster curve for looking back saves 0.1 ms on the RX and loses the lead in error. Half floats were not tried
- D2a Reflections on the screen: `reflect.glsl` in `object.frag`, for all that shone in 2001 or had its surroundings painted on it (`FindPolish`, as for the path tracer; those second drawings are left out). The ray goes over the depth of "Solid" and takes the light of the last picture, wider the rougher the thing; where that shows nothing, the
  sky cube of the level, which the game keeps for its own old reflections (`FindSkyCube`). `/noreflections`; not on chips in the processor. Error at the twenty places 0.391 before, 0.387 now; flicker 1.69 before, 1.72 now. Known: normals have to be turned to who looks, many models have one side only and mirrored all the sky from behind;
  the same distances for each pixel make rings; signs for the player mirror nothing; World and all passes: RX 9060 XT, 1920 x 1080: Sandy Bay 1.20 to 1.26 ms, Arctic 1.35 to 1.47, Xalax 1.81 to 2.13. GeForce MX130, 1280 x 720: Sandy Bay 10.6 to 11.8, Xalax 19.0 to 22.1, and twice as much more before rays were left out where little is mirrored
- D3a Water: `water.glsl` in `object.frag`. The game says which vertices are water (`cVertexBuffer::SetWater`: sea, lakes, rivers; not by the name of the texture, lakes have that of their ground); lava has a glow and is left out. Five sizes of moving hills give the waves, those smaller than a pixel only make it rougher.
  It mirrors like D2a. Seen from the side it mirrors less than flat water would (`WATER_TILT`), else far water is only a grey horizon. The depth of "Solid" says how much water one looks through: clear and foaming where it is shallow. Where the sea of 2001 ends in the painted one it still fades out. Time is that of the game's steps.
  `/nowater`; needs what D2a needs. GeForce MX130, 1280 x 720, World: nothing but sea 6.4 to 8.0 ms, at a lake 13.9 to 14.5; Intel UHD, where it is off: 9.3 to 9.7 and 20.2 to 22.2. Not there: light that bends, the path tracer (C5)
- D3b Lava: `cModernRenderer::FindLava` puts lamps in its place, up to 3 x 3 for a pool and one for two parts of a river, and adds them to `cScene::m_allLights` (`AddOwnLamps`), so they reach everything and may throw the shadows of the lamp. `SetWater` tells the renderer once where a surface is and its texture; the rule for that
  (`glow`) tells lava from water. So the light stays when nobody looks at the lava. The path tracer gets none of these lamps. Things now take 64 lamps in place of 32, Xalax has most of them itself. Signs for the player get none of it. Energy on Mars is painted on models and has no lamps. `/nolava`; on chips in the processor only with `/lava`.
  Intel UHD, 1280 x 720, all passes, beside lava: Dino Island 13.6 to 15.7 ms, Mars 18.6 to 22.0, Xalax 27.3 to 30.9. GeForce and RX 9060 XT not measured: the one was stuck at a sixth of its speed, the other is away
- D3c Ice: `clear` in `cMaterialRules` = so much light goes in and comes out elsewhere (`GetThrough` in `light.glsl`, for each vertex, blue, also in shadows). A rule with a \ in it is compared with the folder, as the ground's textures are only called TEXTURE1 to 10 (`/scene FILE` lists them). Only the Arctic has ice: the ground's TEXTURE5, and walls and floes, which are models; Xalax is rock.
  Parts of the ground with a smooth layer get the shader that mirrors (needs what D2a needs). The path tracer has none of it yet (C5). `/noice`. Intel UHD, 1280 x 720, World, on the ice: 13.7 to 13.9 ms with its usual settings (it mirrors nothing then). GeForce MX130 14.9 to 17.9, but it ran slower than usual, so only the ratio counts
- D4a Rays of the sun: no froxels, but two passes after "World", so that no object gets dearer. "Beams" (`beams.frag`, half the size) looks at 8 places along each line of sight whether the sun reaches them (its tiles, one look each; 16 starts in 4 x 4 pixels), "Shine" (`shine.frag`) brings the 16 together and adds them (`cVulkanScreenPass::Start` with `adds`), in the colour of the horizon.
  Only towards the sun. The arrow for the player writes its depth now, or it would get the haze of the sky behind it. Needs C6 and C7. `/nobeams`. Facing the sun, 1280 x 720, before what is turned away was left out: GeForce MX130 14 of 75 ms, but it ran at about a sixth of its speed; Intel UHD with all effects 14 ms, off there
- D4b Lamps in the haze: pass "Glow" (`glow.frag`), one draw for each lamp and camera, only over the part of the picture that the lamp reaches (`FindBallOnPicture`). Point lamps, lava too, are worked out exactly; for spotlights (four turning ones above the stadium of Xalax) the line of sight is cut to the cone and looked at in 10 places. Walls between lamp and haze are not asked for.
  `/nobeams`. In the volcano with its nine lamps, 1280 x 720: Intel UHD 8.6 ms, off there
- D5a Bloom (`bloom.frag`), after "Exposure": what is brighter than 0.92 on the screen is halved until the picture is 12 pixels high, then each is added to the next larger one, and "Finish" adds the sum. Each camera keeps to its part. The lens flares and halos of the game stay. Not in the path tracer, so compare light with `/nobloom`.
  `/nobloom`, `/bloom`. 1280 x 720: GeForce MX130 0.8 ms, Intel UHD 3.1 ms, off there
- D2b `/rayreflections`: where the picture does not show what is mirrored, a ray query in the pixel shader finds it (`FollowRay` in `reflect.glsl`, for models and icy ground; shaders of their own, as other cards cannot load them). What it hits is lit by the lamps of the thing that mirrors. The picture knows most of it already, so it stays an option until E3.
  RX 9060 XT, 1920 x 1080: 0.5 to 1.2 ms of then 2.0 to 4.0, of it 0.2 to 0.7 for the structures. Sandy Bay and Xalax crash with it on Mesa's processor driver, a fault of that. On that card D3 costs 0.03 to 0.7 ms, D4 0.2 to 0.6, D5a 0.03
- D5b `/motionblur` and `/depthoffield`, off unless asked for: `lens.glsl` for `fastest.frag`, `motion.frag` and `focus.frag`, between the smooth edges (or the upscaling) and the exposure, so display and menus stay sharp. Both turn the smooth edges on.
  Motion: half of the way since the last picture, at most a 60th of the height each way; the fastest thing of each tile smears over its edges, the own car stays sharp. Focus: sharp from 3 to 60 units, so that it never searches; soft things do not spread over sharp ones.
  RX 9060 XT, 1920 x 1080: 0.8 to 0.9 and 0.4 to 0.6 ms. Intel UHD, 1280 x 720, half as many looks: 11 and 9 ms where all of it is soft
