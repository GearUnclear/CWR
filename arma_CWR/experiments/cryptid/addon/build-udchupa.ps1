# Builds the udchupa addon from this folder alone: stages config.cpp with its moves, the chupacabra's model,
# texture and 19 clips, and packs @udchupa\addons\udchupa.pbo into the checkout's gitignored tmp\ at the git
# root, beside the Remaster shadows: a test whose data dir is <git root>\tmp\<shadow> mounts it with
# --mods-dir ".." --mod "@udchupa". Windows PowerShell 5.1 or later.
#
#   powershell -NoProfile -File build-udchupa.ps1 [-Tools <PoseidonTools.exe>] [-OutModDir <dir>] [-Rebuild]
#
# -Rebuild first makes the model (Blender) and the clips (Python with numpy and scipy) again from their scripts.
# Every clip the move table names is packed under udchupa\anim\; a missing one stops the build, because the
# engine would show the rest pose instead.
param(
    [string]$Tools = '',
    [string]$OutModDir = '',
    [switch]$Rebuild,
    [string]$Blender = 'C:\Program Files\Blender Foundation\Blender 4.3\blender.exe',
    [string]$Python = 'python'
)
$ErrorActionPreference = 'Stop'

$here = $PSScriptRoot
# <git root>\arma_CWR\experiments\cryptid\addon -> <git root>
$gitRoot = [IO.Path]::GetFullPath((Join-Path $here '..\..\..\..'))
if (-not $Tools) {
    # the newest engine build of this checkout
    $Tools = Get-ChildItem -Path (Join-Path $gitRoot 'arma_CWR\dist\*\PoseidonTools.exe') -ErrorAction SilentlyContinue |
        Sort-Object LastWriteTime -Descending | Select-Object -First 1 -ExpandProperty FullName
    if (-not $Tools) { throw 'no PoseidonTools.exe under arma_CWR\dist: build the engine first, or pass -Tools <path>' }
}
if (-not $OutModDir) { $OutModDir = Join-Path $gitRoot 'tmp\@udchupa' }
$art = [IO.Path]::GetFullPath((Join-Path $here '..\art'))
$anim = [IO.Path]::GetFullPath((Join-Path $here '..\anim'))
$p3d = Join-Path $art 'chupacabra.p3d'
$texture = Join-Path $art 'textures\chupa_co.paa'
$configSrc = Join-Path $here 'udchupa\config.cpp'
$movesSrc = Join-Path $here 'udchupa\moves_chupa.hpp'

function Invoke-Checked([string]$exe, [string[]]$argv) {
    & $exe @argv
    if ($LASTEXITCODE -ne 0) { throw "$exe failed with exit $LASTEXITCODE" }
}

if ($Rebuild) {
    Invoke-Checked $Blender @('--background', '--factory-startup', '--python', (Join-Path $art 'build_chupacabra.py'))
    Invoke-Checked $Python @((Join-Path $anim 'gen_chupa_anim.py'))
}

foreach ($f in @($Tools, $configSrc, $movesSrc, $p3d, $texture)) {
    if (-not (Test-Path -LiteralPath $f)) { throw "missing input: $f" }
}

# The face texture must name the pbo prefix, or the model loads untextured.
$inspect = & $Tools model inspect -a $p3d | Out-String
if ($LASTEXITCODE -ne 0) { throw "model inspect failed on $p3d" }
if ($inspect -notmatch [regex]::Escape('udchupa\chupa_co.paa')) {
    throw "$p3d does not reference udchupa\chupa_co.paa; build it again with -Rebuild"
}

$stage = Join-Path $gitRoot 'tmp\udchupa-stage\udchupa'
if (Test-Path -LiteralPath $stage) { Remove-Item -LiteralPath $stage -Recurse -Force }
New-Item -ItemType Directory -Force -Path $stage | Out-Null
$moves = [IO.File]::ReadAllText($movesSrc)
$config = [IO.File]::ReadAllText($configSrc)
$include = '#include "moves_chupa.hpp"'
if (-not $config.Contains($include)) { throw "$configSrc has no line: $include" }
[IO.File]::WriteAllText((Join-Path $stage 'config.cpp'), $config.Replace($include, $moves))

# Every clip the move table names, packed as udchupa\anim\<name>.rtm.
$clips = [regex]::Matches($moves, '\\udchupa\\anim\\([A-Za-z0-9_]+\.rtm)') |
    ForEach-Object { $_.Groups[1].Value } | Sort-Object -Unique
$animStage = Join-Path $stage 'anim'
New-Item -ItemType Directory -Force -Path $animStage | Out-Null
foreach ($clip in $clips) {
    $src = Join-Path $anim "clips\$clip"
    if (-not (Test-Path -LiteralPath $src)) { throw "missing clip: $src (make it with anim\gen_chupa_anim.py)" }
    Copy-Item -LiteralPath $src -Destination (Join-Path $animStage $clip)
}
Write-Host "[udchupa] $($clips.Count) clips"
Copy-Item -LiteralPath $p3d -Destination (Join-Path $stage 'chupacabra.p3d')
Copy-Item -LiteralPath $texture -Destination (Join-Path $stage 'chupa_co.paa')

$addons = Join-Path $OutModDir 'addons'
New-Item -ItemType Directory -Force -Path $addons | Out-Null
$pbo = Join-Path $addons 'udchupa.pbo'
if (Test-Path -LiteralPath $pbo) { Remove-Item -LiteralPath $pbo -Force }
Write-Host "[udchupa] packing $stage -> $pbo"
Invoke-Checked $Tools @('pbo', 'pack', $stage, $pbo)
Invoke-Checked $Tools @('pbo', 'list', $pbo)
Write-Host "[udchupa] done: $pbo"
