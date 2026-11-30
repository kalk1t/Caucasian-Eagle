# The load's test (2026-11-28, the owner: "make sure the game loads when .exe file is starting and not when we start
# game"): how long the game takes to start, and how long Play takes. Runs the staged game with an empty save (its
# settings in %LOCALAPPDATA%\CaucasianEagle-test, removed after): the start screen shows, Play is pressed 3 s later by
# the game itself (CAUCASIAN_EAGLE_LOAD_TEST=1), 12 s of the climb go by with her standing, and it quits. Its log
# (load.tsv: the seconds since the program began, what was done then) is summed up: what was loaded when, and the
# climb's first frames.
# Since 0.5.6 the log has the start's steps too (the engine's and the game's: "step: ..."), when the loading screen was
# first seen (the window's first sight, with its size and place) and when it ended (how many frames of it were drawn,
# and the longest wait between two).
#   tools\load-test.ps1 [-Out <folder>] [-AtPlay] [-Shots] [-Settings <PlayerPreferences.ini>] [-FirstStart]
#     -AtPlay: as before 2026-11-28 (CAUCASIAN_EAGLE_LOAD_AT_PLAY=1: the placing done in the climb's first frame)
#     -Shots: pictures of the loading screen as its bar passes 0, 25, 50, 75 and 97 in a hundred (the game's own frames;
#       PNG in <Out>\shots)
#     -Settings: a copy of that settings file is the test's own (the start as with those settings: the window's mode
#       and size; the file itself is only read)
#     -FirstStart: a new player's first start (no settings: since 0.5.6 the whole screen; a test's own folder otherwise
#       keeps the engine's first window, CAUCASIAN_EAGLE_FIRST_START=whole)
param([string]$Out = (Join-Path $env:TEMP 'caucasian-eagle-load'), [switch]$AtPlay, [switch]$Shots, [string]$Settings = '',
      [switch]$FirstStart)
$ErrorActionPreference = 'Stop'
$repo = Split-Path -Parent $PSScriptRoot
$exe = Join-Path $repo 'build\stage\CaucasianEagle\CaucasianEagle.exe'
if (-not (Test-Path $exe)) { throw "Not staged: $exe (tools\build.ps1)" }
if (Get-Process CaucasianEagle -ErrorAction SilentlyContinue) { throw 'The game is running. Close it first: the test times a start of its own.' }
New-Item -ItemType Directory -Force $Out | Out-Null
$log = Join-Path $Out 'load.tsv'
if (Test-Path $log) { Remove-Item $log -Force }
$names = 'CAUCASIAN_EAGLE_LOAD_TEST', 'CAUCASIAN_EAGLE_LOAD_LOG', 'CAUCASIAN_EAGLE_USER_FOLDER', 'CAUCASIAN_EAGLE_LOAD_AT_PLAY', 'CAUCASIAN_EAGLE_LOADING_SHOTS',
         'CAUCASIAN_EAGLE_FIRST_START'
