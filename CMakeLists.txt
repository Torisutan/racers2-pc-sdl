cmake_minimum_required(VERSION 3.24)
project(racers2 CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# The same results as on Windows: no a * b + c in one operation, on 32-bit x86 no FPU. Before the targets, which copy these options.
if(NOT MSVC)
    add_compile_options(-ffp-contract=off)
    if(CMAKE_SYSTEM_PROCESSOR MATCHES "86" AND CMAKE_SIZEOF_VOID_P EQUAL 4)
        add_compile_options(-msse2 -mfpmath=sse)
    endif()
endif()

# For tools/sanitize.sh: the sanitizers to build with, for example address,undefined.
set(LR2_SANITIZE "" CACHE STRING "Build with these sanitizers (GCC and Clang)")
if(LR2_SANITIZE)
    add_compile_options(-fsanitize=${LR2_SANITIZE} -fsanitize-recover=all -fno-omit-frame-pointer)
    add_link_options(-fsanitize=${LR2_SANITIZE})
    add_compile_definitions(LR2_SEPARATE_BLOCKS)
endif()

# The encryption of the network game. As C++, so that every target uses the one compiler; the code is made for both.
add_library(monocypher STATIC third_party/monocypher/monocypher.c)
set_source_files_properties(third_party/monocypher/monocypher.c PROPERTIES LANGUAGE CXX)
target_include_directories(monocypher SYSTEM PUBLIC third_party/monocypher)
if(MSVC AND CMAKE_SIZEOF_VOID_P EQUAL 4)
    # With /O2 the compiler (19.52) makes a wrong program: in crypto_eddsa_trim_scalar it reads a byte before the loop that copies it, and the rest
    # of that copy overwrites the changed byte. Half of all keys are wrong then. /O1 leaves such loops as they are.
    target_compile_options(monocypher PRIVATE /O1)
endif()

# The compiler says everything it can. In the original a char has a sign; on ARM and PowerPC it has none by default.
if(MSVC)
    set(LR2_STRICT /permissive- /Zc:wchar_t-
        /fp:precise /W3 /w34100 /w34244 /w34365 /w34456 /w34457 /w34458 /w34459 /Zi)
else()
    set(LR2_STRICT -fsigned-char -Wall -Wextra -pedantic-errors -Wformat=2 -Woverloaded-virtual -Wnon-virtual-dtor -Wcast-qual -Wshadow -Wdouble-promotion -Wconversion -Wsign-conversion
        $<$<CXX_COMPILER_ID:GNU>:-Wduplicated-branches -Wcast-align=strict> $<$<CXX_COMPILER_ID:Clang,AppleClang>:-Wcast-align>)
endif()

# The server for games over the internet, without the game (docs/SERVER.md). With LR2_ONLY_SERVER there is nothing else, and it needs no SDL.
option(LR2_ONLY_SERVER "Build only racers2-server" OFF)
set(LR2_SERVER_VERSION "own build" CACHE STRING "What racers2-server says about its version")
add_executable(racers2-server tools/server/main.cpp src/network/NetCipher.cpp src/network/NetConnection.cpp src/network/NetRoom.cpp src/network/NetRooms.cpp src/network/NetServer.cpp src/network/NetServerPackets.cpp src/network/NetSession.cpp src/network/NetStepRace.cpp src/network/NetSteps.cpp src/platform/sockets/Network.cpp)
if(NOT LR2_ONLY_SERVER)
    set_target_properties(racers2-server PROPERTIES EXCLUDE_FROM_ALL ON)
endif()
set_source_files_properties(tools/server/main.cpp PROPERTIES COMPILE_DEFINITIONS "LR2_SERVER_VERSION=\"${LR2_SERVER_VERSION}\"")
target_include_directories(racers2-server PRIVATE include)
target_compile_options(racers2-server PRIVATE ${LR2_STRICT})
target_link_libraries(racers2-server PRIVATE monocypher)
if(WIN32)
    target_compile_definitions(racers2-server PRIVATE _CRT_SECURE_NO_WARNINGS _CRT_NONSTDC_NO_WARNINGS)
    target_link_libraries(racers2-server PRIVATE ws2_32 bcrypt)
endif()
if(LR2_ONLY_SERVER)
    return()
endif()

find_package(SDL3 CONFIG REQUIRED)

include(cmake/Sources.cmake)
# What is for macOS alone
if(APPLE)
    enable_language(OBJCXX)
    set(CMAKE_OBJCXX_STANDARD 17)
    set(CMAKE_OBJCXX_STANDARD_REQUIRED ON)
    set(CMAKE_OBJCXX_EXTENSIONS OFF)
    list(APPEND LR2_SOURCES src/render/MetalRenderer.mm src/render/MetalObjects.mm)
    set_source_files_properties(src/render/MetalRenderer.mm src/render/MetalObjects.mm PROPERTIES COMPILE_OPTIONS -fobjc-arc)
endif()

# The compiled shaders for Vulkan are in the repository, so that building needs no Vulkan SDK. Do they belong to the text?
file(GLOB LR2_SHADERS CONFIGURE_DEPENDS src/render/shaders/*.vert src/render/shaders/*.frag src/render/shaders/*.comp src/render/shaders/*.glsl)
list(SORT LR2_SHADERS)
set(LR2_SHADER_TEXT "")
foreach(shader IN LISTS LR2_SHADERS)
    file(READ "${shader}" text)
    string(APPEND LR2_SHADER_TEXT "${text}")
endforeach()
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${LR2_SHADERS} src/render/shaders/VulkanShaders.h
             src/render/shaders/ModernShaders.h src/render/shaders/ScreenShaders.h src/render/shaders/PassShaders.h src/render/shaders/ReferenceShaders.h
             src/render/shaders/ProbeShaders.h src/render/shaders/FsrShaders.h src/render/shaders/MetalShaders.h
             src/render/shaders/MetalModernShaders.h)
string(REPLACE "\r\n" "\n" LR2_SHADER_TEXT "${LR2_SHADER_TEXT}")
string(SHA256 LR2_SHADER_CHECKSUM "${LR2_SHADER_TEXT}")
foreach(header VulkanShaders.h ModernShaders.h ScreenShaders.h PassShaders.h ReferenceShaders.h ProbeShaders.h FsrShaders.h MetalShaders.h MetalModernShaders.h)
    file(STRINGS src/render/shaders/${header} LR2_SHADER_LINE REGEX "^// checksum: ")
    if(NOT LR2_SHADER_LINE STREQUAL "// checksum: ${LR2_SHADER_CHECKSUM}")
        message(FATAL_ERROR "The shaders in src/render/shaders have changed. Start tools/shaders.py, which compiles them.")
    endif()
endforeach()
file(GLOB LR2_HEADERS CONFIGURE_DEPENDS include/*.h)
# The objects are shared by the game and tools/retailtest.
add_library(racers2_settings INTERFACE)
add_library(racers2_objects OBJECT ${LR2_SOURCES} ${LR2_HEADERS})
target_link_libraries(racers2_objects PRIVATE racers2_settings)
add_executable(racers2 WIN32 src/platform/sdl/Main.cpp $<TARGET_OBJECTS:racers2_objects>)
if(WIN32)
    enable_language(RC)
    target_sources(racers2 PRIVATE src/platform/windows/racers2.rc)
    set_source_files_properties(src/platform/windows/racers2.rc PROPERTIES OBJECT_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/src/platform/windows/racers2.ico)
endif()
# What the log of the game calls this build
if(DEFINED ENV{GITHUB_SHA})
    string(SUBSTRING "$ENV{GITHUB_SHA}" 0 9 LR2_BUILD_NAME)
    set(LR2_BUILD_NAME "$ENV{GITHUB_REF_NAME} (${LR2_BUILD_NAME})")
else()
    execute_process(COMMAND git describe --tags --always WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR} OUTPUT_VARIABLE LR2_BUILD_NAME OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
    string(STRIP "own build ${LR2_BUILD_NAME}" LR2_BUILD_NAME)
endif()
set_source_files_properties(src/debug/Log.cpp PROPERTIES COMPILE_DEFINITIONS "LR2_BUILD_NAME=\"${LR2_BUILD_NAME}\"")
source_group(TREE ${CMAKE_CURRENT_SOURCE_DIR} FILES ${LR2_SOURCES} ${LR2_HEADERS})

target_include_directories(racers2_settings INTERFACE include)
target_include_directories(racers2_settings SYSTEM INTERFACE third_party/khronos third_party/pl_mpeg third_party/minimp3)
target_link_libraries(racers2_settings INTERFACE SDL3::SDL3 monocypher ${CMAKE_DL_LIBS})
if(WIN32)
    target_link_libraries(racers2_settings INTERFACE ole32 oleaut32 user32 gdi32 advapi32 shell32 ws2_32 bcrypt)
elseif(APPLE)
    target_link_libraries(racers2_settings INTERFACE "-framework Metal" "-framework QuartzCore" "-framework Foundation" "-framework CoreGraphics")
endif()

if(CMAKE_SIZEOF_VOID_P EQUAL 4 AND MSVC)
    target_compile_definitions(racers2_settings INTERFACE LR2_LAYOUT_CHECKS)     # sizes and offsets as in the original
endif()

if(MSVC)
    # /fp:precise without the FPU: SSE2 is what the other targets have too.
    target_compile_definitions(racers2_settings INTERFACE _CRT_SECURE_NO_WARNINGS _CRT_NONSTDC_NO_WARNINGS)
    if(CMAKE_SIZEOF_VOID_P EQUAL 4)
        target_compile_options(racers2_settings INTERFACE /arch:SSE2)
    endif()
    target_compile_options(racers2_settings INTERFACE /MP ${LR2_STRICT})
    target_link_options(racers2 PRIVATE /DEBUG /INCREMENTAL:NO /OPT:REF /MAP)
else()
    target_compile_options(racers2_settings INTERFACE ${LR2_STRICT})
endif()
target_link_libraries(racers2 PRIVATE racers2_settings)

# Tests include/Platform*.h without the game.
add_executable(platformtest EXCLUDE_FROM_ALL tools/platformtest/main.cpp
    src/maths/PortableMaths.cpp src/platform/IniFile.cpp src/platform/sdl/File.cpp src/platform/sdl/Force.cpp src/platform/sdl/Input.cpp src/platform/sdl/Sound.cpp src/platform/sdl/Thread.cpp src/platform/sdl/Time.cpp
    src/platform/sockets/Network.cpp src/input/Input.cpp)
target_include_directories(platformtest PRIVATE include)
target_link_libraries(platformtest PRIVATE SDL3::SDL3)
if(WIN32)
    target_link_libraries(platformtest PRIVATE ws2_32 bcrypt)
endif()

# Tests the forces of wheels with a made-up device.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    find_package(Threads REQUIRED)
    add_executable(forcetest EXCLUDE_FROM_ALL tools/forcetest/main.cpp src/input/Input.cpp src/platform/sdl/Force.cpp src/platform/sdl/Input.cpp src/platform/sdl/Time.cpp)
    target_include_directories(forcetest PRIVATE include)
    target_link_libraries(forcetest PRIVATE SDL3::SDL3 Threads::Threads)
endif()

# Tests include/SoundMixer.h without the game and without a sound card.
add_executable(soundtest EXCLUDE_FROM_ALL tools/soundtest/main.cpp src/maths/PortableMaths.cpp src/sound/Music.cpp src/platform/sdl/File.cpp src/platform/sdl/Time.cpp src/sound/Sound3D.cpp src/sound/SoundFile.cpp src/sound/SoundMixer.cpp src/platform/sdl/Thread.cpp)
target_include_directories(soundtest PRIVATE include)
target_link_libraries(soundtest PRIVATE SDL3::SDL3)

# Tests include/NetConnection.h with a calculated network, without the game and without a real network.
add_executable(nettest EXCLUDE_FROM_ALL tools/nettest/main.cpp src/network/NetCipher.cpp src/network/NetConnection.cpp
    src/network/NetIntroduction.cpp src/network/NetRoom.cpp src/network/NetRooms.cpp src/network/NetServer.cpp src/network/NetServerPackets.cpp src/network/NetSession.cpp src/network/NetSteps.cpp src/network/NetStepRace.cpp)
target_include_directories(nettest PRIVATE include)
target_link_libraries(nettest PRIVATE monocypher)

# Tests what the port has beyond the original.
add_executable(gametest EXCLUDE_FROM_ALL tools/gametest/main.cpp $<TARGET_OBJECTS:racers2_objects>)
target_link_libraries(gametest PRIVATE racers2_settings)

# Does the graphics card take the shaders for Metal, and are they drawn with what they should be?
if(APPLE)
    add_executable(metaltest EXCLUDE_FROM_ALL tools/metaltest/main.mm)
    target_include_directories(metaltest PRIVATE include src/render)
    target_compile_options(metaltest PRIVATE -fobjc-arc ${LR2_STRICT})
    target_link_libraries(metaltest PRIVATE "-framework Metal" "-framework Foundation" "-framework CoreGraphics")
endif()

# Compares functions with the results of the original in tools/retailtest/reference.txt, and in 32-bit Windows with the
# original exe itself, whose code is called at its own address.
add_executable(retailtest EXCLUDE_FROM_ALL tools/retailtest/main.cpp tools/retailtest/tests.cpp $<TARGET_OBJECTS:racers2_objects>)
target_link_libraries(retailtest PRIVATE racers2_settings)
if(MSVC AND CMAKE_SIZEOF_VOID_P EQUAL 4)
    target_sources(retailtest PRIVATE tools/retailtest/original.cpp)
    target_compile_definitions(retailtest PRIVATE WITH_ORIGINAL)
    target_link_options(retailtest PRIVATE /DEBUG /INCREMENTAL:NO /BASE:0x20000000 /FIXED /DYNAMICBASE:NO /SAFESEH:NO)
endif()
