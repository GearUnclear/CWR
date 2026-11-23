# Runs one integration tri test. Copies the script set kj\ into the test's mission, then hands over
# to the pipeline's run-tri.ps1 (the kaiju-wide mutex UD-kaiju-tri, hidden desktop, one game,
# --nosound is in the toml). Windows PowerShell 5.1 or later.
#
#   powershell -NoProfile -File run-kj.ps1 -Name kj_demo [-Tag d1] [-Stock] [-Runs 3] [-TimeoutSec 1500]
#   powershell -NoProfile -File run-kj.ps1 -Name kj_blows -Params garagon      # Garagon, on tmp\@udgaragon
#
# -Name     the test: tests\<Name>.test.sqf (its toml names the mission and the mods).
# -Stock    run on the stock binary the pipeline uses (cryptid-rwdi) instead of the kaiju binary
#           (arma_CWR\dist\kaiju-rwdi). The script set must run on both.
# -NotesDir where runs\ and logs\ go (default: the integration's notes folder; the finishing round
#           passes kaiju-notes\finishing\engine).
# -Runs     run it this many times, one after another (each takes the kaiju turn afresh).
# -Mount    [garagon] the mod folder under <git root>\tmp to mount instead of the toml's @kj_dedushka.
#           Default: the mount a -Params preset names on a line "// mount: @name" (tests\params\
#           garagon.sqf names @udgaragon), else the toml's. With another mount the copy's addOns[]
#           name that mount's pbos (udgaragon instead of uddedushka).
# -KeepCopy [garagon] keep the private copy of the mission after the run (it is removed by default).
# -GameDir  [garagon] another game folder (for example the engine lane's dist\gar-rwdi before it is
#           swapped into dist\kaiju-rwdi).
#
# [garagon] Every run plays a PRIVATE COPY: the mission, the script set kj\, the take (kjd_params.sqf)
# and the test with its toml go into integration\_runs\<tag>-<stamp>\ (ignored by git), so two
# launchers waiting for the kaiju turn at once (another lane's run, a Garagon and a Dedushka run) can
# no longer write each other's take or script set into the one tracked mission. The tracked missions
# are only read.
#
# Output: kaiju-notes\integration\runs\<tag>-<stamp>\ (game_stdout.log, PNG frames), wrapper logs in
# kaiju-notes\integration\logs. Needs the mount tmp\@kj_dedushka (addon\build-kj-dedushka.ps1), or
# the one -Mount names.
param(
    [Parameter(Mandatory)][string]$Name,
    [string]$Tag = '',
    [switch]$Stock,
    [string[]]$Params = @(),
    [int]$Runs = 1,
    [int]$TimeoutSec = 1500,
    [int]$MaxWaitSec = 7200,
    [string]$NotesDir = 'D:\Arma_CWA_worktrees\kaiju-notes\integration',
    [string]$Mount = '',
    [switch]$KeepCopy,
    [string]$GameDir = ''
)
$ErrorActionPreference = 'Stop'
$here = $PSScriptRoot
$notes = $NotesDir
# The owner of a queue can stop it without stopping any process: while the file logs\QUEUE-STOP exists
# in the notes folder, a run that has not started yet ends here (no game, no verdict line).
if (Test-Path -LiteralPath (Join-Path $notes 'logs\QUEUE-STOP')) { Write-Host "KJQUEUE stopped by its owner (logs\QUEUE-STOP): $Name $Tag not run"; exit 3 }
if (-not $Tag) { $Tag = $Name }
$gitRoot = [IO.Path]::GetFullPath((Join-Path $here '..\..\..\..'))
$utf8 = New-Object Text.UTF8Encoding($false)
$free = (Get-PSDrive D).Free / 1GB
if ($free -lt 15) { Write-Host ("stopping: D: has {0:N1} GB free (floor 15)" -f $free); exit 126 }
$test = Join-Path $here "tests\$Name.test.sqf"
$toml = Join-Path $here "tests\$Name.test.toml"
if (-not (Test-Path -LiteralPath $test) -or -not (Test-Path -LiteralPath $toml)) { Write-Host "no test $Name in $here\tests"; exit 2 }
$tomlText = [IO.File]::ReadAllText($toml)
$m = [regex]::Match($tomlText, 'mission\s*=\s*"([^"]+)"')
if (-not $m.Success) { Write-Host "the toml of $Name names no mission"; exit 2 }
$mdir = Join-Path (Join-Path $gitRoot 'arma_CWR') ($m.Groups[1].Value -replace '/', '\')
if (-not (Test-Path -LiteralPath (Join-Path $mdir 'mission.sqm'))) { Write-Host "no mission at $mdir"; exit 2 }
# the take: the presets named by -Params (tests\params\<name>.sqf)
$presets = @($Params | ForEach-Object { $_ -split ',' } | ForEach-Object { $_.Trim() } | Where-Object { $_ })
$take = ''
foreach ($p in $presets) {
    $src = Join-Path $here "tests\params\$p.sqf"
    if (-not (Test-Path -LiteralPath $src)) { Write-Host "no preset $src"; exit 2 }
    $ptext = [IO.File]::ReadAllText($src)
    $take += $ptext + "`r`n"
    $mm = [regex]::Match($ptext, '(?m)^//\s*mount:\s*(@\S+)')
    if ($mm.Success -and -not $Mount) { $Mount = $mm.Groups[1].Value }
}
# the mount: the toml's, unless -Mount or a preset names another
$tomlMount = '@kj_dedushka'
$tm = [regex]::Match($tomlText, '"--mod",\s*"(@[^"]+)"')
if ($tm.Success) { $tomlMount = $tm.Groups[1].Value }
if (-not $Mount) { $Mount = $tomlMount }
$mountDir = Join-Path $gitRoot "tmp\$Mount"
$pbos = @(Get-ChildItem -LiteralPath (Join-Path $mountDir 'addons') -Filter *.pbo -ErrorAction SilentlyContinue | ForEach-Object { $_.BaseName })
if ($pbos.Count -eq 0) { Write-Host "missing mount: $mountDir (run addon\build-kj-dedushka.ps1$(if ($Mount -ne '@kj_dedushka') { ' -Creatures <key>' }))"; exit 2 }

$gameDirArg = $GameDir   # (PowerShell names are not case sensitive: keep the argument before $gameDir is set)
$gameDir = if ($Stock) { 'D:\Arma_CWA_worktrees\cryptid\arma_CWR\dist\cryptid-rwdi' } else { Join-Path $gitRoot 'arma_CWR\dist\kaiju-rwdi' }
if ($gameDirArg) { $gameDir = $gameDirArg }
$runTri = [IO.Path]::GetFullPath((Join-Path $here '..\run-tri.ps1'))
$runsRoot = Join-Path $here '_runs'
[void][IO.Directory]::CreateDirectory($runsRoot)
if (-not (Test-Path -LiteralPath (Join-Path $runsRoot '.gitignore'))) { [IO.File]::WriteAllText((Join-Path $runsRoot '.gitignore'), "*`r`n", $utf8) }
$worst = 0
for ($i = 1; $i -le $Runs; $i++) {
    $stamp = Get-Date -Format 'MMdd-HHmmss'
    $t = if ($Runs -gt 1) { "$Tag-r$i" } else { $Tag }
    $out = Join-Path $notes "runs\$t-$stamp"
    # ---- the private copy: mission, script set, take, test --------------------------------------
    $id = "$t-$stamp"
    $copyRoot = Join-Path $runsRoot $id
    $leaf = Split-Path $mdir -Leaf
    $copy = Join-Path $copyRoot $leaf
    [void][IO.Directory]::CreateDirectory($copy)
    Get-ChildItem -LiteralPath $mdir -Force | Where-Object { $_.Name -ne 'kj' } | ForEach-Object { Copy-Item -LiteralPath $_.FullName -Destination $copy -Recurse -Force }
    Copy-Item -LiteralPath (Join-Path $here 'kj') -Destination (Join-Path $copy 'kj') -Recurse
    $paramFile = Join-Path $copy 'kjd_params.sqf'
    if ($presets.Count -gt 0) {
        $text = "// written by run-kj.ps1 for one run: $($presets -join ', ')`r`n" + $take + "KJD_params = `"$($presets -join ',')`";`r`n"
        [IO.File]::WriteAllText($paramFile, $text, $utf8)
        Write-Host "take: $($presets -join ', ')"
    }
    if ($Mount -ne '@kj_dedushka') {
        # the addOns[] of the copy: the mount's own pbos (a mission must not name an addon that is not mounted)
        $sqm = Join-Path $copy 'mission.sqm'
        $names = ($pbos | ForEach-Object { "`t`t`"$_`"" }) -join ",`r`n"
        $s = [IO.File]::ReadAllText($sqm)
        $s = [regex]::Replace($s, '(?s)(addOns(?:Auto)?\[\]=\s*\{)[^}]*(\})', { param($mt) $mt.Groups[1].Value + "`r`n" + $names + "`r`n`t" + $mt.Groups[2].Value })
        [IO.File]::WriteAllText($sqm, $s, $utf8)
    }
    $rel = ($copy.Substring((Join-Path $gitRoot 'arma_CWR').Length + 1)) -replace '\\', '/'
    $tomlCopy = [regex]::Replace($tomlText, 'mission\s*=\s*"[^"]+"', "mission = `"$rel`"")
    $tomlCopy = $tomlCopy.Replace("`"$tomlMount`"", "`"$Mount`"")
    Copy-Item -LiteralPath $test -Destination (Join-Path $copyRoot "$Name.test.sqf")
    [IO.File]::WriteAllText((Join-Path $copyRoot "$Name.test.toml"), $tomlCopy, $utf8)
    $relTest = (($copyRoot.Substring((Join-Path $gitRoot 'arma_CWR').Length + 1)) -replace '\\', '/') + "/$Name.test.sqf"
    Write-Host "private copy: $copyRoot (mount $Mount, addons $($pbos -join ', '))"

    powershell -NoProfile -File $runTri -Test $relTest -Tag $t -OutDir $out -LogDir (Join-Path $notes 'logs') -GameDir $gameDir -TimeoutSec $TimeoutSec -MaxWaitSec $MaxWaitSec
    $code = $LASTEXITCODE
    $triCode = $LASTEXITCODE
    # The verdict. tri says whether the game ran the test to its end; the test's own checks are soft
    # and summed up in one line of the game's log ("KJ? RESULT: n checks failed: [...]").
    $verdict = 'NO RESULT LINE (the test did not reach its end)'
    $glog = Get-ChildItem -LiteralPath $out -Recurse -Filter game_stdout.log -ErrorAction SilentlyContinue | Select-Object -First 1
    $failed = -1
    if ($glog) {
        $line = Select-String -LiteralPath $glog.FullName -Pattern 'KJ[A-Z]+ RESULT: (\d+) checks failed: (.*)$' | Select-Object -Last 1
        if ($line) {
            $failed = [int]$line.Matches[0].Groups[1].Value
            $verdict = if ($failed -eq 0) { 'PASSED (0 checks failed)' } else { "FAILED ($failed checks: $($line.Matches[0].Groups[2].Value.TrimEnd('"')))" }
        }
    }
    if ($failed -ne 0 -and $code -eq 0) { $code = 1 }
    Write-Host "KJVERDICT $t : $verdict (tri exit $triCode)"
    Add-Content -LiteralPath (Join-Path $notes 'logs\verdicts.txt') -Value ("{0} {1} {2} params [{3}] binary {4} mount {5} : {6} (tri exit {7}) {8}" -f (Get-Date -Format s), $Name, $t, ($presets -join ','), (Split-Path $gameDir -Leaf), $Mount, $verdict, $triCode, $out) -Encoding utf8
    Write-Host "KJOUT=$out exit $code (binary: $gameDir)"
    if ($code -ne 0) { $worst = $code }
    if (-not $KeepCopy) { Remove-Item -LiteralPath $copyRoot -Recurse -Force -ErrorAction SilentlyContinue }
}
exit $worst
