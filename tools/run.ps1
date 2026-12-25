# Starts a game exe in its folder, takes pictures of its window and ends it.
#   pwsh tools/run.ps1 -Exe build/play/racers2.exe -Shots 5,12 -Out build/shots [-GameArgs "/windowed","/width","800"]
param([string]$Exe, [string]$Shots = "10", [string]$Out = "build/shots", [string[]]$GameArgs = @("/windowed"))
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
