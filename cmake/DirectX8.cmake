# The DirectX 8 SDK is not part of the repository. LR2_DX8_SDK points to its folder (with include/ and lib/).
# Only the headers the current Windows SDK no longer has are used: the old ones of the same name would break windows.h.
set(LR2_DX8_SDK "$ENV{LR2_DX8_SDK}" CACHE PATH "DirectX 8 SDK (include/, lib/)")
if(NOT EXISTS "${LR2_DX8_SDK}/include/d3d8.h")
    message(FATAL_ERROR "DirectX 8 SDK not found. Set LR2_DX8_SDK to the folder with include/d3d8.h.")
endif()

set(LR2_DX8_INCLUDE "${CMAKE_BINARY_DIR}/dx8/include")
file(GLOB LR2_DX8_HEADERS "${LR2_DX8_SDK}/include/d3d8*.h" "${LR2_DX8_SDK}/include/d3dx8*.*"
    "${LR2_DX8_SDK}/include/dmerror.h" "${LR2_DX8_SDK}/include/dxfile.h")
file(COPY ${LR2_DX8_HEADERS} DESTINATION "${LR2_DX8_INCLUDE}")

add_library(LR2_DirectX8 INTERFACE)
add_library(LR2::DirectX8 ALIAS LR2_DirectX8)
target_include_directories(LR2_DirectX8 SYSTEM INTERFACE "${LR2_DX8_INCLUDE}")
# d3dx8.lib calls sprintf, which today's C library only has as code in its header. The last one has it as a function, for such old libraries.
target_link_libraries(LR2_DirectX8 INTERFACE "${LR2_DX8_SDK}/lib/d3d8.lib" "${LR2_DX8_SDK}/lib/d3dx8.lib" legacy_stdio_definitions.lib)
