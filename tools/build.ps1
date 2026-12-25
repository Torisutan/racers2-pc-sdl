# Builds the 32-bit game and copies it to build/play. Set VCPKG_ROOT and LR2_DX8_SDK before the first configure.
(Get-Process -Id $PID).PriorityClass = "BelowNormal"
cmake --build --preset windows-x86 *> build/build.log
$code = $LASTEXITCODE
Select-String -Path build/build.log -Pattern 'error' | Select-Object -First 15 | ForEach-Object Line
"build exit $code"
if ($code -eq 0 -and (Test-Path build/play)) { Copy-Item build/windows-x86/RelWithDebInfo/racers2.exe, build/windows-x86/RelWithDebInfo/racers2.pdb build/play/ }
exit $code
