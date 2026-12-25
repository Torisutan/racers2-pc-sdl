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
add_executable(racers2 WIN32 ${LR2_SOURCES} ${LR2_HEADERS})
source_group(TREE ${CMAKE_CURRENT_SOURCE_DIR} FILES ${LR2_SOURCES} ${LR2_HEADERS})

target_include_directories(racers2 PRIVATE include)
target_link_libraries(racers2 PRIVATE
    SDL3::SDL3 Vorbis::vorbis Ogg::ogg LR2::DirectX8
    dinput8 dsound dxguid strmiids winmm ole32 oleaut32 user32 gdi32 advapi32 shell32)

target_compile_definitions(racers2 PRIVATE
    LR2_LAYOUT_CHECKS _CRT_SECURE_NO_WARNINGS _CRT_NONSTDC_NO_WARNINGS DIRECTINPUT_VERSION=0x0800)

if(MSVC)
    # The code is written for Visual C++ 6: a variable of a for loop lives on after the loop, string literals
    # go to char *. /fp:precise and x87-free arithmetic: SSE2 is what the other targets have too.
    target_compile_options(racers2 PRIVATE /MP /permissive /Zc:forScope- /Zc:strictStrings- /Zc:wchar_t-
        /fp:precise /arch:SSE2 /W1 /Zi)
    target_link_options(racers2 PRIVATE /DEBUG /INCREMENTAL:NO /OPT:REF /MAP)
endif()
