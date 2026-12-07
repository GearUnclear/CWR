# Runs one of Garagon's anim tests in game and reads it. One game at a time through the pipeline's
# run-tri.ps1 (mutex UD-kaiju-tri, hidden desktop, --nosound in the toml). Windows PowerShell 5.1 or later.
#
#   powershell -NoProfile -File run-gar-anim.ps1 -Test clips|walk|film [-Mount @gar_anim] [-Timing <json>] [-Keep]
#
# -Mount   the mod folder under <git root>\tmp: @gar_anim (this lane's scratch mount, built by
#          build-kj-dedushka.ps1 with kaiju-notes\garagon\anim\mount\creatures.gar_anim.json) or @udgaragon
#          (the integration lane's). Never both at once: the test mounts only the one named.
# -Timing  the timing table of the clips IN that mount. Default: the mount's build folder
#          (@gar_anim: kaiju-notes\garagon\anim\mount\build\anim_g; @udgaragon:
#          kaiju-notes\garagon\integration\build\anim_g).
#
# Every run plays a PRIVATE COPY of the anim test bed (features\anim\DedAnim.Eden) under
# garagon\anim\_runs\ (ignored by git): its addOns[] name the mount's pbos and its kj\anim timing table is
# the mount's. Tests come from gen_gar_anim_tests.py and the mount's timing table.
# Output: kaiju-notes\garagon\anim\runs\<test>-<stamp>\ (game_stdout.log, frames, analysis.txt, sheets).
param(
    [Parameter(Mandatory)][ValidateSet('clips', 'walk', 'film', 'gait')][string]$Test,
    [string]$Mount = '@gar_anim',
    [string]$Timing = '',
    [switch]$Keep,
    [int]$TimeoutSec = 1500,
    [int]$MaxWaitSec = 7200,
    [string]$Notes = 'D:\Arma_CWA_worktrees\kaiju-notes\garagon\anim',
    [string]$Python = 'python',
    # [garagon round 3, MOTION] another game folder (for example dist\gar3-motion); default dist\kaiju-rwdi
    [string]$GameDir = ''
)
$ErrorActionPreference = 'Stop'
$here = $PSScriptRoot
$kaiju = [IO.Path]::GetFullPath((Join-Path $here '..\..'))              # arma_CWR\experiments\kaiju
$work = [IO.Path]::GetFullPath((Join-Path $kaiju '..\..'))              # arma_CWR
$gitRoot = [IO.Path]::GetFullPath((Join-Path $work '..'))
$utf8 = New-Object Text.UTF8Encoding($false)
$free = (Get-PSDrive D).Free / 1GB
if ($free -lt 15) { Write-Host ("stopping: D: has {0:N1} GB free (floor 15)" -f $free); exit 126 }
$mountDir = Join-Path $gitRoot "tmp\$Mount"
$pbos = @(Get-ChildItem -LiteralPath (Join-Path $mountDir 'addons') -Filter *.pbo -ErrorAction SilentlyContinue | ForEach-Object { $_.BaseName })
if ($pbos -notcontains 'udgaragon') { Write-Host "no udgaragon.pbo in $mountDir"; exit 2 }
if (-not $Timing) {
    $Timing = if ($Mount -eq '@udgaragon') { 'D:\Arma_CWA_worktrees\kaiju-notes\garagon\integration\build\anim_g\ded_anim_timing.json' }
              else { Join-Path $Notes 'mount\build\anim_g\ded_anim_timing.json' }
}
if (-not (Test-Path -LiteralPath $Timing)) { Write-Host "no timing table $Timing"; exit 2 }
$timingSqf = [IO.Path]::ChangeExtension($Timing, '.sqf')

