# Code of other projects

Each under its own licence. The licence of this repository does not apply to them.

| Folder | What | From | Licence | Changes |
|---|---|---|---|---|
| `khronos` | Types and numbers of OpenGL ES 3.0, all of them also in OpenGL 3.3 (`include/OpenGL.h`) | https://github.com/KhronosGroup/OpenGL-Registry and EGL-Registry, `gl3.h` generated on 2026-08-03 | MIT; `gl3platform.h` Apache 2.0, https://www.apache.org/licenses/LICENSE-2.0 | None |
| `khronos/vulkan`, `khronos/vk_video` | Types and numbers of Vulkan (`include/Vulkan.h`). Of the video part only what `vulkan_core.h` asks for | Vulkan SDK 1.4.370.0, https://github.com/KhronosGroup/Vulkan-Headers | Apache 2.0 or MIT | None |
| `pl_mpeg` | Splits MPEG-1 movies into pictures and sound and decodes the pictures (`src/video/MovieFile.cpp`) | https://github.com/phoboslab/pl_mpeg, commit c871f2be022ece7ef4f64230b4fb8e1fb9eb6023, by Dominic Szablewski | MIT, https://opensource.org/license/mit | Six shifts that C++ does not define, marked `racers2:` |
| `minimp3` | Decodes the sound of the movies, MPEG layer 2 | https://github.com/lieff/minimp3, commit 43ca0d8b20ff6a03c69de11f355364fc290c0cb7 | Public domain (CC0) | None |
| `fidelityfx` | The shaders of FidelityFX Super Resolution 3.1, which `src/render/shaders/fsr.comp` includes. Only the files that needs | https://github.com/GPUOpen-LibrariesAndSDKs/FidelityFX-SDK, release 1.1.4 (commit c6efa6bf7f2027b3ec94f28578bb5965eabb9e55), `sdk/include/FidelityFX/gpu` | MIT, `LICENSE.txt` | None |
| `monocypher` | Calculations for the encryption of the network game (`src/network/NetCipher.cpp`) | https://github.com/LoupVaillant/Monocypher, release 4.0.3, by Loup Vaillant and others | BSD 2-clause or CC0, `LICENCE.md` | None |

`pl_mpeg` decodes sound as well, but in the movies of the game it is up to 3000 of 32768 away from ffmpeg and mpg123.
