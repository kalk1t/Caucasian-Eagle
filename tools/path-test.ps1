# The walk paths' test (CAUCASIAN_EAGLE_DEMO=20): runs the staged game unattended. For each walk path between the rings it
# first looks for its collision under every point of its line (walkable ground within a metre of its surface); then she is
# put on its lower ring at its foot, walks up it to the upper ring as a player does (W held, Shift where it runs on
# straight) and down it again to where she began (EaglesAscentGame.h: PathTest). A path whose line joins another's on the
# way (a branch) is walked on along that one to the upper ring.
# Prints path.tsv (each way's seconds, metres, climb, the most she was off its line and under its surface, her seconds in
# the air, its collision found), which ends with PATH_PASS or PATH_FAIL. Pictures (BMP) at each foot and head, low, at a
# bend and high on the first path of each pair of rings, and with the HUD: the mountain in 3D and the detailed map over the
# first path tested, and the whole map. Its settings are in a folder of its own (%LOCALAPPDATA%\CaucasianEagle-test,
# removed after).
#   tools\path-test.ps1 [-Out <folder>] [-Paths all|<n>,<n>,...] [-UpOnly] [-Minutes <n>]
param([string]$Out = (Join-Path $env:TEMP 'caucasian-eagle-paths'), [string]$Paths = 'all', [switch]$UpOnly, [int]$Minutes = 150)
$ErrorActionPreference = 'Stop'
$repo = Split-Path -Parent $PSScriptRoot
$exe = Join-Path $repo 'build\stage\CaucasianEagle\CaucasianEagle.exe'
if (-not (Test-Path $exe)) { throw "Not staged: $exe (tools\build.ps1)" }
New-Item -ItemType Directory -Force $Out | Out-Null
Get-ChildItem $Out -File -ErrorAction SilentlyContinue | Remove-Item -Force
$table = Join-Path $Out 'path.tsv'
$names = 'CAUCASIAN_EAGLE_DEMO', 'CAUCASIAN_EAGLE_MAP_LOG', 'CAUCASIAN_EAGLE_USER_FOLDER', 'CAUCASIAN_EAGLE_TOUR_SHOTS', 'CAUCASIAN_EAGLE_PATHS',
         'CAUCASIAN_EAGLE_PATHS_DOWN'
$own = Join-Path $env:LOCALAPPDATA 'CaucasianEagle-test'
$env:CAUCASIAN_EAGLE_DEMO = '20'
$env:CAUCASIAN_EAGLE_MAP_LOG = Join-Path $Out 'evidence.tsv'
$env:CAUCASIAN_EAGLE_USER_FOLDER = 'CaucasianEagle-test'
$env:CAUCASIAN_EAGLE_TOUR_SHOTS = $Out
$env:CAUCASIAN_EAGLE_PATHS = $Paths
if ($UpOnly) { $env:CAUCASIAN_EAGLE_PATHS_DOWN = '0' }
try { $game = Start-Process -FilePath $exe -WorkingDirectory (Split-Path $exe) -PassThru }
finally { $names | ForEach-Object { Remove-Item "env:$_" -ErrorAction SilentlyContinue } }
$deadline = (Get-Date).AddMinutes($Minutes)
while (-not $game.HasExited -and (Get-Date) -lt $deadline) { Start-Sleep -Milliseconds 250 }
if (-not $game.HasExited) { "The test ran past $Minutes minutes; the game is left running (pid $($game.Id))."; exit 3 }
if (Test-Path $own) { Remove-Item -Recurse -Force $own }
if (Test-Path $table) { Get-Content $table } else { 'No path.tsv: the test did not start.' }
"evidence in $Out"
exit $game.ExitCode
