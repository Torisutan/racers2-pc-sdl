# Builds the test and runs it in several processes at once: pwsh tools/retailtest/run.ps1 -Exe "LEGO Racers 2.exe" [-Calls 5000]
param([string]$Exe = "build/play/LEGO Racers 2.exe", [int]$Calls = 5000, [string[]]$Names = @("OBox_", "Sphere", "Triangle_", "Edge_", "Tree_", "RayCube", "Shape_", "Impulse", "Mobile", "MoveEmb", "Quat", "Physics_", "pline", "Material", "Force", "Car_", "Wheel_", "LegoCar", "Walker", "Bezier", "Terrain"))
(Get-Process -Id $PID).PriorityClass = "BelowNormal"
cmake --build --preset windows-x86 --target retailtest *> build/retailtest.log
if ($LASTEXITCODE) { Select-String -Path build/retailtest.log -Pattern 'error' | Select-Object -First 25 | ForEach-Object Line; exit 2 }
$test = "build/windows-x86/RelWithDebInfo/retailtest.exe"
$Names | ForEach-Object -ThrottleLimit 4 -Parallel { & $using:test $using:Exe -n $using:Calls $_ | Where-Object { $_ -notmatch 'the same,' } } | Sort-Object -Unique
