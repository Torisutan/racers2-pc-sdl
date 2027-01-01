# The path tracing renderer

`/renderer pathtracing`: every light on the picture comes from followed rays; only menus and overlays are drawn on top. Read [LOOP.md](LOOP.md) first. It builds on `cScene`
(RASTER steps A) and on the device, passes and materials of the modern renderer (B1 to B3, C1, C2).

## Goal

1. **Reference**: any picture as exact as one waits for. It judges both renderers and is a photo mode.
2. **Playable**: 60 pictures per second at 1920 x 1080 on a Radeon RX 9060 XT, upscaled from at least half the width, without smearing while driving.

## Decided

| | Why |
|---|---|
| Ray queries in compute shaders first, not ray tracing pipelines | One kind of shader, easy to test; few materials, so little to sort. Measure pipelines in step E |
| Everything of our own, from papers | NVIDIA's NRD, RTXDI and RTXPT may not go into open source; AMD's ray regeneration needs DirectX 12 |
| First right, then fast | Each shortcut is measured against the reference, else nobody sees what it breaks |
| Unbiased where it costs little; every bias has a name and a switch | |
| Without ray query: message and `/renderer modern` | No ray tracing in software |

The test card (RADV, Mesa 26.3) has ray query, ray tracing pipelines, position fetch and cooperative matrices. It has no opacity micromaps, no reordering and no cooperative vectors.

## Steps

**C. Real time: samples**
- [x] C0 Caves (`paint.glsl`): twice the light that somebody painted into vertices is light here, and a little that is everywhere (`LEAST`), both only for rays that meet no sky. So caves glow as in 2001 and the
  road is seen (Mars, track 1), while places in the open change by 2 of 255 at most. `/answer` and `/furnace` know no `LEAST`. The modern renderer with probes was as dark; its probes now also keep how much of
  what is around them is not the sky (`closed`), and it looks the same as the path tracer there. That costs 0.05 ms of about 5 (RX 9060 XT, 1920 x 1080).
  Error at the twenty places 0.1815, before 0.1823; Mars 0.090 instead of 0.100, but the forest of Dino Island (place 2) is 26 % too bright instead of 11. Counting the ground below a probe as open changed nothing
- [x] C1a Numbers by chance that are spread over space and time together (`even.glsl`): for the place in the pixel and the first two bounces. What is left of the noise after smoothing over 1 to 4 pixels (variance,
  against plain random numbers, 2 to 64 paths, 640 x 360): Sandy Bay 0.5 to 0.6, Mars 0.7, Arctic 0.7 to 0.9. Each path takes 2 % longer. Tried: the same points moved on for each path (better for a single path,
  0.6 to 0.9, but 1.0 to 1.2 from two on), and time as the highest bit in each cube of the Z (0.6 to 0.9)
- [x] C1b One path for each pixel in each picture while things move (`cReference::FollowOnce`), with the commands of the picture itself. It is noisy until D1. What the first rays hit is only left as `/surfaces 4`.
  RX 9060 XT, 1920 x 1080: Sandy Bay 12.6 ms, Mars 17.8, Arctic 19.8, Dino Island 23.2, Xalax 51.2
- [ ] C1c Find out where that time goes and make it less, Xalax first: how many bounces are worth it, the loop over all lamps at each hit, layers that are clear. The goal is 60 pictures a second from half the width
- [ ] C2 ReSTIR DI for all lights
- [ ] C3 ReSTIR GI, then ReSTIR PT with the "enhanced" changes: pairs of neighbours, footprint for reconnecting, duplication maps, direct and bounced light in one reservoir
- [ ] C4 A radiance cache in a hash table in the world, so that paths end after one or two bounces
- [ ] C5 Transparent things, particles and smoke along the first ray; water and glass with reflection and refraction as paths of their own
- [ ] C6 Haze with one scattering, by the same reservoirs

**D. Real time: picture**
- [ ] D1 Light separated from texture; smoothing over time with movement of the reflected point, then in space with a-trous filters led by variance (SVGF, A-SVGF)
- [ ] D2 Quick reaction to light that changes (brakes, weapons, lightning)
- [ ] D3 FSR 3.1, tuned together with the smoothing; both in one pass if it pays
- [ ] D4 Split screen, menus, builder with the driver, replays; all worlds judged by eye while driving
- [ ] D5 Levels by samples, bounces, size

**E. Newest, only if measurements say so**
- [ ] E1 A small neural smoother of our own on cooperative matrices, taught with our reference pictures. Weights may be published only if they come from scenes of our own, not from the game
- [ ] E2 Ray tracing pipelines and reordering against ray queries
- [ ] E3 Opacity micromaps when Mesa has them (KHR since Vulkan 1.4.351)
- [ ] E4 Real studs and rounded edges on bricks near the camera, as geometry for rays

