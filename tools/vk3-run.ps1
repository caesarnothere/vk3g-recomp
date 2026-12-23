# Scripted VK3 run from the plaza save, fast-forwarded: title -> Load Game -> slot 0 -> Castle Front Plaza, then your
# input. Shots are copied to work\stage3\<Name>\ with a contact sheet <Name>-sheet.png next to it.
#   .\tools\vk3-run.ps1 -Name camp -Keys "0-6:8,100-104:40" -Frames 600 [-Every 20] [-Speed 4]
# -Keys: "from-to:mask,..." in frames counted from the plaza (Vita masks: 1 SELECT, 8 START, 10 UP, 20 RIGHT,
#   40 DOWN, 80 LEFT, 100 L, 200 R, 1000 △, 2000 ○, 4000 ×, 8000 □). -Sticks: "from-to:lx,ly,rx,ry;..." likewise.
# -Frames: how long after the plaza; -Every: a shot every n frames (from the plaza on).
# The title needs START twice (logos at ~1500, "Press Start" at ~2100) and then ○ (Load Game, slot 0, confirm):
# without the STARTs the game falls into its attract movie.
param(
    [Parameter(Mandatory)][string]$Name,
    [string]$Keys = "",
    [string]$Sticks = "",
    [string]$Touch = "",
    [string]$Env = "",   # more game settings for this run, "A=1 B=2" (e.g. RECOMP_RENDER_SCALE=4, the player's usual scale)   # "from-to:x,y;..." front panel 1920x1088 (screen x2), frames from the plaza
    [int]$Frames = 600,
    [int]$Every = 20,
    [int]$Speed = 4,
    [int]$Before = 100,   # shots kept from this many frames before the plaza
    [int]$Plaza = 0,   # frame the plaza is reached at this speed (0: the measured default below)
    [string]$Saves = 'plaza',   # the savedata folder under work\saves to start from (another save may need its own -Plaza)
    [string]$Slot = '',   # runs side by side (at most 3): each needs its own slot name (a b c) -> its own test_<slot>_win folder
    [string]$SaveAs = ''   # after the run, copy its savedata (with any in-game save made in it) to work\saves\<SaveAs>
)
$ErrorActionPreference = 'Stop'
$Root = Resolve-Path (Join-Path $PSScriptRoot '..')
# measured 2026-12-14: the plaza shows at ~3200 (x1), ~2850 (x4; a whole x4 run of 300 frames after it: 36 s)
$PlazaAt = @{ 1 = 3300; 4 = 3000 }
if ($Plaza -le 0) { $Plaza = $PlazaAt[$Speed]; if (-not $Plaza) { $Plaza = 3300 } }

$in = @("1500-1506:8", "2100-2106:8")
for ($f = 2400; $f -lt $Plaza - 60; $f += 150) { $in += "$f-$($f+6):2000" }
foreach ($e in ($Keys -split ',' | Where-Object { $_ })) {
    if ($e -notmatch '^(\d+)(?:-(\d+))?:([0-9a-fA-F]+)$') { throw "bad input entry: $e" }
    $a = [int]$Matches[1] + $Plaza; $z = $(if ($Matches[2]) { [int]$Matches[2] + $Plaza } else { $a })
    $in += "$a-${z}:$($Matches[3])"
}
$st = @()
foreach ($e in ($Sticks -split ';' | Where-Object { $_ })) {
    if ($e -notmatch '^(\d+)(?:-(\d+))?:(.+)$') { throw "bad sticks entry: $e" }
    $a = [int]$Matches[1] + $Plaza; $z = $(if ($Matches[2]) { [int]$Matches[2] + $Plaza } else { $a })
    $st += "$a-${z}:$($Matches[3])"
}
$tc = @()
foreach ($e in ($Touch -split ';' | Where-Object { $_ })) {
    if ($e -notmatch '^(\d+)(?:-(\d+))?:(.+)$') { throw "bad touch entry: $e" }
    $a = [int]$Matches[1] + $Plaza; $z = $(if ($Matches[2]) { [int]$Matches[2] + $Plaza } else { $a })
    $tc += "$a-${z}:$($Matches[3])"
}
$env:TEST_TOUCH = $tc -join ';'
$env:TEST_INPUT = $in -join ','
$env:TEST_SAVES = Join-Path $Root "work\saves\$Saves"
$env:TEST_FRAMES = "$($Plaza + $Frames)"
$env:SHOT_EVERY = "$Every"
$env:TEST_COVERAGE = "0"
$extra = @()
if ($Speed -gt 1) { $extra += "RECOMP_SPEED=$Speed" }
if ($st) { $extra += "RECOMP_INPUT_STICKS=$($st -join ';')" }
if ($Env) { $extra += $Env }
$env:EXTRA_ENV = $extra -join ' '

$log = Join-Path $Root "logs\vk3-run-$Name.log"
$rec = Join-Path $Root 'external\nativ-win\ProjectNativ\library\decrypted\PCSG00307\recomp'
$env:RECOMP_BIN = $Slot; $env:NV_NO_MIRROR = ''
if ($Slot) {   # Nativ's own way to run two copies: RECOMP_BIN=<slot> takes game_<slot>.exe and test_<slot>_win
    Copy-Item (Join-Path $rec 'game_host.exe') (Join-Path $rec "game_$Slot.exe") -Force
    $sd = Join-Path $rec "test_${Slot}_win\shader_cache"
    if (-not (Test-Path $sd)) { New-Item -ItemType Directory -Force (Split-Path $sd) | Out-Null; Copy-Item -Recurse (Join-Path $rec 'test_win\shader_cache') $sd }
    $env:NV_NO_MIRROR = '1'   # (the packs copy would clash between runs; a test does not read hooks.c)
}
& (Join-Path $PSScriptRoot 'nv.ps1') test PCSG00307 *> $log
$rc = $LASTEXITCODE
$env:RECOMP_BIN = ''; $env:NV_NO_MIRROR = ''

$td = Join-Path $rec $(if ($Slot) { "test_${Slot}_win" } else { 'test_win' })
Copy-Item (Join-Path $td 'test.log') (Join-Path $Root "logs\vk3-run-$Name.game.log") -Force
$out = Join-Path $Root "work\stage3\$Name"
if (Test-Path $out) { Remove-Item -Recurse -Force $out }
New-Item -ItemType Directory -Force $out | Out-Null
Get-ChildItem $td -Filter 'shot_*.ppm' | Where-Object { [int]($_.BaseName -replace 'shot_', '') -ge $Plaza - $Before } |
    Copy-Item -Destination $out
if ($SaveAs) {
    $sv = Join-Path $Root "work\saves\$SaveAs"
    if (Test-Path $sv) { Remove-Item -Recurse -Force $sv }
    Copy-Item -Recurse (Join-Path $td 'fs\savedata0') $sv
}
& (Join-Path $Root 'external\nativ-win\ProjectNativ\python\python.exe') -I (Join-Path $PSScriptRoot 'contact_sheet.py') $out "$out-sheet.png" 8 | Out-Null
"plaza at $Plaza, run exit $rc, shots in $out, sheet $out-sheet.png, log logs\vk3-run-$Name.game.log (pipeline: $log)"
