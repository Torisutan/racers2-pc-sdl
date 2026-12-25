cmake_minimum_required(VERSION 3.24)
project(racers2 CXX)

# Until the renderer, sound and network are replaced the game needs DirectX 8 and a 32-bit Windows compiler.
if(NOT WIN32 OR NOT CMAKE_SIZEOF_VOID_P EQUAL 4)
    message(FATAL_ERROR "Only 32-bit Windows builds work so far. Use the preset windows-x86.")
endif()

find_package(SDL3 CONFIG REQUIRED)
find_package(Ogg CONFIG REQUIRED)
find_package(Vorbis CONFIG REQUIRED)

include(cmake/DirectX8.cmake)

include(cmake/Sources.cmake)
file(GLOB LR2_HEADERS CONFIGURE_DEPENDS include/*.h)
# The objects are shared by the game and tools/retailtest.
add_library(racers2_settings INTERFACE)
add_library(racers2_objects OBJECT ${LR2_SOURCES} ${LR2_HEADERS})
target_link_libraries(racers2_objects PRIVATE racers2_settings)
add_executable(racers2 WIN32 src/platform/sdl/Main.cpp $<TARGET_OBJECTS:racers2_objects>)
source_group(TREE ${CMAKE_CURRENT_SOURCE_DIR} FILES ${LR2_SOURCES} ${LR2_HEADERS})

target_include_directories(racers2_settings INTERFACE include)
target_link_libraries(racers2_settings INTERFACE
    SDL3::SDL3 Vorbis::vorbis Ogg::ogg LR2::DirectX8
    dinput8 dsound dxguid strmiids winmm ole32 oleaut32 user32 gdi32 advapi32 shell32)

target_compile_definitions(racers2_settings INTERFACE
    LR2_LAYOUT_CHECKS _CRT_SECURE_NO_WARNINGS _CRT_NONSTDC_NO_WARNINGS DIRECTINPUT_VERSION=0x0800)

if(MSVC)
    # The code is written for Visual C++ 6: a variable of a for loop lives on after the loop, string literals
    # go to char *. /fp:precise and x87-free arithmetic: SSE2 is what the other targets have too.
    target_compile_options(racers2_settings INTERFACE /MP /permissive /Zc:forScope- /Zc:strictStrings- /Zc:wchar_t-
        /fp:precise /arch:SSE2 /W1 /Zi)
    target_link_options(racers2 PRIVATE /DEBUG /INCREMENTAL:NO /OPT:REF /MAP)
else()
    # The same results as on Windows: no a * b + c in one operation, on 32-bit x86 no FPU.
    add_compile_options(-ffp-contract=off)
    if(CMAKE_SYSTEM_PROCESSOR MATCHES "86" AND CMAKE_SIZEOF_VOID_P EQUAL 4)
        add_compile_options(-msse2 -mfpmath=sse)
    endif()
endif()
target_link_libraries(racers2 PRIVATE racers2_settings)

# Tests include/Platform*.h without the game.
add_executable(platformtest EXCLUDE_FROM_ALL tools/platformtest/main.cpp
    src/maths/PortableMaths.cpp src/platform/IniFile.cpp src/platform/sdl/File.cpp src/platform/sdl/Thread.cpp src/platform/sdl/Time.cpp)
target_include_directories(platformtest PRIVATE include)
target_link_libraries(platformtest PRIVATE SDL3::SDL3)

# Compares functions with the results of the original in tools/retailtest/reference.txt, and in 32-bit Windows with the
# original exe itself, whose code is called at its own address.
add_executable(retailtest EXCLUDE_FROM_ALL tools/retailtest/main.cpp tools/retailtest/tests.cpp $<TARGET_OBJECTS:racers2_objects>)
target_link_libraries(retailtest PRIVATE racers2_settings)
if(MSVC AND CMAKE_SIZEOF_VOID_P EQUAL 4)
    target_sources(retailtest PRIVATE tools/retailtest/original.cpp)
    target_compile_definitions(retailtest PRIVATE WITH_ORIGINAL)
    target_link_options(retailtest PRIVATE /DEBUG /INCREMENTAL:NO /BASE:0x20000000 /FIXED /DYNAMICBASE:NO /SAFESEH:NO)
endif()
