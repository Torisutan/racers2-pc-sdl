# tools/package.ps1 VERSION FOLDER x64|x86 -- makes racers2-VERSION-Windows-x64.zip and a file with the symbols in FOLDER.
#
# Needs Visual Studio and vcpkg (VCPKG_ROOT), as in the README. The program has Microsoft's runtime library and SDL in it, so that nothing has to be
# installed. The x86 one has DirectX 8 if LR2_DX8_SDK is set, else it draws with Vulkan or OpenGL. The program does not name the folder it was built in (PDBALTPATH).
# The package has no game data.
param([Parameter(Mandatory)] [string] $Version, [Parameter(Mandatory)] [string] $Folder, [Parameter(Mandatory)] [ValidateSet("x64", "x86")] [string] $Processor)
$ErrorActionPreference = "Stop"
$PSNativeCommandUseErrorActionPreference = $true
$source = Split-Path $PSScriptRoot
$build = Join-Path $source "build/package-$Processor"
$platform = @{ x64 = "x64"; x86 = "Win32" }[$Processor]
$directX = $Processor -eq "x86" -and $env:LR2_DX8_SDK ? "ON" : "OFF"
$null = New-Item -ItemType Directory -Force $Folder
$Folder = (Resolve-Path $Folder).Path

cmake -S $source -B $build -A $platform "-DCMAKE_TOOLCHAIN_FILE=$env:VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake" "-DVCPKG_TARGET_TRIPLET=$Processor-windows-static" `
    -DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreaded "-DLR2_DIRECTX=$directX" "-DCMAKE_EXE_LINKER_FLAGS=/PDBALTPATH:racers2.pdb" -DCMAKE_COMPILE_WARNING_AS_ERROR=ON
cmake --build $build --config RelWithDebInfo --target racers2 retailtest nettest platformtest

# Only what every Windows has may be asked for.
$program = Join-Path $build "RelWithDebInfo/racers2.exe"
$visualStudio = & "${env:ProgramFiles(x86)}/Microsoft Visual Studio/Installer/vswhere.exe" -latest -products * -prerelease -property installationPath
$dumpbin = Get-ChildItem "$visualStudio/VC/Tools/MSVC/*/bin/Hostx64/x64/dumpbin.exe" | Select-Object -Last 1
$needed = & $dumpbin /nologo /dependents $program | Select-String '^\s+(\S+\.dll)$' | ForEach-Object { $_.Matches[0].Groups[1].Value.ToLower() }
$allowed = "advapi32", "bcrypt", "cfgmgr32", "dbghelp", "gdi32", "imm32", "kernel32", "ole32", "oleaut32", "setupapi", "shell32", "user32", "version", "winmm", "ws2_32"
if ($directX -eq "ON") { $allowed += "d3d8" }
$others = $needed | Where-Object { ($_ -replace "\.dll$") -notin $allowed }
if (-not $needed -or $others) { throw "The program needs $others" }

$name = "racers2-$Version-Windows-$Processor"
$content = Join-Path $build "content"
if (Test-Path $content) { Remove-Item -Recurse -Force $content }
$null = New-Item -ItemType Directory "$content/licenses"
Copy-Item $program, "$source/recomplauncher.json" $content       # the latter tells RecompLauncher how to start the game
Copy-Item "$source/LICENSE" "$content/licenses/racers2.txt"
Copy-Item "$source/third_party/LICENSES.txt" "$content/licenses/third_party.txt"
Copy-Item "$build/vcpkg_installed/$Processor-windows-static/share/sdl3/copyright" "$content/licenses/SDL3.txt"
foreach ($file in "$Folder/$name.zip", "$Folder/$name-symbols.zip") { if (Test-Path $file) { Remove-Item $file } }
Compress-Archive "$content/*" "$Folder/$name.zip"
Compress-Archive ([IO.Path]::ChangeExtension($program, "pdb")) "$Folder/$name-symbols.zip"
"$Folder/$name.zip: $((Get-Item "$Folder/$name.zip").Length) bytes, DirectX 8 $directX, needs $needed"