if ($FirstStart -and $Settings) { throw '-FirstStart is a start without settings: not with -Settings' }
$own = Join-Path $env:LOCALAPPDATA 'CaucasianEagle-test'
if (Test-Path $own) { Remove-Item -Recurse -Force $own }
if ($Settings) {
    if (-not (Test-Path $Settings)) { throw "No such settings file: $Settings" }
    New-Item -ItemType Directory -Force $own | Out-Null
    Copy-Item $Settings (Join-Path $own 'PlayerPreferences.ini') -Force
}
$pictures = Join-Path $Out 'shots'
if ($Shots) {
    New-Item -ItemType Directory -Force $pictures | Out-Null
    Get-ChildItem $pictures -File -ErrorAction SilentlyContinue | Remove-Item -Force
    $env:CAUCASIAN_EAGLE_LOADING_SHOTS = $pictures
}
$env:CAUCASIAN_EAGLE_LOAD_TEST = '1'
$env:CAUCASIAN_EAGLE_LOAD_LOG = $log
$env:CAUCASIAN_EAGLE_USER_FOLDER = 'CaucasianEagle-test'
if ($AtPlay) { $env:CAUCASIAN_EAGLE_LOAD_AT_PLAY = '1' }
if ($FirstStart) { $env:CAUCASIAN_EAGLE_FIRST_START = 'whole' }
try { $game = Start-Process -FilePath $exe -WorkingDirectory (Split-Path $exe) -PassThru }
finally { $names | ForEach-Object { Remove-Item "env:$_" -ErrorAction SilentlyContinue } }
$deadline = (Get-Date).AddMinutes(4)
while (-not $game.HasExited -and (Get-Date) -lt $deadline) { Start-Sleep -Milliseconds 250 }
if (-not $game.HasExited) { "The test ran past 4 minutes; the game is left running (pid $($game.Id))."; exit 3 }
$made = Join-Path $own 'PlayerPreferences.ini'
if ($FirstStart -and (Test-Path $made)) {   # (the settings the first start made: kept beside the log, its window mode said)
    Copy-Item $made (Join-Path $Out 'PlayerPreferences.ini') -Force
    $mode = Select-String -Path $made -Pattern '^\s*WindowMode\s*=\s*(\S+)' | Select-Object -First 1
    "the first start's settings: WindowMode {0} ({1})" -f $(if ($mode) { $mode.Matches[0].Groups[1].Value } else { 'not written' }), (Join-Path $Out 'PlayerPreferences.ini')
}
if (Test-Path $own) { Remove-Item -Recurse -Force $own }
if ($Shots) {
    Add-Type -AssemblyName System.Drawing
    Get-ChildItem $pictures -Filter *.bmp | ForEach-Object {
        $img = [System.Drawing.Image]::FromFile($_.FullName)
        $img.Save([IO.Path]::ChangeExtension($_.FullName, '.png'), [System.Drawing.Imaging.ImageFormat]::Png); $img.Dispose()
        Remove-Item $_.FullName -Force
    }
}
if (-not (Test-Path $log)) { 'No load.tsv: the game did not start.'; exit 2 }
$rows = @(Get-Content $log | ForEach-Object {
    $part = $_ -split "`t", 2
    [pscustomobject]@{ At = [double]::Parse($part[0], [Globalization.CultureInfo]::InvariantCulture); What = $part[1] }
})
$rows | Where-Object { $_.What -notlike 'frame *' } | ForEach-Object { '{0,8:N2} s  {1}' -f $_.At, $_.What }
$play = ($rows | Where-Object { $_.What -eq 'Play' } | Select-Object -First 1)
$frames = @($rows | Where-Object { $_.What -like 'frame *' } | ForEach-Object {
    $ms = [double]::Parse(($_.What -replace '^frame \d+: ([0-9.]+) ms$', '$1'), [Globalization.CultureInfo]::InvariantCulture)
    [pscustomobject]@{ At = $_.At; Ms = $ms; Name = $_.What }
})
if ($play -and $frames.Count -gt 0) {
    ''
    'From Play:'
    '  first frame of the climb after {0:N2} s' -f ($frames[0].At - $play.At)
    $frames | Select-Object -First 8 | ForEach-Object { '  {0,6:N2} s  {1}' -f ($_.At - $play.At), $_.Name }
    $early = @($frames | Select-Object -First 150 | Sort-Object Ms -Descending | Select-Object -First 3)
    '  longest of its first 150 frames: ' + (($early | ForEach-Object { '{0:N0} ms' -f $_.Ms }) -join ', ')
    # playable: from Play until 30 frames in a row each under 50 ms
    $run = 0; $settled = $null
    foreach ($f in $frames) { if ($f.Ms -lt 50) { $run++; if ($run -ge 30 -and -not $settled) { $settled = $f } } else { $run = 0 } }
    if ($settled) { '  smooth (30 frames in a row under 50 ms) {0:N2} s after Play' -f ($settled.At - $play.At) } else { '  never smooth' }
}
"log in $log"
exit $game.ExitCode
