# The radar's and her pin's test (0.5.6; CAUCASIAN_EAGLE_DEMO=21): runs the staged game unattended, on the way near its
# start, played as a player plays, the mouse too (EaglesAscentGame.h: RadarTest). The radar as she plays (the picture,
# the way's line, turned with the view, 100 m round her). M: a double click on the land puts her pin under the pointer,
# on the land; on her pin, takes it off. Tab: on the detailed map the same, to the metre; two presses too slow or too
# far apart, or off the picture, put none. Then as she plays: the view toward her pin, it is straight up the glass; a
# quarter turn to the right, at its left; with the north up, where the north and the east put it; far off, an
# arrowhead on the rim toward it; on her wings the radar shows 200 m; at her pin, it is taken off; in an Eagle Nest,
# its sign in the glass.
# Prints radar.tsv (each step's numbers), which ends with RADAR_PASS or RADAR_FAIL. With -Shots: ten pictures, the
# game's own frames with its HUD in them (PNG in -Out): radar_1_play .. radar_10_in_a_nest.
# Its settings and its save are in a folder of its own (%LOCALAPPDATA%\CaucasianEagle-test, removed after); -Settings:
# a copy of that settings file is its own (another window size or interface scale: the radar as large as they make it).
#   tools\radar-test.ps1 [-Out <folder>] [-Shots] [-Settings <PlayerPreferences.ini>]
param([string]$Out = (Join-Path $env:TEMP 'caucasian-eagle-radar'), [switch]$Shots, [string]$Settings = '')
$ErrorActionPreference = 'Stop'
$repo = Split-Path -Parent $PSScriptRoot
$exe = Join-Path $repo 'build\stage\CaucasianEagle\CaucasianEagle.exe'
if (-not (Test-Path $exe)) { throw "Not staged: $exe (tools\build.ps1)" }
if (Get-Process CaucasianEagle -ErrorAction SilentlyContinue) { throw 'The game is running. Close it first.' }
New-Item -ItemType Directory -Force $Out | Out-Null
Get-ChildItem $Out -File -ErrorAction SilentlyContinue | Remove-Item -Force
$table = Join-Path $Out 'radar.tsv'
$own = Join-Path $env:LOCALAPPDATA 'CaucasianEagle-test'
if (Test-Path $own) { Remove-Item -Recurse -Force $own }
if ($Settings) {
    if (-not (Test-Path $Settings)) { throw "No such settings file: $Settings" }
    New-Item -ItemType Directory -Force $own | Out-Null
    Copy-Item $Settings (Join-Path $own 'PlayerPreferences.ini') -Force
}
$names = 'CAUCASIAN_EAGLE_DEMO', 'CAUCASIAN_EAGLE_MAP_LOG', 'CAUCASIAN_EAGLE_USER_FOLDER', 'CAUCASIAN_EAGLE_TOUR_SHOTS'
$env:CAUCASIAN_EAGLE_DEMO = '21'
$env:CAUCASIAN_EAGLE_MAP_LOG = Join-Path $Out 'evidence.tsv'
$env:CAUCASIAN_EAGLE_USER_FOLDER = 'CaucasianEagle-test'
if ($Shots) { $env:CAUCASIAN_EAGLE_TOUR_SHOTS = $Out }
try { $game = Start-Process -FilePath $exe -WorkingDirectory (Split-Path $exe) -PassThru }
finally { $names | ForEach-Object { Remove-Item "env:$_" -ErrorAction SilentlyContinue } }
$deadline = (Get-Date).AddMinutes(5)
while (-not $game.HasExited -and (Get-Date) -lt $deadline) { Start-Sleep -Milliseconds 250 }
if (-not $game.HasExited) { "The test ran past 5 minutes; the game is left running (pid $($game.Id))."; exit 3 }
if (Test-Path $own) { Remove-Item -Recurse -Force $own }
Add-Type -AssemblyName System.Drawing
Get-ChildItem $Out -Filter *.bmp | ForEach-Object {
    $img = [System.Drawing.Image]::FromFile($_.FullName)
    $img.Save([IO.Path]::ChangeExtension($_.FullName, '.png'), [System.Drawing.Imaging.ImageFormat]::Png); $img.Dispose()
    Remove-Item $_.FullName -Force
}
if (Test-Path $table) { Get-Content $table } else { 'No radar.tsv: the test did not start.' }
"evidence in $Out"
exit $game.ExitCode
