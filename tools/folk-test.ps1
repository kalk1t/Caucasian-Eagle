# The cliff cities' townspeople's test (CAUCASIAN_EAGLE_DEMO=17): runs the staged game unattended. In each city she stands
# by the foot of its first stairway and every one of its people is watched for 14 s (on the walkable ground, in no house,
# its moves changing, the carriers and the head walking); then she stands on a terrace; then before one at its place, who
# must turn to her; then three of them are pictured near (EaglesAscentGame.h: FolkTest). Pictures (BMP) of each city's
# street, terrace, greeting and those three in -Out.
# Prints folk.tsv, which ends with FOLK_PASS or FOLK_FAIL. Its settings are in a folder of its own
# (%LOCALAPPDATA%\CaucasianEagle-test, removed after).
#   tools\folk-test.ps1 [-Out <folder>]
param([string]$Out = (Join-Path $env:TEMP 'caucasian-eagle-folk'))
$ErrorActionPreference = 'Stop'
$repo = Split-Path -Parent $PSScriptRoot
$exe = Join-Path $repo 'build\stage\CaucasianEagle\CaucasianEagle.exe'
if (-not (Test-Path $exe)) { throw "Not staged: $exe (tools\build.ps1)" }
New-Item -ItemType Directory -Force $Out | Out-Null
Get-ChildItem $Out -File -ErrorAction SilentlyContinue | Remove-Item -Force
$table = Join-Path $Out 'folk.tsv'
$names = 'CAUCASIAN_EAGLE_DEMO', 'CAUCASIAN_EAGLE_MAP_LOG', 'CAUCASIAN_EAGLE_USER_FOLDER', 'CAUCASIAN_EAGLE_TOUR_SHOTS'
$env:CAUCASIAN_EAGLE_DEMO = '17'
$env:CAUCASIAN_EAGLE_MAP_LOG = Join-Path $Out 'evidence.tsv'
$env:CAUCASIAN_EAGLE_USER_FOLDER = 'CaucasianEagle-test'
$env:CAUCASIAN_EAGLE_TOUR_SHOTS = $Out
try { $game = Start-Process -FilePath $exe -WorkingDirectory (Split-Path $exe) -PassThru }
finally { $names | ForEach-Object { Remove-Item "env:$_" -ErrorAction SilentlyContinue } }
$deadline = (Get-Date).AddMinutes(8)
while (-not $game.HasExited -and (Get-Date) -lt $deadline) { Start-Sleep -Milliseconds 250 }
if (-not $game.HasExited) { "The test ran past 8 minutes; the game is left running (pid $($game.Id))."; exit 3 }
$own = Join-Path $env:LOCALAPPDATA 'CaucasianEagle-test'
if (Test-Path $own) { Remove-Item -Recurse -Force $own }
if (Test-Path $table) { Get-Content $table } else { 'No folk.tsv: the test did not start.' }
"evidence in $Out"
exit $game.ExitCode
