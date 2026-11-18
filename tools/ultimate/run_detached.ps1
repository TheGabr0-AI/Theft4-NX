# Theft4-NX (U19; docs/switch-port/run-protocol.md "Dalla U19"): runs a cmd command line detached from Claude Code, with a
# memory watchdog. Launch it through WMI so no shell reaper can end the build:
#   Invoke-CimMethod -ClassName Win32_Process -MethodName Create -Arguments @{ CommandLine = 'powershell -NoProfile
#     -ExecutionPolicy Bypass -File tools\ultimate\run_detached.ps1 -Name <tag> -Cmd "<cmd /c line>" [-OutDir <folder>]' }
# Writes <OutDir>\<tag>.log, <tag>.mem.log (free RAM, available commit, compilers' memory every 5 s) and <tag>.done. Stops
# the command's tree if the available commit stays under 700 MB for 15 s (objects kept: ninja redoes the one cut short).
# TMP/TEMP go to -TmpDir (default D:\theft4-tmp\build-tmp). Deletes nothing.
param(
  [Parameter(Mandatory = $true)][string]$Cmd,
  [Parameter(Mandatory = $true)][string]$Name,
  [string]$OutDir = '',
  [string]$TmpDir = 'D:\theft4-tmp\build-tmp'
)
$repo = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
if (-not $OutDir) { $OutDir = Join-Path $repo 'out\builds' }
New-Item -ItemType Directory -Force $OutDir, $TmpDir | Out-Null
$log = Join-Path $OutDir "$Name.log"; $mem = Join-Path $OutDir "$Name.mem.log"; $done = Join-Path $OutDir "$Name.done"
Remove-Item $done -ErrorAction SilentlyContinue
$env:TMP = $TmpDir; $env:TEMP = $TmpDir
$env:PATH = "$env:PATH;C:\devkitPro\msys2\usr\bin"  # git last, never in front of MSVC/CMake
$p = Start-Process "$env:SystemRoot\System32\cmd.exe" -ArgumentList "/c $Cmd > `"$log`" 2>&1" -PassThru -WindowStyle Hidden -WorkingDirectory $repo
$null = $p.Handle  # keeps the handle so ExitCode is readable after exit
"time,freeRAM_MB,availCommit_MB,compilers_ws_MB,compilers_private_MB,step" | Out-File $mem -Encoding utf8
$low = 0; $peak = 0; $minCommit = 1e9; $killed = $false
while (-not $p.HasExited) {
  $os = Get-CimInstance Win32_OperatingSystem
  $free = [int]($os.FreePhysicalMemory / 1KB); $commit = [int]($os.FreeVirtualMemory / 1KB)
  $cc = @(Get-Process cc1plus, clang++, clang, clang-cl, lld-link, ld -ErrorAction SilentlyContinue)
  $ws = [int](($cc | Measure-Object WorkingSet64 -Sum).Sum / 1MB)
  $pv = [int](($cc | Measure-Object PrivateMemorySize64 -Sum).Sum / 1MB)
  if ($pv -gt $peak) { $peak = $pv }
  if ($commit -lt $minCommit) { $minCommit = $commit }
  $step = ''
  try { $step = (Get-Content $log -Tail 40 -ErrorAction Stop | Select-String '^\[\d+/\d+\]' | Select-Object -Last 1).Line } catch {}
  if ($step -and $step.Length -gt 160) { $step = $step.Substring(0, 160) }
  "{0:HH:mm:ss},{1},{2},{3},{4},{5}" -f (Get-Date), $free, $commit, $ws, $pv, $step | Out-File $mem -Append -Encoding utf8
  if ($commit -lt 700) { $low++ } else { $low = 0 }
  if ($low -ge 3) {
    "WATCHDOG: available commit under 700 MB for 15 s, stopping the command's tree (objects kept)" | Out-File $mem -Append -Encoding utf8
    taskkill /PID $p.Id /T /F | Out-File $mem -Append -Encoding utf8
    $killed = $true; break
  }
  Start-Sleep -Seconds 5
}
$p.WaitForExit()
"END exit=$($p.ExitCode) killed=$killed peak_compilers_private_MB=$peak min_avail_commit_MB=$minCommit" | Out-File $mem -Append -Encoding utf8
"exit=$($p.ExitCode) killed=$killed" | Out-File $done -Encoding utf8
