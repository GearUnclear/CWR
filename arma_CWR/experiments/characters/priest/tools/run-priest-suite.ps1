# Runs the priest test suite in ONE launch (one slot, one game at a time, through run-priest.ps1 -Priest), grades it,
# exports the review takes and writes kaiju-notes\priest\infra\RESULTS.md. Windows PowerShell 5.1.
#
#   powershell -NoProfile -ExecutionPolicy Bypass -File run-priest-suite.ps1 [-Tests priest_spawn,priest_moves]
#              [-Regen] [-GenArgs "--blue 19:30"] [-Name suite] [-Tag r1] [-Mount <folder holding @udpriest>]
#
# -Regen reruns tests\gen_priest_tests.py (with -GenArgs) first. Needs the mount (mount\@udpriest\addons\udpriest.pbo);
# run-priest.ps1 snapshots it, so a rebuild during the run is safe.
param(
    [string[]]$Tests = @('priest_spawn', 'priest_moves', 'priest_fxangel', 'priest_review'),
    [switch]$Regen,
    [string]$GenArgs = '',
    [string]$Name = 'suite',
    [string]$Tag = '',
    [string]$Mount = 'D:\Arma_CWA_worktrees\kaiju-notes\priest\mount',
    [string]$Results = 'D:\Arma_CWA_worktrees\kaiju-notes\priest\infra\RESULTS.md'
)
$ErrorActionPreference = 'Stop'
$here = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
$testsDir = Join-Path $here 'tests'
if ($Regen) { python (Join-Path $testsDir 'gen_priest_tests.py') ($GenArgs -split '\s+' | Where-Object { $_ }) | Out-Host }
$list = (@($Tests | ForEach-Object { $_ -split '[,;\s]+' } | Where-Object { $_ }) -join ',')
$lines = @()
powershell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $PSScriptRoot 'run-priest.ps1') -Test $list -Priest -Mount $Mount -Name $Name 2>&1 | Tee-Object -Variable lines | Out-Host
$outLine = @($lines | Where-Object { "$_" -match '^OUT=' } | Select-Object -Last 1)
if (-not $outLine.Count) { Write-Host 'no run folder'; exit 1 }
$run = ("$($outLine[0])" -replace '^OUT=', '').Trim()
$md = Join-Path ([IO.Path]::GetDirectoryName($Results)) 'grades-latest.md'
python (Join-Path $testsDir 'grade_priest_runs.py') $run --md $md | Out-Null
if ($list -match 'priest_review') {
    $exportArgs = @((Join-Path $PSScriptRoot 'review_export.py'), $run)
    if ($Tag) { $exportArgs += @('--tag', $Tag) }
    python @exportArgs | Out-Host
}
$info = Get-Content -Raw (Join-Path $run 'run.json') | ConvertFrom-Json
$head = @(
    '# Priest suite results',
    '',
    "Run $(Get-Date -Format 'yyyy-MM-dd HH:mm') by tools\run-priest-suite.ps1. Mount READY: ``$($info.mountReady)``, pbo sha256 ``$($info.pboSha256)``.",
    "Engine video-production c95cb9dc (dist video-rwdi), data dir D:\Arma_CWA\tmp\remaster-shadow-priest, --nosound. tri: $($info.passedLine), exit $($info.exit).",
    "Run folder: ``$run``",
    '',
    '| Test | Result |',
    '|---|---|'
)
foreach ($g in @(Get-ChildItem -LiteralPath $run -Recurse -Filter grade.json)) {
    $ok = $(if ((Get-Content -Raw $g.FullName | ConvertFrom-Json).ok) { 'PASS' } else { 'FAIL' })
    $head += "| $(Split-Path -Leaf $g.DirectoryName) | $ok |"
}
$body = ''
if (Test-Path -LiteralPath $md) { $body = Get-Content -Raw $md }
[IO.File]::WriteAllText($Results, (($head -join "`r`n") + "`r`n`r`n## Details`r`n`r`n" + $body), (New-Object Text.UTF8Encoding $false))
Write-Host "RESULTS=$Results"
Write-Host "RUN=$run"
