# Up to 3 vk3-run.ps1 runs side by side (slots a b c), one summary line each:
#   .\tools\vk3-par.ps1 @{Name='x1'; Saves='rich'; Env='...'}, @{Name='x2'; ...}
param([Parameter(Mandatory)][hashtable[]]$Runs)
if ($Runs.Count -gt 3) { throw 'at most 3 runs at once' }
$root = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$i = 0
$jobs = foreach ($r in $Runs) {
    $r.Slot = [string]'abc'[$i++]
    Start-Job -ArgumentList $root, $r { param($root, $r) Set-Location $root; & "$root\tools\vk3-run.ps1" @r | Select-Object -Last 1 }
}
$jobs | Wait-Job | Receive-Job
$jobs | Remove-Job
