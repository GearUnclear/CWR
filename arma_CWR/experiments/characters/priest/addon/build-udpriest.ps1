# Builds the udpriest addon: stages config.cpp, priest.sqf, every RTM the config names, the priest
# MLOD and its texture, and packs <notes>\mount\@udpriest\addons\udpriest.pbo.
# Windows PowerShell 5.1 or later.
#
# The model, texture and RTMs are NOT in the repo: the model contains Bohemia's mesh and the clips are
# keyed on the stock stand (Bohemia-derived), so they live in the notes folder
# D:\Arma_CWA_worktrees\kaiju-notes\priest (model\, texture\, anim\rtm\). Regenerate the clips with
# ..\anim\gen_priest_anim.py.
#
#   powershell -NoProfile -ExecutionPolicy Bypass -File build-udpriest.ps1 [-AllowMissingRtm]
#       [-P3d <p3d>] [-Texture <paa>] [-AnimDir <dir>] [-OutModDir <@udpriest dir>]
#
# A missing RTM stops the build (the engine would show the rest pose); -AllowMissingRtm packs anyway,
# for config checks only. A missing texture is a warning (the model then shows what it references).
# The pbo is packed to a temp name and moved into place, so a launcher copying the mount never sees
# half a file. The run launcher (tools\run-priest.ps1 -Priest) snapshots the mount per run, so a
# rebuild does not disturb a running game. Also writes <mount>\READY.txt (first line: what was built).
#
# Mount with: --mods-dir D:/Arma_CWA_worktrees/kaiju-notes/priest/mount --mod @udpriest
param(
    [string]$Notes = 'D:\Arma_CWA_worktrees\kaiju-notes\priest',
    [string]$P3d = '',
    [string]$Texture = '',
    [string]$AnimDir = '',
    [string]$OutModDir = '',
    [string]$Tools = 'D:\Arma_CWA_worktrees\video-production\arma_CWR\dist\video-rwdi\PoseidonTools.exe',
    [switch]$AllowMissingRtm
)
$ErrorActionPreference = 'Stop'

$here = $PSScriptRoot
if (-not $P3d) { $P3d = Join-Path $Notes 'model\udpriest.p3d' }
if (-not $Texture) { $Texture = Join-Path $Notes 'texture\priest_co.paa' }
if (-not $AnimDir) { $AnimDir = Join-Path $Notes 'anim\rtm' }
if (-not $OutModDir) { $OutModDir = Join-Path $Notes 'mount\@udpriest' }
$src = Join-Path $here 'udpriest'

function Invoke-Checked([string]$exe, [string[]]$argv) {
    & $exe @argv
    if ($LASTEXITCODE -ne 0) { throw "$exe failed with exit $LASTEXITCODE" }
}

foreach ($f in @($Tools, (Join-Path $src 'config.cpp'), (Join-Path $src 'priest.sqf'), $P3d)) {
    if (-not (Test-Path -LiteralPath $f)) { throw "missing input: $f" }
}

$inspect = & $Tools model inspect -a $P3d | Out-String
if ($LASTEXITCODE -ne 0) { throw "model inspect failed on $P3d" }
$hasTex = Test-Path -LiteralPath $Texture
if ($inspect -notmatch [regex]::Escape('udpriest\priest_co.paa')) {
    Write-Warning "$P3d does not reference udpriest\priest_co.paa (a stand-in model is fine; the real priest must)"
} elseif (-not $hasTex) {
    Write-Warning "the model references udpriest\priest_co.paa but $Texture is missing: it will load untextured"
}

$stage = Join-Path $Notes 'build\stage\udpriest'
if (Test-Path -LiteralPath $stage) { Remove-Item -LiteralPath $stage -Recurse -Force }
New-Item -ItemType Directory -Force -Path $stage | Out-Null
$config = [IO.File]::ReadAllText((Join-Path $src 'config.cpp'))
Copy-Item -LiteralPath (Join-Path $src 'config.cpp') -Destination (Join-Path $stage 'config.cpp')
Copy-Item -LiteralPath (Join-Path $src 'priest.sqf') -Destination (Join-Path $stage 'priest.sqf')

# every clip the config names, packed as udpriest\anim\<name>.rtm
$clips = [regex]::Matches($config, '\\udpriest\\anim\\([A-Za-z0-9_]+\.rtm)') |
    ForEach-Object { $_.Groups[1].Value } | Sort-Object -Unique
if ($clips.Count -eq 0) { throw "config.cpp names no \udpriest\anim\*.rtm" }
$animStage = Join-Path $stage 'anim'
New-Item -ItemType Directory -Force -Path $animStage | Out-Null
$missing = @()
foreach ($clip in $clips) {
    $from = Join-Path $AnimDir $clip
    if (Test-Path -LiteralPath $from) {
        Copy-Item -LiteralPath $from -Destination (Join-Path $animStage $clip)
    } else {
        $missing += $clip
    }
}
Write-Host "[udpriest] $($clips.Count) clips named, $($clips.Count - $missing.Count) found in $AnimDir"
if ($missing.Count -gt 0) {
    $list = $missing -join ', '
    if (-not $AllowMissingRtm) { throw "missing RTMs in ${AnimDir}: $list" }
    Write-Warning "packing without: $list (the priest shows the rest pose in those states)"
}
Copy-Item -LiteralPath $P3d -Destination (Join-Path $stage 'udpriest.p3d')
if ($hasTex) {
    Copy-Item -LiteralPath $Texture -Destination (Join-Path $stage 'priest_co.paa')
} else {
    Write-Warning "no texture at ${Texture}, packing without priest_co.paa"
}

$addons = Join-Path $OutModDir 'addons'
New-Item -ItemType Directory -Force -Path $addons | Out-Null
$pbo = Join-Path $addons 'udpriest.pbo'
# packed under its real name in a temp folder (the tools want a .pbo name), then moved into place
$tmpDir = Join-Path $Notes 'build\pbotmp'
New-Item -ItemType Directory -Force -Path $tmpDir | Out-Null
$tmp = Join-Path $tmpDir 'udpriest.pbo'
if (Test-Path -LiteralPath $tmp) { Remove-Item -LiteralPath $tmp -Force }
Write-Host "[udpriest] packing $stage"
Invoke-Checked $Tools @('pbo', 'pack', $stage, $tmp)
Invoke-Checked $Tools @('pbo', 'list', $tmp)
Move-Item -LiteralPath $tmp -Destination $pbo -Force
$hash = (Get-FileHash -LiteralPath $pbo -Algorithm SHA256).Hash
$p3dHash = (Get-FileHash -LiteralPath $P3d -Algorithm SHA256).Hash.Substring(0, 12)
$when = Get-Date -Format 'yyyy-MM-dd HH:mm:ss'
$line = "built $when pbo sha256 $($hash.Substring(0, 12)) model $([IO.Path]::GetFileName($P3d)) $p3dHash texture $(if ($hasTex) { 'yes' } else { 'no' }) clips $($clips.Count - $missing.Count)/$($clips.Count)"
[IO.File]::WriteAllText((Join-Path (Split-Path $OutModDir -Parent) 'READY.txt'), $line + "`r`n")
Write-Host "[udpriest] done: $pbo"
Write-Host "[udpriest] $line"