# ---- the private copy -------------------------------------------------------------------------------
$stamp = Get-Date -Format 'MMdd-HHmmss'
$tag = "gar-$Test"
$runsRoot = Join-Path $here '_runs'
[void][IO.Directory]::CreateDirectory($runsRoot)
if (-not (Test-Path -LiteralPath (Join-Path $runsRoot '.gitignore'))) { [IO.File]::WriteAllText((Join-Path $runsRoot '.gitignore'), "*`r`n", $utf8) }
$copyRoot = Join-Path $runsRoot "$tag-$stamp"
$bed = Join-Path $kaiju 'features\anim\DedAnim.Eden'
$copy = Join-Path $copyRoot 'GarAnim.Eden'
[void][IO.Directory]::CreateDirectory((Join-Path $copy 'kj\anim'))
foreach ($f in @('mission.sqm', 'description.ext', 'ded_watch.sqs')) { Copy-Item -LiteralPath (Join-Path $bed $f) -Destination $copy }
# Garagon's own footfall script: the bed's, with the walk phase right for the plantBlend trait (see its header)
Copy-Item -LiteralPath (Join-Path $here 'footfalls.sqs') -Destination (Join-Path $copy 'kj\anim\footfalls.sqs')
# the foot logger of the walk test (kjPoint; walk_feet.py reads its GARP lines)
Copy-Item -LiteralPath (Join-Path $here 'gar_feet.sqs') -Destination $copy
# fix round 2: the turn driver of the gait test (setDir only in a turn clip's window)
Copy-Item -LiteralPath (Join-Path $here 'gar_turner.sqs') -Destination $copy
Copy-Item -LiteralPath $timingSqf -Destination (Join-Path $copy 'kj\anim\ded_anim_timing.sqf')
$sqm = Join-Path $copy 'mission.sqm'
$names = ($pbos | ForEach-Object { "`t`t`"$_`"" }) -join ",`r`n"
$s = [IO.File]::ReadAllText($sqm)
$s = [regex]::Replace($s, '(?s)(addOns(?:Auto)?\[\]=\s*\{)[^}]*(\})', { param($mt) $mt.Groups[1].Value + "`r`n" + $names + "`r`n`t" + $mt.Groups[2].Value })
[IO.File]::WriteAllText($sqm, $s, $utf8)
& $Python (Join-Path $here 'gen_gar_anim_tests.py') $Timing --out $copyRoot | ForEach-Object { Write-Host "  $_" }
if ($LASTEXITCODE -ne 0) { throw "gen_gar_anim_tests.py failed" }
$size = @{ clips = @(1280, 960); walk = @(1280, 720); film = @(1280, 720); gait = @(1280, 720) }[$Test]
$timeout = @{ clips = 900; walk = 900; film = 600; gait = 900 }[$Test]
$relMission = ($copy.Substring($work.Length + 1)) -replace '\\', '/'
$toml = @(
    "# Garagon anim test ($Test), written by garagon/anim/run-gar-anim.ps1 for one run. Mount $Mount.",
    'tags = ["kaiju", "experiment", "visual"]',
    'binary = "PoseidonGame"',
    "mission = `"$relMission`"",
    "timeout = $timeout",
    'assert_timeout = 120',
    "extra_args = [`"--nosound`", `"--no-strict`", `"--width`", `"$($size[0])`", `"--height`", `"$($size[1])`", `"--mods-dir`", `"..`", `"--mod`", `"$Mount`"]"
) -join "`n"
[IO.File]::WriteAllText((Join-Path $copyRoot "gar_anim_$Test.test.toml"), $toml + "`n", $utf8)
$relTest = (($copyRoot.Substring($work.Length + 1)) -replace '\\', '/') + "/gar_anim_$Test.test.sqf"
Write-Host "private copy: $copyRoot (mount ${Mount}: $($pbos -join ', '); timing $Timing)"

# ---- the run ------------------------------------------------------------------------------------------
$out = Join-Path $Notes "runs\$Test-$stamp"
$gameDir = if ($GameDir) { $GameDir } else { Join-Path $work 'dist\kaiju-rwdi' }
powershell -NoProfile -File (Join-Path $kaiju 'run-tri.ps1') -Test $relTest -Tag $tag -OutDir $out -LogDir (Join-Path $Notes 'logs') `
    -GameDir $gameDir -TimeoutSec $TimeoutSec -MaxWaitSec $MaxWaitSec | ForEach-Object { Write-Host "  $_" }
$tri = $LASTEXITCODE
Copy-Item -LiteralPath $Timing -Destination (Join-Path $out 'timing.json') -ErrorAction SilentlyContinue

# ---- the reading --------------------------------------------------------------------------------------
$an = 0
$old = $ErrorActionPreference; $ErrorActionPreference = 'Continue'
if ($Test -eq 'gait') {
    & $Python (Join-Path $here 'gar_gait_tests.py') --read $out $Timing | ForEach-Object { Write-Host "  $_" }
    $an = $LASTEXITCODE
} elseif ($Test -eq 'film') {
    & $Python (Join-Path $here 'gen_gar_anim_tests.py') --sheet $out --prefix fs_ --cols 8 | ForEach-Object { Write-Host "  $_" }
    & $Python (Join-Path $here 'gen_gar_anim_tests.py') --sheet $out --prefix ff_ --cols 8 | ForEach-Object { Write-Host "  $_" }
    & $Python (Join-Path $here 'read_film.py') $out $Timing | ForEach-Object { Write-Host "  $_" }
    $an = $LASTEXITCODE
} else {
    $argv = @((Join-Path $kaiju 'features\anim\analyze_anim.py'), $out, '--kind', $Test, '--timing', $Timing, '--tri-exit', "$tri")
    if ($Keep) { $argv += '--keep' }
    & $Python @argv 2>&1 | ForEach-Object { Write-Host "  $_" }
    $an = $LASTEXITCODE
    if ($Test -eq 'walk') {
        # a reading aid, not the verdict: the feet from the engine's pose (feet.txt; see walk_feet.py)
        & $Python (Join-Path $here 'walk_feet.py') $out 2>&1 | ForEach-Object { Write-Host "  $_" }
        & $Python (Join-Path $here 'walk_yaw.py') $out 2>&1 | ForEach-Object { Write-Host "  $_" }
    }
}
$ErrorActionPreference = $old
if (-not $Keep) { Remove-Item -LiteralPath $copyRoot -Recurse -Force -ErrorAction SilentlyContinue }
$verdict = if ($tri -eq 0 -and $an -eq 0) { 'PASS' } else { 'FAIL' }
$line = "{0} {1} mount {2} timing {3}: tri exit {4}, analysis exit {5}: {6} ({7})" -f (Get-Date -Format s), $Test, $Mount, $Timing, $tri, $an, $verdict, $out
[void][IO.Directory]::CreateDirectory((Join-Path $Notes 'logs'))
Add-Content -LiteralPath (Join-Path $Notes 'logs\verdicts.txt') -Value $line -Encoding utf8
Write-Host "GARVERDICT $line"
if ($verdict -ne 'PASS') { exit 1 }
