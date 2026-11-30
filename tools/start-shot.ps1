# A picture of the start screen with the guide or the settings window open in it (0.5.6), the game's own frame
# (CAUCASIAN_EAGLE_START_SHOT: the start screen as drawn so many seconds after it first shows; then the program ends).
# Runs the staged game with settings of its own (%LOCALAPPDATA%\CaucasianEagle-test, removed after).
#   tools\start-shot.ps1 -Out <picture.png> [-Guide <page>] [-SettingsKeys <keys>] [-After <seconds>] [-Settings <PlayerPreferences.ini>]
#     -Guide: the guide held open on that page (1 to 7)
#     -SettingsKeys: the settings window held open and those keys played into it, one every 0.4 s (W S A D, E = Enter,
#       X = Esc); what the settings file holds after them is printed (so a row's change is seen to be kept)
#     -After: seconds after the start screen first shows (6; with -SettingsKeys: its keys' time and 2 more)
#     -Settings: a copy of that settings file is the test's own (the picture is as large as the game draws with those
#       settings: the window's mode and size; the file itself is only read)
param([Parameter(Mandatory = $true)][string]$Out, [int]$Guide = 0, [string]$SettingsKeys = '', [double]$After = 0, [string]$Settings = '')
$ErrorActionPreference = 'Stop'
$repo = Split-Path -Parent $PSScriptRoot
$exe = Join-Path $repo 'build\stage\CaucasianEagle\CaucasianEagle.exe'
if (-not (Test-Path $exe)) { throw "Not staged: $exe (tools\build.ps1)" }
if (Get-Process CaucasianEagle -ErrorAction SilentlyContinue) { throw 'The game is running. Close it first.' }
$Out = [IO.Path]::GetFullPath($Out)
New-Item -ItemType Directory -Force (Split-Path -Parent $Out) | Out-Null
$bmp = [IO.Path]::ChangeExtension($Out, '.bmp')
Remove-Item $bmp, $Out -Force -ErrorAction SilentlyContinue
if ($After -le 0) { $After = if ($SettingsKeys) { 0.4 * $SettingsKeys.Length + 2 } else { 6 } }
$own = Join-Path $env:LOCALAPPDATA 'CaucasianEagle-test'
if (Test-Path $own) { Remove-Item -Recurse -Force $own }
if ($Settings) {
    if (-not (Test-Path $Settings)) { throw "No such settings file: $Settings" }
    New-Item -ItemType Directory -Force $own | Out-Null
    Copy-Item $Settings (Join-Path $own 'PlayerPreferences.ini') -Force
}
$names = 'CAUCASIAN_EAGLE_START_SHOT', 'CAUCASIAN_EAGLE_START_SHOT_AFTER', 'CAUCASIAN_EAGLE_USER_FOLDER', 'CAUCASIAN_EAGLE_GUIDE', 'CAUCASIAN_EAGLE_SETTINGS', 'CAUCASIAN_EAGLE_SETTINGS_KEYS'
$env:CAUCASIAN_EAGLE_START_SHOT = $bmp
$env:CAUCASIAN_EAGLE_START_SHOT_AFTER = $After.ToString([Globalization.CultureInfo]::InvariantCulture)
$env:CAUCASIAN_EAGLE_USER_FOLDER = 'CaucasianEagle-test'
if ($Guide -gt 0) { $env:CAUCASIAN_EAGLE_GUIDE = [string]$Guide }
if ($SettingsKeys) { $env:CAUCASIAN_EAGLE_SETTINGS = '1'; $env:CAUCASIAN_EAGLE_SETTINGS_KEYS = $SettingsKeys }
try { $game = Start-Process -FilePath $exe -WorkingDirectory (Split-Path $exe) -PassThru }
finally { $names | ForEach-Object { Remove-Item "env:$_" -ErrorAction SilentlyContinue } }
$deadline = (Get-Date).AddMinutes(4)
while (-not $game.HasExited -and (Get-Date) -lt $deadline) { Start-Sleep -Milliseconds 250 }
if (-not $game.HasExited) { "The game ran past 4 minutes; it is left running (pid $($game.Id))."; exit 3 }
if ($SettingsKeys) {
    $ini = Join-Path $own 'PlayerPreferences.ini'
    if (Test-Path $ini) { 'settings kept:'; Get-Content $ini | Where-Object { $_ -match '=' } | ForEach-Object { "  $_" } } else { 'No settings file was written.' }
}
if (Test-Path $own) { Remove-Item -Recurse -Force $own }
if (-not (Test-Path $bmp)) { 'No picture: the start screen was not drawn.'; exit 2 }
Add-Type -AssemblyName System.Drawing
$img = [System.Drawing.Image]::FromFile($bmp)
$img.Save($Out, [System.Drawing.Imaging.ImageFormat]::Png)
$size = "$($img.Width) x $($img.Height)"; $img.Dispose()
Remove-Item $bmp -Force
"picture: $Out ($size)"
exit $game.ExitCode
