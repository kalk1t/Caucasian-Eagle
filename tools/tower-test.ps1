# The towers' test (CAUCASIAN_EAGLE_DEMO=18): runs the staged game unattended. At each tower she is put before its door,
# walks in, to its stair's foot and up it as a player does (W held: the stair turns her round), and out to its top (its
# top doorway's balcony, the frost tower's deck, the fire tower's top room); the first of each style she also walks back
# down and out of its door (EaglesAscentGame.h: TowerTest). Pictures (BMP) at the door, on the stair, at the top floor,
# at the top and out again in -Out.
# Prints tower.tsv (each tower's seconds in, up, out and down, how high it climbed, how often the camera was outside the
# shaft and how often its near plane cut the stair, with how far under the top she was then), which ends with TOWER_PASS or
# TOWER_FAIL. Its settings are in a folder of its own
# (%LOCALAPPDATA%\CaucasianEagle-test, removed after).
#   tools\tower-test.ps1 [-Out <folder>] [-Towers all|<n>,<n>,...] [-Frames] [-Film <n>] [-Settings <file>]
#     -Frames: every frame in a tower in tower_frames.tsv (its time, her, the camera, whether its near plane cut the stair),
#       held to the settings' frame limit as a player's game is (CAUCASIAN_EAGLE_FRAME_LIMIT=-1).
#     -Film <n>: a picture every n frames up, on and down the first tower of each style, and of every frame whose near
#       plane cuts the stair (BMP, the world as drawn).
#     -Settings <file>: the run starts with a copy of that settings file (PlayerPreferences.ini), its window and limits.
param([string]$Out = (Join-Path $env:TEMP 'caucasian-eagle-towers'), [string]$Towers = 'all', [switch]$Frames, [int]$Film = 0,
      [string]$Settings = '')
$ErrorActionPreference = 'Stop'
$repo = Split-Path -Parent $PSScriptRoot
$exe = Join-Path $repo 'build\stage\CaucasianEagle\CaucasianEagle.exe'
if (-not (Test-Path $exe)) { throw "Not staged: $exe (tools\build.ps1)" }
New-Item -ItemType Directory -Force $Out | Out-Null
Get-ChildItem $Out -File -ErrorAction SilentlyContinue | Remove-Item -Force
$table = Join-Path $Out 'tower.tsv'
$names = 'CAUCASIAN_EAGLE_DEMO', 'CAUCASIAN_EAGLE_MAP_LOG', 'CAUCASIAN_EAGLE_USER_FOLDER', 'CAUCASIAN_EAGLE_TOUR_SHOTS', 'CAUCASIAN_EAGLE_TOWERS',
         'CAUCASIAN_EAGLE_TOWER_FRAMES', 'CAUCASIAN_EAGLE_FRAME_LIMIT', 'CAUCASIAN_EAGLE_TOWER_FILM'
$own = Join-Path $env:LOCALAPPDATA 'CaucasianEagle-test'
if ($Settings) {
    if (-not (Test-Path $Settings)) { throw "No settings file: $Settings" }
    New-Item -ItemType Directory -Force $own | Out-Null
    Copy-Item $Settings (Join-Path $own 'PlayerPreferences.ini') -Force
}
$env:CAUCASIAN_EAGLE_DEMO = '18'
$env:CAUCASIAN_EAGLE_MAP_LOG = Join-Path $Out 'evidence.tsv'
$env:CAUCASIAN_EAGLE_USER_FOLDER = 'CaucasianEagle-test'
$env:CAUCASIAN_EAGLE_TOUR_SHOTS = $Out
$env:CAUCASIAN_EAGLE_TOWERS = $Towers
if ($Frames) { $env:CAUCASIAN_EAGLE_TOWER_FRAMES = '1'; $env:CAUCASIAN_EAGLE_FRAME_LIMIT = '-1' }
if ($Film -gt 0) { $env:CAUCASIAN_EAGLE_TOWER_FILM = "$Film" }
try { $game = Start-Process -FilePath $exe -WorkingDirectory (Split-Path $exe) -PassThru }
finally { $names | ForEach-Object { Remove-Item "env:$_" -ErrorAction SilentlyContinue } }
$deadline = (Get-Date).AddMinutes(30)
while (-not $game.HasExited -and (Get-Date) -lt $deadline) { Start-Sleep -Milliseconds 250 }
if (-not $game.HasExited) { "The test ran past 30 minutes; the game is left running (pid $($game.Id))."; exit 3 }
if (Test-Path $own) { Remove-Item -Recurse -Force $own }
if (Test-Path $table) { Get-Content $table } else { 'No tower.tsv: the test did not start.' }
"evidence in $Out"
exit $game.ExitCode
