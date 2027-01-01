# Builds the udgest addon: stages config.cpp, gest.sqf and every RTM the config names, packs
# <notes>\mount\@udgest\addons\udgest.pbo and writes <notes>\mount\READY.txt. Windows PowerShell 5.1.
# The RTMs are keyed on stock poses (Bohemia-derived): they live in the notes folder, never in the repo.
# Regenerate them with ..\anim\gen_gest_anim.py first.
#
#   powershell -NoProfile -ExecutionPolicy Bypass -File build-udgest.ps1
#
# Mount with: --mods-dir <data dir> --mod "...;D:/Arma_CWA_worktrees/kaiju-notes/soldier-gestures/mount/@udgest"
# (an absolute path in the one semicolon-separated --mod list), and list "udgest" in the mission's addOns[].
param(
    [string]$Notes = 'D:\Arma_CWA_worktrees\kaiju-notes\soldier-gestures',
    [string]$AnimDir = '',
    [string]$Tools = 'D:\Arma_CWA_worktrees\video-production\arma_CWR\dist\video-rwdi-2\PoseidonTools.exe'
)
$ErrorActionPreference = 'Stop'
$src = Join-Path $PSScriptRoot 'udgest'
if (-not $AnimDir) { $AnimDir = Join-Path $Notes 'anim\rtm' }
foreach ($f in @($Tools, (Join-Path $src 'config.cpp'), (Join-Path $src 'gest.sqf'))) {
    if (-not (Test-Path -LiteralPath $f)) { throw "missing input: $f" }
}
$stage = Join-Path $Notes 'build\stage\udgest'
if (Test-Path -LiteralPath $stage) { Remove-Item -LiteralPath $stage -Recurse -Force }
New-Item -ItemType Directory -Force -Path (Join-Path $stage 'anim') | Out-Null
Copy-Item -LiteralPath (Join-Path $src 'config.cpp') -Destination $stage
Copy-Item -LiteralPath (Join-Path $src 'gest.sqf') -Destination $stage
$config = [IO.File]::ReadAllText((Join-Path $src 'config.cpp'))
# every move-graph cost must stay at or under 2.54: the engine keeps cost x 50 in a signed char, a bigger cost wraps
# negative and a negative cycle hangs every soldier's move path search (see config.cpp)
foreach ($m in [regex]::Matches($config, '"[A-Za-z0-9]+",\s*([0-9.]+)')) {
    if ([double]$m.Groups[1].Value -gt 2.54) { throw "move cost $($m.Value) is over 2.54 (wraps negative in the engine)" }
}
$clips = [regex]::Matches($config, '\\udgest\\anim\\([A-Za-z0-9_]+\.rtm)') | ForEach-Object { $_.Groups[1].Value } | Sort-Object -Unique
foreach ($clip in $clips) {
    $from = Join-Path $AnimDir $clip
    if (-not (Test-Path -LiteralPath $from)) { throw "missing RTM: $from" }
    Copy-Item -LiteralPath $from -Destination (Join-Path $stage "anim\$clip")
}
Write-Host "[udgest] $($clips.Count) clips staged"
$addons = Join-Path $Notes 'mount\@udgest\addons'
New-Item -ItemType Directory -Force -Path $addons | Out-Null
$tmpDir = Join-Path $Notes 'build\pbotmp'
New-Item -ItemType Directory -Force -Path $tmpDir | Out-Null
$tmp = Join-Path $tmpDir 'udgest.pbo'
if (Test-Path -LiteralPath $tmp) { Remove-Item -LiteralPath $tmp -Force }
& $Tools pbo pack $stage $tmp
if ($LASTEXITCODE -ne 0) { throw "pbo pack failed" }
& $Tools pbo list $tmp | Out-Host
$pbo = Join-Path $addons 'udgest.pbo'
Move-Item -LiteralPath $tmp -Destination $pbo -Force
$hash = (Get-FileHash -LiteralPath $pbo -Algorithm SHA256).Hash.Substring(0, 12)
$line = "built $(Get-Date -Format 'yyyy-MM-dd HH:mm:ss') udgest.pbo sha256 $hash clips $($clips.Count)"
[IO.File]::WriteAllText((Join-Path $Notes 'mount\READY.txt'), $line + "`r`n")
Write-Host "[udgest] $line"
