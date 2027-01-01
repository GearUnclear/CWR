# Builds Garagon's clip set from the best joint file there is, checks it offline, draws the previews and,
# when every offline check passes, publishes it to kaiju-notes\garagon\anim\build\current\ (a full copy,
# so the integration lane always finds a complete set). No game is started.
#
#   powershell -NoProfile -File build-gar-anim.ps1 [-Rest <joint file>] [-NoPreview]
#
# Joint file, first that exists: -Rest; kaiju-notes\garagon\model\build\g\dedushka_rest.json (the finished
# model); kaiju-notes\garagon\art\blockout_rest.json (the art lane's blockout);
# kaiju-notes\garagon\anim\synthetic_rest.json (hand-made from the concept sheet).
param(
    [string]$Rest = '',
    [string]$Notes = 'D:\Arma_CWA_worktrees\kaiju-notes\garagon',
    [string]$Python = 'python',
    [switch]$NoPreview
)
$ErrorActionPreference = 'Stop'
$here = Split-Path -Parent $MyInvocation.MyCommand.Path
$gen = Join-Path $here 'gen_gar_anim.py'
$prev = Join-Path $here 'gar_preview.py'
if (-not $Rest) {
    foreach ($c in @((Join-Path $Notes 'model\build\g\dedushka_rest.json'), (Join-Path $Notes 'art\blockout_rest.json'),
                     (Join-Path $Notes 'anim\synthetic_rest.json'))) {
        if (Test-Path -LiteralPath $c) { $Rest = $c; break }
    }
}
if (-not (Test-Path -LiteralPath $Rest)) { throw "no joint file: $Rest" }
$Rest = (Resolve-Path -LiteralPath $Rest).Path
$stamp = Get-Date -Format 'MMdd-HHmmss'
$out = Join-Path $Notes "anim\build\$stamp"
New-Item -ItemType Directory -Force -Path $out | Out-Null
Write-Host "[gar-anim] joint file $Rest"
Write-Host "[gar-anim] building into $out"
$log = Join-Path $out 'gen.log'
& $Python $gen --rest $Rest --out $out *> $log
$code = $LASTEXITCODE
Get-Content -LiteralPath (Join-Path $out 'ded_anim_report.txt') -ErrorAction SilentlyContinue | Select-Object -Last 8 | ForEach-Object { Write-Host "    $_" }
if ($code -ne 0) { throw "offline checks failed (exit $code); see $log. build\current is unchanged." }
if (-not $NoPreview) {
    & $Python $prev $out $Rest (Join-Path $out 'preview') --film 12 *> (Join-Path $out 'preview.log')
    if ($LASTEXITCODE -ne 0) { Write-Warning "previews failed: $(Join-Path $out 'preview.log')" }
}
$cur = Join-Path $Notes 'anim\build\current'
if (Test-Path -LiteralPath $cur) { Remove-Item -LiteralPath $cur -Recurse -Force }
New-Item -ItemType Directory -Force -Path $cur | Out-Null
Get-ChildItem -LiteralPath $out -File | Where-Object { $_.Name -ne 'gen.log' } | Copy-Item -Destination $cur
$src = @(
    "Garagon clip set, published $(Get-Date -Format 'yyyy-MM-dd HH:mm:ss') by build-gar-anim.ps1",
    "joint file: $Rest",
    "generator:  $gen",
    "build:      $out (previews in its preview\ folder)"
)
[IO.File]::WriteAllLines((Join-Path $cur 'SOURCE.txt'), $src)
Write-Host "[gar-anim] published to $cur"
