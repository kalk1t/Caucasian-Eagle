# The towers' test (CAUCASIAN_EAGLE_DEMO=18): runs the staged game unattended. At each tower she is put before its door,
# walks in, to its stair's foot and up it as a player does (W held: the stair turns her round), and out to its top (its
# top doorway's balcony, the frost tower's deck, the fire tower's top room); the first of each style she also walks back
# down and out of its door (EaglesAscentGame.h: TowerTest). Pictures (BMP) at the door, on the stair, at the top floor,
# at the top and out again in -Out.
# Prints tower.tsv (each tower's seconds in, up, out and down, how high it climbed, how often the camera was outside the
# shaft and how often its near plane cut the stair, with how far under the top she was then), which ends with TOWER_PASS or
# TOWER_FAIL. Its settings are in a folder of its own
# (%LOCALAPPDATA%\CaucasianEagle-test, removed after).
#   tools\tower-test.ps1 [-Out <folder>] [-Towers all|<n>,<n>,...]
param([string]$Out = (Join-Path $env:TEMP 'caucasian-eagle-towers'), [string]$Towers = 'all')
$ErrorActionPreference = 'Stop'
$repo = Split-Path -Parent $PSScriptRoot
$exe = Join-Path $repo 'build\stage\CaucasianEagle\CaucasianEagle.exe'
if (-not (Test-Path $exe)) { throw "Not staged: $exe (tools\build.ps1)" }
New-Item -ItemType Directory -Force $Out | Out-Null
Get-ChildItem $Out -File -ErrorAction SilentlyContinue | Remove-Item -Force
$table = Join-Path $Out 'tower.tsv'
$names = 'CAUCASIAN_EAGLE_DEMO', 'CAUCASIAN_EAGLE_MAP_LOG', 'CAUCASIAN_EAGLE_USER_FOLDER', 'CAUCASIAN_EAGLE_TOUR_SHOTS', 'CAUCASIAN_EAGLE_TOWERS'
$env:CAUCASIAN_EAGLE_DEMO = '18'
$env:CAUCASIAN_EAGLE_MAP_LOG = Join-Path $Out 'evidence.tsv'
$env:CAUCASIAN_EAGLE_USER_FOLDER = 'CaucasianEagle-test'
$env:CAUCASIAN_EAGLE_TOUR_SHOTS = $Out
$env:CAUCASIAN_EAGLE_TOWERS = $Towers
try { $game = Start-Process -FilePath $exe -WorkingDirectory (Split-Path $exe) -PassThru }
finally { $names | ForEach-Object { Remove-Item "env:$_" -ErrorAction SilentlyContinue } }
$deadline = (Get-Date).AddMinutes(30)
while (-not $game.HasExited -and (Get-Date) -lt $deadline) { Start-Sleep -Milliseconds 250 }
if (-not $game.HasExited) { "The test ran past 30 minutes; the game is left running (pid $($game.Id))."; exit 3 }
$own = Join-Path $env:LOCALAPPDATA 'CaucasianEagle-test'
if (Test-Path $own) { Remove-Item -Recurse -Force $own }
if (Test-Path $table) { Get-Content $table } else { 'No tower.tsv: the test did not start.' }
"evidence in $Out"
exit $game.ExitCode
