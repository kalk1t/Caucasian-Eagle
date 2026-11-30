# The camera's lock's test (0.5.6; CAUCASIAN_EAGLE_DEMO=19): runs the staged game unattended, on the way near its start,
# played as a player plays, the mouse too (EaglesAscentGame.h: LockTest). Free, as ever: D turns her and the view stays;
# the mouse turns the view and she stays. Locked: the view comes round behind her back, its height left alone; the
# mouse turns her and the view together; A turns her half round and the view goes with her; W and the mouse, she goes
# where it turns her; the mouse during a move of hers: she faces where the view looks as it ends; in flight the same;
# on her horse at its first stable the mouse turns it, and D, the view with it. Free again: as at first.
# Prints lock.tsv (what she and the view turned by in each step, rad; how far off her back the view was), which ends
# with LOCK_PASS or LOCK_FAIL. With -Shots: two pictures, the game's own frames with its HUD in them (PNG in -Out):
# lock_1_free (the view where the mouse left it, off her back) and lock_2_locked (on her back).
# Its settings and its save are in a folder of its own (%LOCALAPPDATA%\CaucasianEagle-test, removed after).
#   tools\lock-test.ps1 [-Out <folder>] [-Shots]
param([string]$Out = (Join-Path $env:TEMP 'caucasian-eagle-lock'), [switch]$Shots)
$ErrorActionPreference = 'Stop'
$repo = Split-Path -Parent $PSScriptRoot
$exe = Join-Path $repo 'build\stage\CaucasianEagle\CaucasianEagle.exe'
if (-not (Test-Path $exe)) { throw "Not staged: $exe (tools\build.ps1)" }
if (Get-Process CaucasianEagle -ErrorAction SilentlyContinue) { throw 'The game is running. Close it first.' }
New-Item -ItemType Directory -Force $Out | Out-Null
Get-ChildItem $Out -File -ErrorAction SilentlyContinue | Remove-Item -Force
$table = Join-Path $Out 'lock.tsv'
$names = 'CAUCASIAN_EAGLE_DEMO', 'CAUCASIAN_EAGLE_MAP_LOG', 'CAUCASIAN_EAGLE_USER_FOLDER', 'CAUCASIAN_EAGLE_TOUR_SHOTS'
$env:CAUCASIAN_EAGLE_DEMO = '19'
$env:CAUCASIAN_EAGLE_MAP_LOG = Join-Path $Out 'evidence.tsv'
$env:CAUCASIAN_EAGLE_USER_FOLDER = 'CaucasianEagle-test'
if ($Shots) { $env:CAUCASIAN_EAGLE_TOUR_SHOTS = $Out }
try { $game = Start-Process -FilePath $exe -WorkingDirectory (Split-Path $exe) -PassThru }
finally { $names | ForEach-Object { Remove-Item "env:$_" -ErrorAction SilentlyContinue } }
$deadline = (Get-Date).AddMinutes(5)
while (-not $game.HasExited -and (Get-Date) -lt $deadline) { Start-Sleep -Milliseconds 250 }
if (-not $game.HasExited) { "The test ran past 5 minutes; the game is left running (pid $($game.Id))."; exit 3 }
$own = Join-Path $env:LOCALAPPDATA 'CaucasianEagle-test'
if (Test-Path $own) { Remove-Item -Recurse -Force $own }
Add-Type -AssemblyName System.Drawing
Get-ChildItem $Out -Filter *.bmp | ForEach-Object {
    $img = [System.Drawing.Image]::FromFile($_.FullName)
    $img.Save([IO.Path]::ChangeExtension($_.FullName, '.png'), [System.Drawing.Imaging.ImageFormat]::Png); $img.Dispose()
    Remove-Item $_.FullName -Force
}
if (Test-Path $table) { Get-Content $table } else { 'No lock.tsv: the test did not start.' }
"evidence in $Out"
exit $game.ExitCode
