# Her souls' test (0.5.5, CAUCASIAN_EAGLE_DEMO=11): runs the staged game unattended, in a user folder of its own. The
# souls are laid and counted (those standing on the towers' tops, the rings and in the cliff cities; those in the jars;
# the jars' groups and potions); she walks into souls on three towers, each ring and each city (taken, each reaches her,
# her bar fills); she breaks a jar with souls (they fly into her); one soul short of her bar, the next fills it and she
# becomes THE HIGHLANDS, saved, the souls standing about of fire then; a soul taken after the save waits again when she
# falls; her window. Wherever the test holds for one (a "picture" row in gather.tsv) a picture of its window with the
# HUD is saved. Prints gather.tsv and ends with GATHER_PASS or GATHER_FAIL.
#   tools\gather-test.ps1 [-Out <folder>]
param([string]$Out = (Join-Path $env:TEMP 'caucasian-eagle-gather'))
$ErrorActionPreference = 'Stop'
$repo = Split-Path -Parent $PSScriptRoot
$exe = Join-Path $repo 'build\stage\CaucasianEagle\CaucasianEagle.exe'
if (-not (Test-Path $exe)) { throw "Not staged: $exe (tools\build.ps1)" }
New-Item -ItemType Directory -Force $Out | Out-Null
Get-ChildItem $Out -File -ErrorAction SilentlyContinue | Remove-Item -Force
$table = Join-Path $Out 'gather.tsv'
$names = 'CAUCASIAN_EAGLE_DEMO', 'CAUCASIAN_EAGLE_MAP_LOG', 'CAUCASIAN_EAGLE_USER_FOLDER'
$env:CAUCASIAN_EAGLE_DEMO = '11'
$env:CAUCASIAN_EAGLE_MAP_LOG = Join-Path $Out 'evidence.tsv'
$env:CAUCASIAN_EAGLE_USER_FOLDER = 'CaucasianEagle-test'
try { $game = Start-Process -FilePath $exe -WorkingDirectory (Split-Path $exe) -PassThru }
finally { $names | ForEach-Object { Remove-Item "env:$_" -ErrorAction SilentlyContinue } }
$grab = Join-Path $PSScriptRoot 'release\Save-GameWindow.ps1'
$taken = @{}
$deadline = (Get-Date).AddMinutes(10)
while (-not $game.HasExited -and (Get-Date) -lt $deadline) {
    Start-Sleep -Milliseconds 200
    if (-not (Test-Path $table)) { continue }
    foreach ($line in @(Get-Content $table -ErrorAction SilentlyContinue)) {
        if ($line -notmatch '^picture\t(.+)$') { continue }
        $name = $Matches[1]
        if ($taken.ContainsKey($name)) { continue }
        $taken[$name] = $true
        Start-Sleep -Milliseconds 700   # (the test holds 2 s and more for each)
        try { & powershell -NoProfile -ExecutionPolicy Bypass -File $grab -ProcessId $game.Id -Out (Join-Path $Out "$name.png") | Out-Null }
        catch { "picture $name not saved: $_" }
    }
}
if (-not $game.HasExited) { "The test ran past 10 minutes; the game is left running (pid $($game.Id))."; exit 3 }
$own = Join-Path $env:LOCALAPPDATA 'CaucasianEagle-test'
if (Test-Path $own) { Remove-Item -Recurse -Force $own }
if (Test-Path $table) { Get-Content $table } else { 'No gather.tsv: the test did not start.' }
"pictures in $Out"
exit $game.ExitCode
