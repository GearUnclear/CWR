# Makes Garagon's STAND-IN model build folder, so the script work does not wait for the art lane:
# creature A's finished model (Dedushka, the Starved Bear, 41 m) put into the udgaragon addon.
# Windows PowerShell 5.1 or later. No game is started.
#
#   powershell -NoProfile -File make-standin.ps1 [-Out <folder>]
#
# Output (default D:\Arma_CWA_worktrees\kaiju-notes\garagon\integration\standin\g), the layout
# build-kj-dedushka.ps1 eats:
#   dedushka.p3d             A's model with every face texture renamed uddedushka\ -> udgaragon\
#   dedushka_rest.json       A's joint file, plus the contract points Garagon's scripts read that A
#                            lacks: "throat" (the weak spot) and "breath" (= mouth). His "furnace"
#                            stays A's chest: on the stand-in the breath leaves the chest.
#   dedushka_export.json     A's export summary (bounds, combat regions)
#   stage\udgaragon\*.paa    A's textures
#   STANDIN.txt              what this is
# It has no fin bands (kj_glow1..7), no gar_throat or gar_breath memory point and no tail clip: the
# scripts fall back (whole-unit glow, the config offsets, a stand-in tail path). Replace it with the
# art lane's kaiju-notes\garagon\model\build\g as soon as that exists (creatures.json, entry g).
param(
    [string]$Out = 'D:\Arma_CWA_worktrees\kaiju-notes\garagon\integration\standin\g',
    [string]$ModelA = 'D:\Arma_CWA_worktrees\kaiju-notes\integration\build\stage\uddedushka\dedushka.p3d',
    [string]$BuildA = 'D:\Arma_CWA_worktrees\kaiju-notes\finishing\models\build\a',
    [string]$Python = 'python'
)
$ErrorActionPreference = 'Stop'
$here = $PSScriptRoot
foreach ($f in @($ModelA, (Join-Path $BuildA 'dedushka_rest.json'), (Join-Path $BuildA 'dedushka_export.json'), (Join-Path $BuildA 'stage\uddedushka'))) {
    if (-not (Test-Path -LiteralPath $f)) { throw "missing input: $f" }
}
if (Test-Path -LiteralPath $Out) { Remove-Item -LiteralPath $Out -Recurse -Force }
$tex = Join-Path $Out 'stage\udgaragon'
New-Item -ItemType Directory -Force -Path $tex | Out-Null
$p3d = Join-Path $Out 'dedushka.p3d'
Copy-Item -LiteralPath $ModelA -Destination $p3d
& $Python (Join-Path $here 'retex_p3d.py') $p3d --from 'uddedushka\' --to 'udgaragon\'
if ($LASTEXITCODE -ne 0) { throw "retex_p3d.py failed" }
Get-ChildItem -LiteralPath (Join-Path $BuildA 'stage\uddedushka') -Filter *.paa | Copy-Item -Destination $tex
Copy-Item -LiteralPath (Join-Path $BuildA 'dedushka_export.json') -Destination (Join-Path $Out 'dedushka_export.json')
# the joint file: A's, plus "throat" and "breath" (joint-file space: X left, Y up, Z back)
$rest = Get-Content -LiteralPath (Join-Path $BuildA 'dedushka_rest.json') -Raw | ConvertFrom-Json
$m = $rest.points.mouth
$rest.points | Add-Member -NotePropertyName 'breath' -NotePropertyValue @($m[0], $m[1], $m[2]) -Force
# the throat: under the jaw, a tenth of the height below the mouth and a quarter of the way back to the chest
$f = $rest.points.furnace
$th = @([math]::Round($m[0] * 0.5, 3), [math]::Round($m[1] - 0.1 * $rest.height_m, 3), [math]::Round($m[2] + 0.25 * ($f[2] - $m[2]), 3))
$rest.points | Add-Member -NotePropertyName 'throat' -NotePropertyValue $th -Force
$rest | Add-Member -NotePropertyName 'standin' -NotePropertyValue 'Garagon stand-in: creature A (make-standin.ps1)' -Force
[IO.File]::WriteAllText((Join-Path $Out 'dedushka_rest.json'), ($rest | ConvertTo-Json -Depth 8), (New-Object Text.UTF8Encoding($false)))
@(
    "Garagon STAND-IN, made $(Get-Date -Format s) by garagon\addon\make-standin.ps1.",
    "Creature A's finished model ($ModelA) with its textures renamed into udgaragon\, and A's joint file",
    "with a throat point $($th -join ', ') and a breath point (= the mouth) added.",
    "Not Garagon: no fins, no glow bands, no tail. Only for the script work until the art lane's build exists."
) | Set-Content -LiteralPath (Join-Path $Out 'STANDIN.txt') -Encoding utf8
Write-Host "stand-in written: $Out"
