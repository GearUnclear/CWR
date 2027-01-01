# Builds the udhen addon: stages config.cpp, the hen API scripts, the hen and cup MLODs, their textures (PNG ->
# DXT1 PAA) and every RTM the move table names, then packs <OutModDir>\addons\udhen.pbo. Windows PowerShell 5.1.
#
# The binaries are NOT in the repo (*.p3d, *.paa, *.rtm are game data). They come from the build folders made by
#   blender --background --factory-startup --python ..\art\build_hen.py -- --out <ModelDir>
#   python ..\anim\gen_hen_anim.py --out <AnimDir>
#
#   powershell -NoProfile -File build-udhen.ps1 [-ModelDir <dir>] [-AnimDir <dir>] [-OutModDir <dir>] [-Ready]
#
# Mount: --mods-dir <parent of OutModDir> --mod @udhen (or --mod <absolute OutModDir>).
# -Ready writes <OutModDir>\..\READY.txt with a build stamp (the test lane waits for it).
param(
    [string]$ModelDir = 'D:\Arma_CWA_worktrees\kaiju-notes\hen\model\current',
    [string]$AnimDir = 'D:\Arma_CWA_worktrees\kaiju-notes\hen\anim\current',
    [string]$Tools = 'D:\Arma_CWA_worktrees\video-production\arma_CWR\dist\video-rwdi\PoseidonTools.exe',
    [string]$OutModDir = 'D:\Arma_CWA_worktrees\kaiju-notes\hen\mount\@udhen',
    [switch]$Ready
)
$ErrorActionPreference = 'Stop'
$here = $PSScriptRoot
$src = Join-Path $here 'udhen'

function Invoke-Checked([string]$exe, [string[]]$argv) {
    & $exe @argv
    if ($LASTEXITCODE -ne 0) { throw "$exe failed with exit $LASTEXITCODE" }
}

$hen = Join-Path $ModelDir 'hen.p3d'
$cup = Join-Path $ModelDir 'canteen_cup.p3d'
foreach ($f in @($Tools, (Join-Path $src 'config.cpp'), $hen, $cup, (Join-Path $ModelDir 'hen_co.png'), (Join-Path $ModelDir 'cup_co.png'))) {
    if (-not (Test-Path -LiteralPath $f)) { throw "missing input: $f" }
}
$inspect = & $Tools model inspect -a $hen | Out-String
if ($inspect -notmatch [regex]::Escape('udhen\hen_co.paa')) { throw "$hen does not reference udhen\hen_co.paa" }

$stage = Join-Path (Split-Path -Parent $OutModDir) 'stage\udhen'
if (Test-Path -LiteralPath $stage) { Remove-Item -LiteralPath $stage -Recurse -Force }
New-Item -ItemType Directory -Force -Path (Join-Path $stage 'anim') | Out-Null
# init.sqs (the API as one-line statements for exec) is made from hen.sqf: preprocessFile cannot read an addon path
& python (Join-Path $here 'make_init_sqs.py') (Join-Path $src 'hen.sqf') (Join-Path $src 'init.sqs')
if ($LASTEXITCODE -ne 0) { throw 'make_init_sqs.py failed' }
foreach ($f in @('config.cpp', 'hen.sqf', 'init.sqs', 'walkto.sqs', 'bolt.sqs')) { Copy-Item -LiteralPath (Join-Path $src $f) -Destination (Join-Path $stage $f) }
Copy-Item -LiteralPath $hen -Destination (Join-Path $stage 'hen.p3d')
Copy-Item -LiteralPath $cup -Destination (Join-Path $stage 'canteen_cup.p3d')
foreach ($t in @('hen_co', 'cup_co')) {
    Invoke-Checked $Tools @('image', 'convert', (Join-Path $ModelDir "$t.png"), (Join-Path $stage "$t.paa"), '-f', 'DXT1')
}
$config = [IO.File]::ReadAllText((Join-Path $src 'config.cpp'))
$clips = [regex]::Matches($config, '\\udhen\\anim\\([A-Za-z0-9_]+\.rtm)') | ForEach-Object { $_.Groups[1].Value } | Sort-Object -Unique
$missing = @()
foreach ($c in $clips) {
    $p = Join-Path $AnimDir $c
    if (Test-Path -LiteralPath $p) { Copy-Item -LiteralPath $p -Destination (Join-Path $stage "anim\$c") } else { $missing += $c }
}
if ($missing.Count) { throw "missing RTMs in ${AnimDir}: $($missing -join ', ')" }
Write-Host "[udhen] $($clips.Count) clips staged"

$addons = Join-Path $OutModDir 'addons'
New-Item -ItemType Directory -Force -Path $addons | Out-Null
$pbo = Join-Path $addons 'udhen.pbo'
if (Test-Path -LiteralPath $pbo) { Remove-Item -LiteralPath $pbo -Force }
Invoke-Checked $Tools @('pbo', 'pack', $stage, $pbo)
Invoke-Checked $Tools @('pbo', 'list', $pbo)
$stamp = "udhen built $(Get-Date -Format 's') model $ModelDir anim $AnimDir"
Set-Content -Encoding utf8 -LiteralPath (Join-Path $OutModDir 'BUILD.txt') -Value $stamp
if ($Ready) { Set-Content -Encoding utf8 -LiteralPath (Join-Path (Split-Path -Parent $OutModDir) 'READY.txt') -Value $stamp }
Write-Host "[udhen] done: $pbo"
