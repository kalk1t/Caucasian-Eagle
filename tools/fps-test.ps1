# The frame-rate test (2026-11-29, the owner: "120fps and nonlimit fps needs to be examined ... when 120 or nonlimit fps
# is set that time its stack on 60 fps"; "unlimited i mean as much as current running pc can"). The staged game is run
# once for each setting asked for (vertical sync on and off, each limit), as a player has them: its own settings file in
# %LOCALAPPDATA%\CaucasianEagle-fps-test, removed after, the sound muted. Each run is the load test (Play pressed 3 s
# after the start screen shows, 12 s of the climb with her standing, then out), held to the settings' limit and presented
# as their vertical sync says, as a played game is (CAUCASIAN_EAGLE_FRAME_LIMIT=-1). Every frame of the climb is timed
# (CAUCASIAN_EAGLE_FRAME_TIMES) and its first 3 s are left out: frames a second on average, the median frame, the 95th
# and 99th percentile and the longest, and whether the limit held.
#   tools\fps-test.ps1 [-Sync on,off] [-Limits 30,60,120,0] [-Mode Windowed|Borderless] [-Shadows Low|Medium|High] [-Out <folder>]
#     -Limits: 0 is no limit. -Mode Borderless: the whole screen (each run takes it for about 20 s).
param([string]$Sync = 'on,off', [string]$Limits = '30,60,120,0', [ValidateSet('Windowed', 'Borderless')][string]$Mode = 'Windowed',
      [ValidateSet('Low', 'Medium', 'High')][string]$Shadows = 'Medium', [string]$Out = (Join-Path $env:TEMP 'caucasian-eagle-fps'))
$ErrorActionPreference = 'Stop'
$repo = Split-Path -Parent $PSScriptRoot
$exe = Join-Path $repo 'build\stage\CaucasianEagle\CaucasianEagle.exe'
if (-not (Test-Path $exe)) { throw "Not staged: $exe (tools\build.ps1)" }
if (Get-Process CaucasianEagle -ErrorAction SilentlyContinue) { throw 'The game is running. Close it first: the test times runs of its own.' }
New-Item -ItemType Directory -Force $Out | Out-Null
$folder = 'CaucasianEagle-fps-test'
$own = Join-Path $env:LOCALAPPDATA $folder
# (-File passes "on,off" as one string: the lists are split here)
$syncs = @($Sync -split '[,\s]+' | Where-Object { $_ } | ForEach-Object { $_.ToLowerInvariant() })
$limitList = @($Limits -split '[,\s]+' | Where-Object { $_ } | ForEach-Object { [int]$_ })
foreach ($s in $syncs) { if ($s -ne 'on' -and $s -ne 'off') { throw "-Sync takes on and off, not '$s'" } }
foreach ($l in $limitList) { if ($l -ne 0 -and ($l -lt 15 -or $l -gt 1000)) { throw "A limit is 0 (none) or 15 to 1000, not $l" } }
$rates = @(Get-CimInstance Win32_VideoController | Where-Object { $_.CurrentRefreshRate -gt 1 } | ForEach-Object { [int]$_.CurrentRefreshRate })
$screen = if ($rates.Count) { $rates[0] } else { 60 }
Write-Host ('Screen: {0} Hz{1}; {2}, shadows {3}' -f $screen, $(if ($rates.Count) { '' } else { ' (not known: taken for 60)' }), $Mode.ToLowerInvariant(), $Shadows.ToLowerInvariant())

function Write-TestSettings([string]$path, [bool]$vsync, [int]$limit) {
    # (the whole document as the engine writes it, DoorwaysSettingsCodec's EncodePlayer: its keys, LF, no BOM)
    $keys = [ordered]@{ MoveForward = 87; MoveBackward = 83; MoveLeft = 65; MoveRight = 68; MoveFast = 16; JumpOrAscend = 32
        Interact = 69; BasicAttack = 1; HeavyAttack = 2; Dodge = 79 }
    $lines = @('Schema=Doorways.PlayerPreferences', 'Version=1', "WindowMode=$Mode", 'WindowedClientWidth=1280', 'WindowedClientHeight=720',
        ('VSyncEnabled=' + $(if ($vsync) { 'true' } else { 'false' })), "FrameRateLimit=$limit", "ShadowQualityProfile=$Shadows",
        'MasterAudioVolume=1', 'EffectsAudioVolume=1', 'InterfaceAudioVolume=1', 'MusicAudioVolume=1',
        'MasterAudioMuted=true', 'EffectsAudioMuted=false', 'InterfaceAudioMuted=false', 'MusicAudioMuted=false',
        'MouseSensitivity=1', 'InvertMouseY=false', 'InterfaceScale=1', 'ShowInteractionPrompts=true', 'ShowPerformance=true',
        'ReduceCombatFlashes=false', 'ReduceMoonlightPulse=false')
    foreach ($k in $keys.Keys) { $lines += ('Binding.{0}={1}' -f $k, $keys[$k]) }
    $lines += 'End=1'
    [IO.File]::WriteAllText($path, (($lines -join "`n") + "`n"), (New-Object Text.UTF8Encoding($false)))
}

