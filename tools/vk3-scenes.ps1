# Every story scene once, unattended: starts each EventMain script from the plaza (RECOMP_VK3_EVENT), presses the confirm key through
# its talk, and writes down what became of it. Three side by side (slots a b c).
#   .\tools\vk3-scenes.ps1 [-Until "12:30"] [-Frames 1500] [-Only "GOLD_0"] [-Again]
# Result: work\stage3\scenes.tsv (scene, verdict, last frame, messages shown); scenes already there are skipped (-Again: not).
# Verdicts: ok; CRASH (its log kept as logs\scene-<name>.log); STUCK: the picture's last frame was reached too early.
# The last column is the frame of the last message: close to the end of the run = the scene was cut short, play it longer:
#   -Longer 8 -Frames 4500 : only the scenes that showed 8 messages or more, into scenes-long.tsv
#   -List <file> : the scenes named in the file (one a line, longest first), a line hop=<name>: to the scene or map <name> by the scripts' own call, through a carrier scene, work\tr\hops.py; delete repatch\zz-test after), -To <name> into work\stage3\<name>.tsv, -Step frames between presses.
# Every scene's messages and voices (RECOMP_VK3_VOICE_LOG, RECOMP_NGS_VO_LOG) are kept in work\stage3\scene-logs\<scene>.txt: tools\vk3\scene_voices.py.
#   -Env "RECOMP_VK3_WIN=400" -Saves rich : more settings, another save (fights won by themselves: hooks.c).
# The scene starts at 3200: at 3040 the plaza of a big save may still be loading, and the event is lost (the map comes up without it, or loads for ever).
# A stop: create work\stage3\scenes.stop.
param([string]$Until = '', [int]$Frames = 1500, [string]$Only = '', [switch]$Again, [int]$Longer = 0, [string]$List = '', [string]$To = '', [int]$Step = 24, [string]$Env = '', [string]$Saves = 'plaza')
$Root = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$dir = Join-Path $Root 'external\nativ-win\ProjectNativ\library\decrypted\PCSG00307\recomp\fs\app0\Data\Script\EventMain'
$first = Join-Path $Root 'work\stage3\scenes.tsv'; $out = if ($Longer) { Join-Path $Root 'work\stage3\scenes-long.tsv' } else { $first }; if ($To) { $out = Join-Path $Root "work\stage3\$To.tsv" }; $stop = Join-Path $Root 'work\stage3\scenes.stop'
if (Test-Path $stop) { Remove-Item $stop }
$done = @{}; if ((Test-Path $out) -and -not $Again) { Get-Content $out | ForEach-Object { $done[($_ -split "`t")[0]] = 1 } }
$all = @(Get-ChildItem $dir -Filter *.nut | ForEach-Object BaseName | Where-Object { $_ -match $Only -and -not $done[$_] })
if ($List) { $all = @(Get-Content $List | Where-Object { $_ -and -not $done[($_ -split '=')[-1]] }) }
New-Item -ItemType Directory -Force (Join-Path $Root 'work\stage3\scene-logs') | Out-Null
if ($Longer) { $many = @{}; Get-Content $first | ForEach-Object { $f = $_ -split "`t"; if ([int]$f[3] -ge $Longer) { $many[$f[0]] = 1 } }; $all = @($all | Where-Object { $many[$_] }) }
$end = if ($Until) { [datetime]::Today.Add([timespan]::Parse($Until)) } else { [datetime]::MaxValue }
"$($all.Count) scenes to play"
$jobs = 0..2 | ForEach-Object {
    $n = $_; $mine = @(for ($i = $n; $i -lt $all.Count; $i += 3) { $all[$i] })
    Start-Job -ArgumentList $Root, 'abc'[$n], $mine, $out, $stop, $end, $Frames, $Step, $Env, $Saves {
        param($Root, $slot, $mine, $out, $stop, $end, $Frames, $Step, $Env, $Saves)
        Set-Location $Root
        $keys = (0..[int](($Frames - 260) / $Step) | ForEach-Object { $a = 400 + $Step * $_; "$a-$($a + 4):2000" }) -join ','
        foreach ($s in $mine) {
            $ev = $s
            if ($s -like 'hop=*') {
                $s = $s.Substring(4); $ev = @{ a = 'EV_WANTED_06_01'; b = 'EV_WANTED_07_01'; c = 'EV_WANTED_11_01' }["$slot"]
                $mod = "$Root\external\nativ-win\ProjectNativ\library\decrypted\PCSG00307\recomp\fs\repatch\zz-test\Data\Script\EventMain"
                New-Item -ItemType Directory -Force $mod | Out-Null; Copy-Item "$Root\work\stage3\hop\$slot\$s.nut" "$mod\$ev.nut" -Force
            }
            if ((Get-Date) -gt $end -or (Test-Path $stop)) { break }
            & "$Root\tools\vk3-run.ps1" -Name "scene_$slot" -Slot "$slot" -Frames $Frames -Every 250 -Before 0 -Keys $keys -Env ("RECOMP_KBM_FORCE=1 RECOMP_VK3_MSG_LOG=1 RECOMP_VK3_VOICE_LOG=1 RECOMP_NGS_VO_LOG=2 RECOMP_VK3_EVENT=3200:$ev $Env".Trim()) -Saves $Saves *> $null
            $log = "$Root\logs\vk3-run-scene_$slot.game.log"; $t = Get-Content $log -Raw
            [regex]::Matches($t, '(?m)^.*?((vk3 (msg|voice|event|win)|vo: v|open.*Sound/st/STORY|open app0:Data/Script/(EventMain|Flow)|<STORY_|<VOICE_).*)$') | ForEach-Object { $_.Groups[1].Value.TrimEnd() } | Set-Content "$Root\work\stage3\scene-logs\$s.txt"
            Copy-Item "$Root\work\stage3\scene_$slot-sheet.png" "$Root\work\stage3\scene-logs\$s.png" -Force
            $shots = @(Get-ChildItem "$Root\work\stage3\scene_$slot" -Filter 'shot_*.ppm'); $last = if ($shots) { [int]($shots[-1].BaseName -replace 'shot_', '') } else { 0 }
            $m = [regex]::Matches($t, 'vk3 msg: frame (\d+)'); $msgs = $m.Count; $lm = if ($msgs) { $m[-1].Groups[1].Value } else { 0 }
            $v = if ($t -match 'neither recompiled|call outside every|access violation|unhandled') { 'CRASH' } elseif ($last -lt 3000 + $Frames - 260) { 'STUCK' } else { 'ok' }
            if ($v -ne 'ok') { Copy-Item $log "$Root\logs\scene-$s.log" -Force }
            for ($i = 0; $i -lt 20; $i++) { try { [IO.File]::AppendAllText($out, "$s`t$v`t$last`t$msgs`t$lm`n"); break } catch { Start-Sleep -Milliseconds 100 } }
        }
    }
}
$jobs | Wait-Job | Receive-Job; $jobs | Remove-Job
$r = Get-Content $out; "played $($r.Count); " + (($r | ForEach-Object { ($_ -split "`t")[1] } | Group-Object | ForEach-Object { "$($_.Name) $($_.Count)" }) -join ', ')