## How good it is

| World | ms, RX 9060 XT, 1920 x 1080 | rays per pixel | Error against reference | Flicker, standing camera |
|---|---|---|---|---|
| (from step C1 on) | | | | |

## Known

- ReSTIR carries much state: traced from inside a big shader it costs time to save it. An implementer reports smaller reservoirs (44 bytes) and small shaders as the biggest gains.
- RTXPT lists crashes on AMD with Vulkan if the top structure holds instances without geometry. Leave such instances out.
- Q2RTX (GPL 2, archived 2025) may be read but not copied. Its idea for old textures is good: a file with materials beside them, and glow made from the bright parts of light textures.
- The game draws far ground with fewer points than `m_wholeStrips`, which rays meet: far hills differ by a few units from the modern renderer's picture. Glass and water are not in its depth. It also draws the edges of rain as lines, so that thin drops stay visible; rays only have the surfaces.
- Vulkan's checking layer works on the test computer from a folder of its own (`VK_LAYER_PATH`), so shaders with rays can be checked too.
- `tools/places.py` needs the same `/fast` for both pictures: the camera of a demo race follows the pictures. Even the race is another one with another `/fast`, also with `/renderer none`; at the same `/fast` all
  renderers give the same.

## Sources

Read on 2026-12-28 unless noted. "Look" = found, not read yet.