$rows = @()
$names = 'CAUCASIAN_EAGLE_LOAD_TEST', 'CAUCASIAN_EAGLE_LOAD_LOG', 'CAUCASIAN_EAGLE_USER_FOLDER', 'CAUCASIAN_EAGLE_FRAME_LIMIT', 'CAUCASIAN_EAGLE_FRAME_TIMES'
try {
    foreach ($s in $syncs) {
        foreach ($l in $limitList) {
            $name = 'sync-{0}-limit-{1}' -f $s, $(if ($l -gt 0) { "$l" } else { 'none' })
            if (Test-Path $own) { Remove-Item -Recurse -Force $own }
            New-Item -ItemType Directory -Force $own | Out-Null
            $settings = Join-Path $own 'PlayerPreferences.ini'
            Write-TestSettings $settings ($s -eq 'on') $l
            $times = Join-Path $Out "$name.txt"; $log = Join-Path $Out "$name-load.tsv"
            foreach ($f in $times, $log) { if (Test-Path $f) { Remove-Item $f -Force } }
            $env:CAUCASIAN_EAGLE_LOAD_TEST = '1'; $env:CAUCASIAN_EAGLE_LOAD_LOG = $log; $env:CAUCASIAN_EAGLE_USER_FOLDER = $folder
            $env:CAUCASIAN_EAGLE_FRAME_LIMIT = '-1'; $env:CAUCASIAN_EAGLE_FRAME_TIMES = $times
            try { $game = Start-Process -FilePath $exe -WorkingDirectory (Split-Path $exe) -PassThru }
            finally { $names | ForEach-Object { Remove-Item "env:$_" -ErrorAction SilentlyContinue } }
            $deadline = (Get-Date).AddMinutes(4)
            while (-not $game.HasExited -and (Get-Date) -lt $deadline) { Start-Sleep -Milliseconds 250 }
            if (-not $game.HasExited) { Write-Host ('  {0}: ran past 4 minutes; its game stopped' -f $name); Stop-Process -Id $game.Id -Force; continue }
            # (what the game kept: the settings as it saved them, if it did)
            $kept = @(Get-Content $settings)
            $keptSync = (@($kept | Where-Object { $_ -like 'VSyncEnabled=*' }) -replace '^VSyncEnabled=', '') -join ''
            $keptLimit = (@($kept | Where-Object { $_ -like 'FrameRateLimit=*' }) -replace '^FrameRateLimit=', '') -join ''
            if (-not (Test-Path $times)) { Write-Host ('  {0}: no frame times (the game did not reach the climb; exit {1})' -f $name, $game.ExitCode); continue }
            $ms = @(Get-Content $times | ForEach-Object { [double]::Parse($_, [Globalization.CultureInfo]::InvariantCulture) })
            $skip = 0; $sum = 0.0
            while ($skip -lt $ms.Count -and $sum -lt 3000) { $sum += $ms[$skip]; $skip++ }
            $rest = @($ms | Select-Object -Skip $skip)
            if ($rest.Count -lt 10) { Write-Host ('  {0}: {1} frames after the first 3 s, too few' -f $name, $rest.Count); continue }
            $total = ($rest | Measure-Object -Sum).Sum
            $sorted = @($rest | Sort-Object)
            $at = { param($q) $sorted[[math]::Min($sorted.Count - 1, [int][math]::Floor($q * $sorted.Count))] }
            $fps = $rest.Count * 1000.0 / $total
            $verdict = if ($l -gt 0) {
                if ([math]::Abs($fps - $l) -le .03 * $l) { 'held at the limit' } elseif ($fps -lt $l) { 'under the limit' } else { 'OVER the limit' }
            } elseif ([math]::Abs($fps - $screen) -le .03 * $screen) { "at the screen's rate" } elseif ($fps -gt $screen) { "over the screen's rate" } else { "under the screen's rate" }
            $rows += [pscustomobject]@{
                Sync = $s; Limit = $(if ($l -gt 0) { "$l" } else { 'none' }); Fps = [math]::Round($fps, 1); Frames = $rest.Count
                MedianMs = [math]::Round((& $at .5), 2); P95Ms = [math]::Round((& $at .95), 2); P99Ms = [math]::Round((& $at .99), 2)
                LongestMs = [math]::Round($sorted[-1], 2); Verdict = $verdict; Kept = ('vsync {0}, limit {1}' -f $keptSync, $keptLimit)
            }
            Write-Host ('  {0,-22} {1,7:N1} a second  (median {2:N2} ms, 95% {3:N2}, 99% {4:N2}, longest {5:N2}; {6}; kept {7})' -f $name, $fps, (& $at .5), (& $at .95), (& $at .99), $sorted[-1], $verdict, $rows[-1].Kept)
        }
    }
}
finally { if (Test-Path $own) { Remove-Item -Recurse -Force $own } }
if (-not $rows.Count) { Write-Host 'No run gave frame times.'; exit 2 }
$table = Join-Path $Out 'fps.tsv'
$rows | ConvertTo-Csv -Delimiter "`t" -NoTypeInformation | Set-Content -Encoding UTF8 $table
Write-Host "table in $table"
exit 0
