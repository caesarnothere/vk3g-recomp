# Runs a Nativ pipeline stage with the bundled Python and the portable library.
# Usage: .\tools\nv.ps1 <stage> [args...]     e.g. .\tools\nv.ps1 firmware "C:\path\PSVUPDAT.PUP"
$ErrorActionPreference = 'Stop'
$Root = Join-Path $PSScriptRoot '..\external\nativ-win\ProjectNativ' | Resolve-Path
$Data = $Root.Path

# Nativ issue #173: a global Python (3.14 here) must not leak into the bundled one.
Remove-Item Env:PYTHONHOME, Env:PYTHONPATH -ErrorAction SilentlyContinue
$env:PYTHONUTF8 = '1'
$env:PYTHONPYCACHEPREFIX = "$Data\cache\pycache"
$env:ATIV_DUMP = "$Data\library"
$env:ATIV_CACHE = "$Data\cache"
$env:ATIV_PREFS = "$Data\settings"

# Our game packs live in <project>\packs (the source of truth): mirrored into the install before every stage,
# because an update of Nativ is extracted over the install and would replace its packs\ folder.
$Packs = Join-Path $PSScriptRoot '..\packs' | Resolve-Path
foreach ($p in $(if ($env:NV_NO_MIRROR -ne '1') { Get-ChildItem $Packs -Directory })) {   # (NV_NO_MIRROR=1: vk3-run.ps1 -Slot, runs side by side)
    $dst = "$Data\packs\$($p.Name)"
    New-Item -ItemType Directory -Force $dst | Out-Null
    Copy-Item "$($p.FullName)\*" $dst -Recurse -Force
}

& "$Data\python\python.exe" -I "$Data\pipeline\vitarecomp.py" @args
exit $LASTEXITCODE
