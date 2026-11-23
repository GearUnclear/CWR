# finish-garagon.ps1: the art lane's Garagon .blend in, the finished model build folder out, checked.
#
#   powershell -NoProfile -File finish-garagon.ps1 -Blend <garagon.blend> [-Out <build dir>] [-Rest <garagon_rest.json>]
#              [-Cache <dir of PAAs>] [-Extra '--far','none']
#
# Steps (no game is started; one Blender at a time):
#   1. finish_garagon.py (Blender 4.3, headless): garagon.p3d, dedushka_rest.json, dedushka_export.json, far sheets
#   2. stage_garagon.py: stage\udgaragon\*.paa, DXT1 (the main checkout's PoseidonTools, read only)
#   3. verify_garagon.py (Blender): reads the p3d back with the add-on's importer and the MLOD reader
#   4. features\finals\check_winding.py and features\texres\check_texture_budget.py (LOD 0 to 3)
#   5. write_readme.py: README.md
# Exit code 1 when the exporter, the staging or a read-back check fails. The budget check's flags are
# recorded, not fatal (the contract's seven fin sheets alone are over its 8 sheet guide).
param(
    [Parameter(Mandatory = $true)][string]$Blend,
    [string]$Out = 'D:\Arma_CWA_worktrees\kaiju-notes\garagon\model\build\g',
    [string]$Rest = '',
    [string[]]$Cache = @(),
    [string[]]$Extra = @(),
    [string]$Blender = 'C:\Program Files\Blender Foundation\Blender 4.3\blender.exe',
    [string]$Python = 'python'
)
$ErrorActionPreference = 'Stop'
$here = Split-Path -Parent $MyInvocation.MyCommand.Path
$kaiju = Split-Path -Parent (Split-Path -Parent $here)
New-Item -ItemType Directory -Force -Path $Out | Out-Null

function Invoke-Step([string]$name, [string]$exe, [string[]]$argList, [switch]$AllowFail) {
    $log = Join-Path $Out "$name.log"
    $err = Join-Path $Out "$name.err.log"
    $quoted = $argList | ForEach-Object { if ($_ -match '[\s]') { '"' + $_ + '"' } else { $_ } }
    $p = Start-Process -FilePath $exe -ArgumentList $quoted -NoNewWindow -Wait -PassThru -RedirectStandardOutput $log -RedirectStandardError $err
    if ((Test-Path -LiteralPath $err) -and ((Get-Item -LiteralPath $err).Length -eq 0)) { Remove-Item -LiteralPath $err }
    Write-Host "[garagon model] $name exit $($p.ExitCode)"
    if ($p.ExitCode -ne 0 -and -not $AllowFail) { throw "step $name failed (exit $($p.ExitCode)); see $log" }
    return $p.ExitCode
}

$fargs = @('--background', '--factory-startup', '--python-exit-code', '3', $Blend, '--python', (Join-Path $here 'finish_garagon.py'), '--', $Out)
if ($Rest) { $fargs += @('--rest', $Rest) }
$fargs += $Extra
Invoke-Step 'blender' $Blender $fargs | Out-Null
Get-Content -LiteralPath (Join-Path $Out 'finish.log') | Where-Object { $_ -match 'warning|collision shape|finished' } | ForEach-Object { Write-Host "    $_" }

$sargs = @((Join-Path $here 'stage_garagon.py'), $Out)
foreach ($c in $Cache) { $sargs += @('--cache', $c) }
Invoke-Step 'stage' $Python $sargs | Out-Null

$vcode = Invoke-Step 'verify' $Blender @('--background', '--factory-startup', '--python-exit-code', '3', '--python', (Join-Path $here 'verify_garagon.py'), '--',
    (Join-Path $Out 'garagon.p3d'), '--json', (Join-Path $Out 'verify.json')) -AllowFail
Get-Content -LiteralPath (Join-Path $Out 'verify.log') | Where-Object { $_ -match '^\[verify\] (FAIL|\d+ checks)' } | ForEach-Object { Write-Host "    $_" }

Invoke-Step 'winding' $Python @((Join-Path $kaiju 'features\finals\check_winding.py'), (Join-Path $Out 'garagon.p3d')) | Out-Null
Move-Item -Force -LiteralPath (Join-Path $Out 'winding.log') -Destination (Join-Path $Out 'winding.txt')
Get-Content -LiteralPath (Join-Path $Out 'winding.txt') | ForEach-Object { Write-Host "    $_" }
foreach ($k in 0..3) {
    Invoke-Step "budget_lod$k" $Python @((Join-Path $kaiju 'features\texres\check_texture_budget.py'), (Join-Path $Out 'garagon.p3d'),
        (Join-Path $Out 'stage\udgaragon'), '--lod', "$k", '--json', (Join-Path $Out "budget_lod$k.json")) -AllowFail | Out-Null
    Move-Item -Force -LiteralPath (Join-Path $Out "budget_lod$k.log") -Destination (Join-Path $Out "budget_lod$k.txt")
}
Invoke-Step 'readme' $Python @((Join-Path $here 'write_readme.py'), $Out) | Out-Null
Remove-Item -LiteralPath (Join-Path $Out 'readme.log') -ErrorAction SilentlyContinue
if ($vcode -ne 0) { Write-Host "[garagon model] read-back checks FAILED (verify.json)"; exit 1 }
Write-Host "[garagon model] done: $Out"
