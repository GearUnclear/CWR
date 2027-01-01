# Builds the udanim addon: runs anim\gen_udanim.py (writes the RTMs into <Out>\rtm), stages config.cpp, udanim.sqf
# and every RTM the config names, and packs <Out>\mount\@udanim\addons\udanim.pbo. Windows PowerShell 5.1.
#
#   powershell -NoProfile -ExecutionPolicy Bypass -File build-udanim.ps1 [-Tools <PoseidonTools.exe>] [-Joints <json>] [-Out <dir>]
#
# The RTMs and the pbo are build output (the game data guard blocks .rtm and .pbo from commits); the source is
# anim\*.py and addon\udanim\*. -Joints is the local table of the stock soldier's joint centres (see anim\ud_rig.py).
# Mount with --mod "<Out>\mount\@udanim" (or copy udanim.pbo into a mod's addons folder) and list "udanim" in the
# mission's addOns[].
param(
    [string]$Tools = '',
    [string]$Joints = '',
    [string]$Out = '',
    [string]$Python = 'python'
)
$ErrorActionPreference = 'Stop'
$root = $PSScriptRoot
if (-not $Out) { $Out = Join-Path $root '..\..\..\tmp\udanim-build' }   # repo-root tmp is gitignored
if (-not $Tools) {
    $Tools = Get-ChildItem (Join-Path $root '..\..\dist') -Filter PoseidonTools.exe -Recurse -ErrorAction SilentlyContinue |
        Sort-Object LastWriteTime -Descending | Select-Object -First 1 -ExpandProperty FullName
}
if (-not $Tools -or -not (Test-Path -LiteralPath $Tools)) { throw "PoseidonTools.exe not found; pass -Tools" }
$src = Join-Path $root 'addon\udanim'
$rtm = Join-Path $Out 'rtm'
$genArgs = @((Join-Path $root 'anim\gen_udanim.py'), '--out', $rtm)
if ($Joints) { $genArgs += @('--joints', $Joints) }
& $Python @genArgs
if ($LASTEXITCODE -ne 0) { throw "gen_udanim.py failed" }
$stage = Join-Path $Out 'stage\udanim'
if (Test-Path -LiteralPath $stage) { Remove-Item -LiteralPath $stage -Recurse -Force }
New-Item -ItemType Directory -Force -Path (Join-Path $stage 'anim') | Out-Null
Copy-Item -LiteralPath (Join-Path $src 'config.cpp') -Destination $stage
foreach ($f in @('udanim.sqf', 'guard.sqs', 'moveup.sqs', 'smokefx.sqf', 'smokefx.sqs', 'handoff.sqs')) { Copy-Item -LiteralPath (Join-Path $src $f) -Destination $stage }
Copy-Item -Path (Join-Path $rtm 'smoke_tab*.sqf') -Destination $stage   # written by gen_udanim.py
$config = [IO.File]::ReadAllText((Join-Path $src 'config.cpp'))
# every move-graph cost must stay at or under 2.54 (see config.cpp)
foreach ($m in [regex]::Matches($config, '"[A-Za-z0-9]+",\s*([0-9.]+)')) {
    if ([double]$m.Groups[1].Value -gt 2.54) { throw "move cost $($m.Value) is over 2.54 (wraps negative in engines without the issue #236 fix)" }
}
$clips = [regex]::Matches($config, '\\udanim\\anim\\([A-Za-z0-9_]+\.rtm)') | ForEach-Object { $_.Groups[1].Value } | Sort-Object -Unique
foreach ($clip in $clips) {
    $from = Join-Path $rtm $clip
    if (-not (Test-Path -LiteralPath $from)) { throw "missing RTM: $from" }
    Copy-Item -LiteralPath $from -Destination (Join-Path $stage "anim\$clip")
}
$addons = Join-Path $Out 'mount\@udanim\addons'
New-Item -ItemType Directory -Force -Path $addons | Out-Null
$tmp = Join-Path $Out 'udanim.pbo.tmp'
if (Test-Path -LiteralPath $tmp) { Remove-Item -LiteralPath $tmp -Force }
& $Tools pbo pack $stage $tmp
if ($LASTEXITCODE -ne 0) { throw "pbo pack failed" }
$pbo = Join-Path $addons 'udanim.pbo'
Move-Item -LiteralPath $tmp -Destination $pbo -Force
$hash = (Get-FileHash -LiteralPath $pbo -Algorithm SHA256).Hash.Substring(0, 12)
Write-Host "[udanim] built udanim.pbo sha256 $hash clips $($clips.Count) -> $pbo"
