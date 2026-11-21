# Theft4-NX regression: a PC smoke run of renut.exe (D3D12). The game boots into its intro and first gameplay by
# itself (no input); after -Seconds the process is stopped, its new log copied to out\regress\pc-smoke\<Name>\renut.log
# (and the PNG captures moved there with -CaptureEvery), then, with -Ref, renderer_log_check.py compares it.
# Pattern of out\u24\pc_depth_ab.ps1. Deletes nothing (an old capturas\ folder is renamed).
#   powershell -ExecutionPolicy Bypass -File tools\regress\pc_smoke.ps1 [-Name x] [-Seconds 120] [-CaptureEvery 15]
#       [-Extra '--sasrt_renut_depth_restore=false','--key=value'] [-Ref out\u24\pc-restore-on\renut.log]
#       [-NoSwitchDefaults]   (by default gta4_switch_defaults.toml's keys are passed: the PC reads no such toml)
param(
  [string]$Name = ('smoke-' + (Get-Date -Format 'yyyyMMdd-HHmmss')),
  [int]$Seconds = 120,
  [string[]]$Extra = @(),
  [int]$CaptureEvery = 0,
  [string]$Ref = '',
  [switch]$NoSwitchDefaults
)
$ErrorActionPreference = 'Continue'
$repo = 'C:\dev\Theft4-NX-clean'
$exeDir = "$repo\ultimate\app\out\pc"
$data = '"--game_data_root=D:\Mod Switch\gta4\Grand Theft Auto IV (Europe) (En,Fr,De,Es,It)"'
if (-not (Test-Path "$exeDir\renut.exe")) { "FAIL: $exeDir\renut.exe not found (build the PC target first)"; exit 1 }
$exe = Get-Item "$exeDir\renut.exe"
$out = "$repo\out\regress\pc-smoke\$Name"
New-Item -ItemType Directory -Force $out | Out-Null
$common = @('--banjo_hot_guard_calls=0', '--banjo_hot_guard_period=0')
# The PC exe reads no gta4_switch_defaults.toml (its log: "No config file ... defaults"): without these it runs the
# C++ defaults (e.g. sasrt_renut_depth_restore false since port 202), not GTA IV's. Its top-level keys are passed as
# --key=value, except the Switch-only ones; -NoSwitchDefaults runs the bare C++ defaults.
$switchOnly = @('renut_gpu_backend', 'banjo_renderer', 'banjo_forwarder_program_id', 'banjo_system_core', 'banjo_display_sync',
  'banjo_hot_guard_calls', 'banjo_hot_guard_period')
if (-not $NoSwitchDefaults) {
  foreach ($line in Get-Content "$repo\ultimate\app\gta4_switch_defaults.toml") {
    if ($line -match '^\s*\[') { break }  # top-level keys only
    if ($line -match '^\s*([A-Za-z0-9_]+)\s*=\s*("([^"]*)"|[^#\s]+)') {
      $v = if ($Matches[3] -ne $null) { $Matches[3] } else { $Matches[2] }
      if ($switchOnly -notcontains $Matches[1]) { $common += "--$($Matches[1])=$v" }
    }
  }
}
if ($CaptureEvery -gt 0) { $common += @("--nfsmw_captura_cada_s=$CaptureEvery", "--nfsmw_captura_max=$([int]($Seconds / $CaptureEvery))") }
$cap = "$exeDir\capturas"
if (Test-Path $cap) { Rename-Item $cap ('capturas-old-' + (Get-Date -Format 'HHmmss')) }
$before = @(Get-ChildItem "$exeDir\logs\renut_*.log" -ErrorAction SilentlyContinue | ForEach-Object Name)
"pc_smoke $Name : renut.exe of $($exe.LastWriteTime), $Seconds s, args $(($Extra + $common) -join ' ')"
$p = Start-Process $exe.FullName -ArgumentList ($Extra + $common + $data) -WorkingDirectory $exeDir -PassThru
Start-Sleep $Seconds
$p.Refresh()
$exited = $p.HasExited
if (-not $exited) { Stop-Process -Id $p.Id -Force; Start-Sleep 3 }
$log = Get-ChildItem "$exeDir\logs\renut_*.log" -ErrorAction SilentlyContinue | Where-Object { $before -notcontains $_.Name } |
  Sort-Object LastWriteTime | Select-Object -Last 1
if (-not $log) { "FAIL: no new renut_*.log in $exeDir\logs (exited early: $exited)"; exit 1 }
Copy-Item $log.FullName "$out\renut.log" -Force
if (Test-Path $cap) { Move-Item "$cap\*" $out -Force }
"log $($log.Name) -> $out\renut.log; exited early: $exited (exit code $(if ($exited) { $p.ExitCode } else { 'n/a, stopped' })); captures $(@(Get-ChildItem $out -Filter *.png).Count)"
if ($exited) { "WARN: the game exited before $Seconds s (a crash?)" }
if ($Ref) {
  & 'D:\Python\python.exe' "$repo\tools\regress\renderer_log_check.py" --ref $Ref --new "$out\renut.log"
  exit $LASTEXITCODE
}
exit 0
