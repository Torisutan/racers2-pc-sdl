# Builds the test, compares the port with reference.txt and, if the original exe is there, with that in several processes at once:
# pwsh tools/retailtest/run.ps1 -Exe "LEGO Racers 2.exe" [-Calls 5000]. After a change of the tests -Write makes reference.txt again.
param([string]$Exe = "build/play/LEGO Racers 2.exe", [int]$Calls = 5000, [switch]$Write, [string[]]$Names = @("OBox_", "Sphere", "Triangle_", "Edge_", "Tree_", "RayCube", "Shape_", "Impulse", "Mobile", "MoveEmb", "Quat", "Physics_", "pline", "Material", "Force", "Car_", "Wheel_", "LegoCar", "Walker", "Bezier", "Terrain", "Skin_"))
(Get-Process -Id $PID).PriorityClass = "BelowNormal"
cmake --build --preset windows-x86 --target retailtest *> build/retailtest.log
if ($LASTEXITCODE) { Select-String -Path build/retailtest.log -Pattern 'error' | Select-Object -First 25 | ForEach-Object Line; exit 2 }
$test = "build/windows-x86/RelWithDebInfo/retailtest.exe"
$reference = "tools/retailtest/reference.txt"
if ($Write) { & $test $Exe -write $reference; if ($LASTEXITCODE) { exit 2 } }
& $test -reference $reference
if (-not (Test-Path $Exe)) { "no original exe"; exit }
$Names | ForEach-Object -ThrottleLimit 4 -Parallel { & $using:test $using:Exe -n $using:Calls $_ | Where-Object { $_ -notmatch 'the same,' } } | Sort-Object -Unique
