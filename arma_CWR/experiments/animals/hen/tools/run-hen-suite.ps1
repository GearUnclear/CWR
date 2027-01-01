# Runs the hen test suite once (one game at a time, through run-hen.ps1 and the shared slots), grades every run and
# writes kaiju-notes\hen\infra\RESULTS.md. Windows PowerShell 5.1.
#
#   powershell -NoProfile -ExecutionPolicy Bypass -File run-hen-suite.ps1 [-Tests hen_spawn,cup_hop] [-Regen]
#
# -Regen reruns tests\gen_hen_tests.py first. Needs the mount (mount\@udhen\addons\udhen.pbo); READY.txt's first
# line is recorded as the build stamp.
param(
    [string[]]$Tests = @('hen_spawn', 'hen_clips', 'hen_feet_flat', 'hen_feet_slope', 'hen_bolt', 'hen_api', 'cup_hop'),
    [switch]$Regen,
    [string]$Results = 'D:\Arma_CWA_worktrees\kaiju-notes\hen\infra\RESULTS.md'
)
$ErrorActionPreference = 'Stop'
$here = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
$tests = Join-Path $here 'tests'
if ($Regen) { python (Join-Path $tests 'gen_hen_tests.py') | Out-Host }
$ready = ''
$rf = 'D:\Arma_CWA_worktrees\kaiju-notes\hen\mount\READY.txt'
if (Test-Path -LiteralPath $rf) { $ready = ((Get-Content -LiteralPath $rf -Raw) -split "`r?`n")[0].Trim() }
$runs = @()
foreach ($t in $Tests) {
    $o = powershell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $PSScriptRoot 'run-hen.ps1') -Test $t -Hen 2>&1 | Tee-Object -Variable lines | Out-Host
    $outLine = @($lines | Where-Object { "$_" -match '^OUT=' } | Select-Object -Last 1)
    if ($outLine.Count) { $runs += ("$($outLine[0])" -replace '^OUT=', '') }
}
$md = Join-Path ([IO.Path]::GetDirectoryName($Results)) 'grades-latest.md'
python (Join-Path $tests 'grade_hen_runs.py') @runs --md $md | Out-Null
$head = @(
    '# Hen suite results',
    '',
    "Run $(Get-Date -Format 'yyyy-MM-dd HH:mm') by tools\run-hen-suite.ps1. Mount build stamp: ``$ready``.",
    'Engine video-production c95cb9dc (dist video-rwdi), data dir D:\Arma_CWA\tmp\remaster-shadow-hen, 1920x1080, --nosound.',
    '',
    '| Test | Result | Run folder |',
    '|---|---|---|'
)
foreach ($r in $runs) {
    $g = Join-Path $r 'grade.json'
    $ok = 'no grade'
    if (Test-Path -LiteralPath $g) { $ok = $(if ((Get-Content -Raw $g | ConvertFrom-Json).ok) { 'PASS' } else { 'FAIL' }) }
    $head += "| $(Split-Path -Leaf $r) | $ok | ``$r`` |"
}
$body = ''
if (Test-Path -LiteralPath $md) { $body = Get-Content -Raw $md }
[IO.File]::WriteAllText($Results, (($head -join "`r`n") + "`r`n`r`n## Details`r`n`r`n" + $body), (New-Object Text.UTF8Encoding $false))
Write-Host "RESULTS=$Results"
