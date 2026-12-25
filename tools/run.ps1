# Starts a game exe in its folder, takes pictures and ends it.
# -Steps 300,600: racers2.exe saves the pictures itself after so many physics steps of a race and ends after the last one. The window
# stays behind the others, without the focus, so that one can go on working.
# -Shots 5,12: after so many seconds from the screen, for the original exe. This puts the window in front.
#   pwsh tools/run.ps1 -Exe build/play/racers2.exe -Shots 5,12 -Out build/shots [-GameArgs "/windowed","/width","800"]
param([string]$Exe, [string]$Shots = "", [string]$Steps = "", [string]$Out = "build/shots", [string[]]$GameArgs = @("/windowed"))
Add-Type -AssemblyName System.Drawing
Add-Type @"
using System; using System.Runtime.InteropServices;
public static class Win {
  public struct RECT { public int L, T, R, B; }
  public struct POINT { public int X, Y; }
  [DllImport("user32.dll")] public static extern bool GetClientRect(IntPtr h, out RECT r);
  [DllImport("user32.dll")] public static extern bool ClientToScreen(IntPtr h, ref POINT p);
  [DllImport("user32.dll")] public static extern bool SetWindowPos(IntPtr h, IntPtr after, int x, int y, int w, int t, uint flags);
  [DllImport("user32.dll")] public static extern IntPtr GetForegroundWindow();
  [DllImport("user32.dll")] public static extern bool SetProcessDPIAware();
}
"@
[void][Win]::SetProcessDPIAware()
New-Item -ItemType Directory -Force $Out | Out-Null
$path = (Resolve-Path $Exe).Path
(Get-Process -Id $PID).PriorityClass = "BelowNormal"      # the game inherits it
if ($Steps) {
    $folder = Split-Path $path
    Remove-Item "$folder/picture_*.bmp"
    if ($GameArgs -notcontains "/steps") { $GameArgs += "/steps", (10 + [int]($Steps -split ",")[-1]) }
    if ($GameArgs -notcontains "/statehash") { $GameArgs += "/statehash", "state.txt" }
    $p = Start-Process $path -ArgumentList ($GameArgs + "/background", "/pictures", $Steps) -WorkingDirectory $folder -PassThru
    [void]$p.Handle
    # However slow a busy computer is: it is stopped only if it has not got any further for 100 s.
    $hashes = Join-Path $folder $GameArgs[[array]::IndexOf($GameArgs, "/statehash") + 1]
    do { $before = (Get-Item $hashes -ErrorAction Ignore).Length; $ended = $p.WaitForExit(100000) }
    while (-not $ended -and (Get-Item $hashes -ErrorAction Ignore).Length -ne $before)
    if ($ended) { "ended, exit code 0x{0:x8}" -f $p.ExitCode; if ($p.ExitCode -eq 3) { "PICTURES MISSING: nothing was drawn (screen locked, another program in full screen?)" } } else { $p.Kill(); "stopped: no progress for 100 s" }
    foreach ($file in Get-ChildItem "$folder/picture_*.bmp") {
        $b = [Drawing.Image]::FromFile($file.FullName)
        $b.Save((Join-Path (Resolve-Path $Out) "$($file.BaseName).png"), [Drawing.Imaging.ImageFormat]::Png)
        "$($file.BaseName).png $($b.Width)x$($b.Height)"; $b.Dispose()
    }
    exit $p.ExitCode
}
$p = Start-Process $path -ArgumentList $GameArgs -WorkingDirectory (Split-Path $path) -PassThru
[void]$p.Handle      # keeps the exit code readable
$clock = [Diagnostics.Stopwatch]::StartNew()
foreach ($s in $Shots -split "," | ForEach-Object { [double]$_ }) {
    while ($clock.Elapsed.TotalSeconds -lt $s -and -not $p.HasExited) { Start-Sleep -Milliseconds 100 }
    if ($p.HasExited) { break }
    $p.Refresh()
    $h = $p.MainWindowHandle
    $r = New-Object Win+RECT
    if ($h -eq 0 -or -not [Win]::GetClientRect($h, [ref]$r) -or $r.R -eq 0) { "$s s: no window"; continue }
    # In front of the others without the focus.
    [void][Win]::SetWindowPos($h, [IntPtr](-1), 0, 0, 0, 0, 0x4013)
    Start-Sleep -Milliseconds 300
    $o = New-Object Win+POINT
    [void][Win]::ClientToScreen($h, [ref]$o)
    $b = New-Object Drawing.Bitmap $r.R, $r.B
    $g = [Drawing.Graphics]::FromImage($b)
    $g.CopyFromScreen($o.X, $o.Y, 0, 0, $b.Size)
    $b.Save((Join-Path (Resolve-Path $Out) "$s.png")); $g.Dispose()
    "$s s: '$($p.MainWindowTitle)' $($b.Width)x$($b.Height), $([int]($p.WorkingSet64/1MB)) MB, responding $($p.Responding), has the focus $([Win]::GetForegroundWindow() -eq $h)"
}
if ($p.HasExited) { "ended after {0:n1} s, exit code 0x{1:x8}" -f $clock.Elapsed.TotalSeconds, $p.ExitCode }
else { $p.Kill(); "stopped" }
