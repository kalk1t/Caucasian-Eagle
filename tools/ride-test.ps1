# Her horses' test on the rings (0.5.4, CAUCASIAN_EAGLE_DEMO=16): runs the staged game unattended. On each ring she is
# put by its horse at its first stable and takes it (G); rides it from the stable's yard onto its way and on, 5.5 m off
# its way on the longest open run of its side short of its first gap (30 m at least; all but its last 12 m, 48 m at
# most), back on its way and 40 m more; at each of the ring's gaps it is put 55 m short
# and ridden at it, leaping it (Space), but at the second gap first without Space, where it must go over its brink and
# fall into it (2026-11-29; before, it had to stop there), she gets down, it must wait there, and she leaps that gap; then
# it is put 60 m before the ring's last stable, ridden on (it must stop there, its ring's end) and given back (G). Each
# ring must break a jar under its hooves and keep within 2.6 m of the ring's middle once on it, but where it is ridden off
# it (EaglesAscentGame.cpp: RideTest).
# Prints ride.tsv, which ends with RIDE_PASS or RIDE_FAIL. Its settings are in a folder of its own
# (%LOCALAPPDATA%\CaucasianEagle-test, removed after), its save beside its evidence.
# -Shots: pictures of the game's window, its HUD too, into the folder: G's prompt by each ring's horse and on it at its
# last stable (<ring>_1_by_its_horse.png, <ring>_2_at_its_last_stable.png; the game waits for each).
#   tools\ride-test.ps1 [-Out <folder>] [-Shots]
param([string]$Out = (Join-Path $env:TEMP 'caucasian-eagle-ride'), [switch]$Shots)
$ErrorActionPreference = 'Stop'
$repo = Split-Path -Parent $PSScriptRoot
$exe = Join-Path $repo 'build\stage\CaucasianEagle\CaucasianEagle.exe'
if (-not (Test-Path $exe)) { throw "Not staged: $exe (tools\build.ps1)" }
New-Item -ItemType Directory -Force $Out | Out-Null
$Out = (Resolve-Path $Out).Path
Get-ChildItem $Out -File -ErrorAction SilentlyContinue | Remove-Item -Force
$table = Join-Path $Out 'ride.tsv'
$names = 'CAUCASIAN_EAGLE_DEMO', 'CAUCASIAN_EAGLE_MAP_LOG', 'CAUCASIAN_EAGLE_USER_FOLDER', 'CAUCASIAN_EAGLE_RIDE_SHOTS'
$env:CAUCASIAN_EAGLE_DEMO = '16'
$env:CAUCASIAN_EAGLE_MAP_LOG = Join-Path $Out 'evidence.tsv'
$env:CAUCASIAN_EAGLE_USER_FOLDER = 'CaucasianEagle-test'
if ($Shots) { $env:CAUCASIAN_EAGLE_RIDE_SHOTS = $Out }
try { $game = Start-Process -FilePath $exe -WorkingDirectory (Split-Path $exe) -PassThru }
finally { $names | ForEach-Object { Remove-Item "env:$_" -ErrorAction SilentlyContinue } }
$deadline = (Get-Date).AddMinutes(15)
$ask = Join-Path $Out 'want.txt'
$grab = Join-Path $PSScriptRoot 'release\Save-GameWindow.ps1'
while (-not $game.HasExited -and (Get-Date) -lt $deadline) {
    if ($Shots -and (Test-Path $ask)) {
        # (the game asks for a picture and waits: its window only, by PrintWindow, then the ask removed)
        $name = ([string](Get-Content $ask -Raw)).Trim()
        if ($name) { & powershell -NoProfile -ExecutionPolicy Bypass -File $grab -ProcessId $game.Id -Out (Join-Path $Out "$name.png") | Out-Null }
        Remove-Item $ask -Force -ErrorAction SilentlyContinue
    }
    Start-Sleep -Milliseconds 100
}
if (-not $game.HasExited) { "The test ran past 15 minutes; the game is left running (pid $($game.Id))."; exit 3 }
$own = Join-Path $env:LOCALAPPDATA 'CaucasianEagle-test'
if (Test-Path $own) { Remove-Item -Recurse -Force $own }
if (Test-Path $table) { Get-Content $table } else { 'No ride.tsv: the test did not start.' }
"evidence in $Out"
exit $game.ExitCode