- [ReSTIR PT Enhanced](https://research.nvidia.com/labs/rtr/publication/lin2026restirptenhanced/) (I3D 2026): 2 to 3 times faster than before; only the summary read
- [Its use in the engine Novum](https://danielq.org/novum/restir-pt-enhanced/) (August 2026): 30 to 70 pictures a second at 2 megapixels on a laptop RTX 4060
- Licences read: [NRD](https://github.com/NVIDIA-RTX/NRD), [RTXDI](https://github.com/NVIDIA-RTX/RTXDI), [RTXPT](https://github.com/NVIDIA-RTX/RTXPT): not for open source
- [Open Image Denoise 2.5.1](https://github.com/RenderKit/oidn): Apache 2, AMD through HIP, not steady over time
- [Opacity micromaps as KHR](https://www.igorslab.de/en/vulkan-1-4-351-opacity-micromaps-ray-tracing/) (May 2026)
- [Mesa 26.0](https://www.phoronix.com/news/Mesa-26.0-Released): faster rays on Radeon
- Look: ORCA, a radiance cache ([Advances 2026](https://advances.realtimerendering.com/s2026/index.html)); [vk_dlss_rr](https://github.com/Len3d/vk_dlss_rr) and [lucia-engine](https://github.com/luciaengine/lucia-engine) (neural smoothers with Vulkan)

## Done

- A1 `cVulkanRays` (`include/VulkanRays.h`), made with `/rays` on the modern renderer: a structure for each mesh, built once and packed, or built for fast building and then adapted (anew every
  32nd time) once its points change; one over all for each scene, also with what no camera sees. `cVulkanObjects::AddForRays` hands things over with their number in the table of objects and one
  of `eRayKind`; `GetRayScene` is the address for `accelerationStructureEXT`. Split screen gives each thing once, except what turns to each camera or has another detail there (D4). `/checkrays` follows the camera's rays and compares them with the depth of the
  picture: the same but for sky and far ground. 850 to 2,500 things, 360 to 1,190 meshes, 26 to 71 MB; RX 9060 XT 0.2 to 0.6 ms a picture, 9 ms once at the start; the processor less than 0.2 ms
- A2 `/renderer pathtracing`: `cModernRenderer` with `m_followsRays`; without ray query the game takes `modern`. `hits.comp` stores thing, triangle and place of the first hit of each pixel (`sHit`,
  16 bytes), holes in textures included; `surfaces.frag` makes a picture of them. `hit.glsl` finds vertices and texture places, with the change to the next pixel from rays beside it, `seen.glsl`
  is what all these passes get. Only the sky, cameras that show no world, menus and overlays are still drawn. `/surfaces N` shows texture, facing or object, also with `modern /rays`: 99.7 to
  100 % of the pixels have the same object, the rest is far ground and edges. RX 9060 XT, 1920 x 1080: 1.4 to 2.5 ms, of it the rays 0.8 to 1.9 and the structures 0.2 to 0.6
- A3 What is clear: `RAY_CLEAR`; the sky as `RAY_SKY` around 0, 0, 0, for rays that meet nothing; particles and polygons in one mesh for each camera (`RAY_FLAT`, `AddFlatsForRays`), put back
  into the world from the screen, with an object for each triangle. `GetMix` in `hit.glsl` turns the ways of mixing colours into light and what comes through; `surfaces.frag` follows them eight at a
  time, sorted, until nothing comes through. The original's shadows are left out, signs like the arrow (`IsSign`) are overlays. What is clear and moves is built anew each picture: adapted, the rain
  took 10 ms instead of 2.8. `/surfaces 4` compares it with what is drawn. RX 9060 XT, 1920 x 1080: 2.4 to 4.3 ms a picture
- A4 `/times` lists the memory on the graphics card by what it is for, and what was used at the end of each race. Five runs of 22 races: nothing grows, the same tracks need the
  same. At 640 x 480 about 400 MB, of which the structures for rays take 120 to 170, up to 310 while a track starts and they are not packed yet. A card that is lost every 150 pictures
  came back 71 times. A network race with a Raspberry Pi as host is the same in 601 steps
- B1 `/reference N`: `cReference` (`include/Reference.h`) with `paths.comp`, one path for each pixel and call, with a random place in the pixel. All matt; the sun asked at each hit, clear things met or passed
  by chance, the sky for what leaves the world, an end by lot after 3 bounces. Light that was painted into vertices is left out, as light is found here. The sums stay as long as `cScene::GetSum` is the same.
  Sent in parts of about 0.1 s, with commands of its own, as a driver gives up after some seconds. With `/pictures` only the pictures to be saved get all N. Same picture bit for bit each time; four times
  the paths halve the error in Sandy Bay (8.3, 4.2, 2.1, 1.05 of 255 with 4 to 256), in Xalax 1.8 times less. 480 x 270 with 4096 paths: 4 s, Xalax 18 s
- B2 Materials (`mirror.glsl`, `cVulkanObjects::FindPolish`): a matt thing under a clear layer of GGX, metal without the matt part, glass and water that let the rest through. What bounces in the layer more than
  once is given back with a table (`tools/energy.py`), what lies under it gets exactly the rest. What had its surroundings painted on it in 2001 (`IsCoat`), and water, are smooth (0.1). Not there: light does not
  bend in glass and water. Test: `/furnace` makes all white in even light, and the world disappears: 187.4 of 187 on average in the worlds without glare, less than 0.1 % of the pixels clearly darker, in narrow
  gaps where a path ends after 64 bounces. 10 % slower than B1; error with 256 paths 1.2 in Sandy Bay, 2.5 in Xalax
- B3 Lights (`GetDirect` in `paths.comp`, `cModernRenderer::FindLamps`): at each hit one light by chance, the brighter it is there the more often, and a place on it by chance. The sun is as wide as in
  `shadow.glsl`; lamps are balls of radius 1 that fade with the square of the distance, as bright as in 2001 at half their range, and end at it. Lights that take light away are left out, and so are all from far away but
  the brightest: they stood for the sky. What is only added to the picture (glare, beams) is light and mirrors none. Not needed: aiming at glowing triangles and the sky, neither is brighter than white. With 1024
  paths no pixel in Xalax or the Arctic is brighter by 60 of 255 than with 8192 (before: white dots). Error with 256 paths 1.3 and 2.1; 14 % slower than B2
- B4 Known answers: `/answer N` puts a small scene in the place of the game's (`TestScene.cpp`), `/light FILE` writes the light as floats, `tools/answers.py PROGRAM` compares with the formulas in some seconds: sun on a
  ball, glowing boxes, a lamp, and the lamp on plastic once aimed at and once found by chance. All within 0.05 % on average. Run it after each change to `paths.comp`, `mirror.glsl` or `FindLamps`. It found: rays of
  a camera (`GetWay`) are 1 long only in depth, and formulas for mirrors need the angle; a lamp that is not small needs its slant given back
- B5 Photo mode: once nothing has moved for some pictures, as in the pause (`GetPlacesSum`, 0.06 ms; only then `GetSum`, 2.6 ms), paths are added without `/reference`, about 30 ms of them a picture so that the menu still answers, to 4096.
  F10 then waits for 512 and leaves out what lies over the world. The game goes on as ever when something moves. F10 is noted and saved with the next complete picture (`SaveWantedPhoto`): between two there is nothing to save,
  so all photos but those of DirectX 8 were black. No Open Image Denoise: 512 paths need no smoothing, and it would be one more thing to install
- B6 `tools/places.py PROGRAM FOLDER [RENDERER ...]`, in the folder of the game's data: twenty places, four in each world, against the reference; error and light of each, and sheets with the errors. `tools/picturediff.py` is the
  measure (FLIP, from the paper): the same as NVIDIA's own program to 0.0001 for each pixel. References are made once for each program: 80 s, then 20 s for each comparison. 256 paths are enough, with 1024 the errors are the same to 0.001
