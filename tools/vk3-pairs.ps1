# Before / after pictures for the project page, both sides in 4K: the same scene, the same frame, once with everything of
# ours off (Japanese, the game's own art and buttons), once as a keyboard player sees it. Three runs side by side.
#   .\tools\vk3-pairs.ps1 [-Only "camp|shop"] [-Sides was,now,jp]   (jp: the game in Japanese as its player sees it)
# Result: work\pairs\<scene>_<was|now>_<frame>.ppm (3840x2176; tools\ppm2png.py makes .png). Game pictures: never committed.
# The overlay (battle bar, wheels, pointer) is not in these frames: work\runs\battle-bar.ps1, wheels-art.ps1.
param([string]$Only = '', [string[]]$Sides = @('was', 'now'))
$Root = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$out = Join-Path $Root 'work\pairs'; New-Item -ItemType Directory -Force $out | Out-Null
$off = Join-Path $Root 'external\nativ-win\ProjectNativ\library\decrypted\PCSG00307\repatch\english.off'
$both = 'RECOMP_GPU_ASYNC=1 RECOMP_RENDER_SCALE=4 RECOMP_GPU_DUMP_PRESENT=p_%u.ppm'
$env4 = @{ was = "$both RECOMP_VK3_ENGLISH=0 RECOMP_VK3_KEYICONS=0 RECOMP_TEXTURE_PACK="; now = "$both RECOMP_KBM_FORCE=1 RECOMP_VK3_DEVICE=keyboard"
    jp = "$both RECOMP_KBM_FORCE=1 RECOMP_VK3_DEVICE=keyboard RECOMP_VK3_LANG=ja" }
$talk = (0..25 | ForEach-Object { $f = 260 + $_ * 40; "$f-$($f + 4):2000" }) -join ','
# name, frames after the plaza, a picture every n frames, frames kept before the plaza, then vk3-run's own arguments
$scenes = @(
    @{ n = 'title'; Frames = 20; Every = 100; Before = 1000 },
    @{ n = 'camp'; Frames = 200; Every = 100; Before = 0; Keys = '0-6:8' },
    @{ n = 'shop'; Frames = 500; Every = 100; Before = 0; Saves = 'town'; Keys = '200-204:2000,320-324:2000'; Env = 'RECOMP_VK3_CALL_MENU=3040:0x3d' },
    @{ n = 'tree'; Frames = 300; Every = 100; Before = 0; Keys = '120-124:2000,200-204:2000'; Env = 'RECOMP_VK3_CALL_MENU=3040:0x0c' },
    @{ n = 'quest'; Frames = 300; Every = 100; Before = 0; Saves = 'town'; Env = 'RECOMP_VK3_QUEST_INFO=3040:1:2' },
    @{ n = 'tutorial'; Frames = 300; Every = 100; Before = 0; Env = 'RECOMP_VK3_TUTORIAL=3040:6' },
    @{ n = 'talk'; Frames = 1400; Every = 100; Before = 0; Saves = 'battle'; Sticks = '20-240:128,0,128,128'; Keys = $talk }
) | Where-Object { $_.n -match $Only }
foreach ($side in $Sides) {
    try {
        if ($side -eq 'was') { New-Item -ItemType File $off -Force | Out-Null }   # (the mod is looked for once, as a run starts)
        $jobs = 0..2 | ForEach-Object {
            $slot = 'abc'[$_]; $i = $_; $mine = @(for ($k = $i; $k -lt @($scenes).Count; $k += 3) { @($scenes)[$k] })
            Start-Job -ArgumentList $Root, "$slot", $mine, $side, $env4[$side], $out {
                param($Root, $slot, $mine, $side, $e, $out)
                Set-Location $Root
                $td = "$Root\external\nativ-win\ProjectNativ\library\decrypted\PCSG00307\recomp\test_${slot}_win"
                foreach ($s in $mine) {
                    if (Test-Path $td) { Get-ChildItem $td -Filter 'p_*.ppm' | Remove-Item }
                    $a = @{ Name = "pair_$slot"; Slot = $slot; Env = "$e $($s.Env)".Trim() }
                    foreach ($p in 'Frames', 'Every', 'Before', 'Keys', 'Saves', 'Sticks') { if ($null -ne $s[$p]) { $a[$p] = $s[$p] } }
                    $r = & "$Root\tools\vk3-run.ps1" @a | Select-Object -Last 1
                    Get-ChildItem $out -Filter "$($s.n)_${side}_*.ppm" | Remove-Item
                    $n = 0; Get-ChildItem $td -Filter 'p_*.ppm' | Where-Object { [int]($_.BaseName -replace 'p_', '') -ge 3000 - $s.Before } | ForEach-Object { Move-Item $_.FullName "$out\$($s.n)_${side}_$($_.BaseName -replace 'p_', '').ppm" -Force; $n++ }
                    "$($s.n) ${side}: $n pictures, $(($r -split ',')[1].Trim())"
                }
            }
        }
        $jobs | Wait-Job | Receive-Job; $jobs | Remove-Job
    } finally { if ($side -eq 'was' -and (Test-Path $off)) { Remove-Item $off } }
}
