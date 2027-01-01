# Builds the engine lane's glow-band test mount <git root>\tmp\@gar_engine (addon gar_engine, class
# UDGarFinTest): creature A's finished model with seven bands kj_glow1..7 down its back. It leans
# on @kj_dedushka for everything else; mount both: --mods-dir ".." --mod "@kj_dedushka;@gar_engine".
# Binaries go to kaiju-notes\garagon\engine\testmodel. No game is started.
#   powershell -NoProfile -File build-gar-engine.ps1
param(
    [string]$Model = 'D:\Arma_CWA_worktrees\kaiju-notes\integration\build\stage\uddedushka\dedushka.p3d',
    [string]$Work = 'D:\Arma_CWA_worktrees\kaiju-notes\garagon\engine\testmodel',
    [string]$Tools = 'D:\Arma_CWA\arma_CWR\dist\x64-win-rwdi\PoseidonTools.exe',
    [string]$Python = 'python'
)
$ErrorActionPreference = 'Stop'
$here = $PSScriptRoot
$gitRoot = [IO.Path]::GetFullPath((Join-Path $here '..\..\..\..\..'))
$stage = Join-Path $Work 'stage\gar_engine'
New-Item -ItemType Directory -Force $stage | Out-Null
& $Python (Join-Path $here 'add_glow_bands.py') $Model (Join-Path $stage 'garfins.p3d') --flags
if ($LASTEXITCODE -ne 0) { throw 'add_glow_bands.py failed' }
Copy-Item -LiteralPath (Join-Path $here 'gar_engine\config.cpp') -Destination (Join-Path $stage 'config.cpp') -Force
$mount = Join-Path $gitRoot 'tmp\@gar_engine\addons'
New-Item -ItemType Directory -Force $mount | Out-Null
$pbo = Join-Path $Work 'gar_engine.pbo'
& $Tools pbo pack $stage $pbo
if ($LASTEXITCODE -ne 0) { throw 'pbo pack failed' }
Copy-Item -LiteralPath $pbo -Destination (Join-Path $mount 'gar_engine.pbo') -Force
Write-Host "mount written: $mount"
