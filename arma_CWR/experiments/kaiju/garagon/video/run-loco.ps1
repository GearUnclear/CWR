# [garagon loco] (crew garagon-loco, Lead 4, 2026-12-08): run-gvid.ps1 with -Mount and -GameDir (defaults: the
# trailer's Garagon mount tmp\@udgaragon_r5 and the lane build dist\gar3-rwdi, which carries footGround). For loco_walk.
# [garagon] Runs one Garagon review-footage test (stills or the stepped-capture clip).
# Plays a PRIVATE COPY of the integration's lab mission (DedushkaLab.Eden) with the script set
# integration\kj copied in and addOns[] set to the pbos of tmp\@udgaragon, as integration\run-kj.ps1
# does, then hands over to the pipeline's run-tri.ps1 (mutex UD-kaiju-tri, hidden desktop, one game,
# --nosound is in the toml). A janitor deletes the BMP twin of every frame while the game runs.
# Nothing of the mount, the script set or the tracked missions is written.
#
#   powershell -NoProfile -File run-gvid.ps1 -Name gv_stills -Tag stills-dusk -Set 'GV_hour = 19.75;'
#
# -Name  the test: garagon\video\<Name>.test.sqf + .test.toml
# -Set   SQF text written into the copy's kjd_params.sqf (the take; the test reads it first thing)
# Output: kaiju-notes\garagon\video\runs\<tag>-<stamp>\ ; wrapper logs in kaiju-notes\garagon\video\logs.
param(
    [Parameter(Mandatory)][string]$Name,
    [string]$Tag = '',
    [string]$Set = '',
    [int]$TimeoutSec = 5400,
    [int]$MaxWaitSec = 7200,
    [string]$NotesDir = 'D:\Arma_CWA_worktrees\kaiju-notes\garagon\loco',
    [string]$Mount = 'tmp\@udgaragon_r5',
    [string]$GameDir = 'dist\gar3-rwdi'
)
$ErrorActionPreference = 'Stop'
$here = $PSScriptRoot
if (-not $Tag) { $Tag = $Name }
$kaiju = [IO.Path]::GetFullPath((Join-Path $here '..\..'))              # experiments\kaiju
$gitRoot = [IO.Path]::GetFullPath((Join-Path $kaiju '..\..\..'))
$work = Join-Path $gitRoot 'arma_CWR'
$utf8 = New-Object Text.UTF8Encoding($false)
$free = (Get-PSDrive D).Free / 1GB
if ($free -lt 20) { Write-Host ("stopping: D: has {0:N1} GB free (floor 20 for frame dumps)" -f $free); exit 126 }
$test = Join-Path $here "$Name.test.sqf"
$toml = Join-Path $here "$Name.test.toml"
if (-not (Test-Path -LiteralPath $test) -or -not (Test-Path -LiteralPath $toml)) { Write-Host "no test $Name in $here"; exit 2 }
$mountDir = Join-Path $gitRoot $Mount
$pbos = @(Get-ChildItem -LiteralPath (Join-Path $mountDir 'addons') -Filter *.pbo | ForEach-Object { $_.BaseName })
if ($pbos -notcontains 'udgaragon') { Write-Host "missing mount $mountDir"; exit 2 }
$stamp = Get-Date -Format 'MMdd-HHmmss'
$id = "$Tag-$stamp"
$runsRoot = Join-Path $here '_runs'
[void][IO.Directory]::CreateDirectory($runsRoot)
if (-not (Test-Path -LiteralPath (Join-Path $runsRoot '.gitignore'))) { [IO.File]::WriteAllText((Join-Path $runsRoot '.gitignore'), "*`r`n", $utf8) }
$copyRoot = Join-Path $runsRoot $id
$mdir = Join-Path $kaiju 'integration\DedushkaLab.Eden'
$copy = Join-Path $copyRoot 'DedushkaLab.Eden'
[void][IO.Directory]::CreateDirectory($copy)
Get-ChildItem -LiteralPath $mdir -Force | Where-Object { $_.Name -ne 'kj' } | ForEach-Object { Copy-Item -LiteralPath $_.FullName -Destination $copy -Recurse -Force }
Copy-Item -LiteralPath (Join-Path $kaiju 'integration\kj') -Destination (Join-Path $copy 'kj') -Recurse
$text = "// written by run-gvid.ps1 for $id`r`nKJD_class = `"UDGaragon`";`r`nKJD_params = `"$Tag`";`r`n$Set`r`n"
[IO.File]::WriteAllText((Join-Path $copy 'kjd_params.sqf'), $text, $utf8)
$sqm = Join-Path $copy 'mission.sqm'
$names = ($pbos | ForEach-Object { "`t`t`"$_`"" }) -join ",`r`n"
$s = [IO.File]::ReadAllText($sqm)
$s = [regex]::Replace($s, '(?s)(addOns(?:Auto)?\[\]=\s*\{)[^}]*(\})', { param($mt) $mt.Groups[1].Value + "`r`n" + $names + "`r`n`t" + $mt.Groups[2].Value })
[IO.File]::WriteAllText($sqm, $s, $utf8)
$rel = ($copy.Substring($work.Length + 1)) -replace '\\', '/'
$tomlText = [IO.File]::ReadAllText($toml)
$tomlCopy = [regex]::Replace($tomlText, 'mission\s*=\s*"[^"]+"', "mission = `"$rel`"")
Copy-Item -LiteralPath $test -Destination (Join-Path $copyRoot "$Name.test.sqf")
[IO.File]::WriteAllText((Join-Path $copyRoot "$Name.test.toml"), $tomlCopy, $utf8)
$relTest = (($copyRoot.Substring($work.Length + 1)) -replace '\\', '/') + "/$Name.test.sqf"
$out = Join-Path $NotesDir "runs\$id"
[void][IO.Directory]::CreateDirectory($out)
[void][IO.Directory]::CreateDirectory((Join-Path $NotesDir 'logs'))
Write-Host "private copy: $copyRoot (addons $($pbos -join ', ')); out $out"
$jan = Start-Job -ArgumentList $out -ScriptBlock {
    param($dir)
    while ($true) {
        Start-Sleep -Seconds 5
        $cut = (Get-Date).AddSeconds(-4)
        Get-ChildItem -LiteralPath $dir -Recurse -Filter *.bmp -ErrorAction SilentlyContinue | Where-Object { $_.LastWriteTime -lt $cut } | Remove-Item -Force -ErrorAction SilentlyContinue
    }
}
$gameDir = Join-Path $work $GameDir
$runTri = Join-Path $kaiju 'run-tri.ps1'
try {
    powershell -NoProfile -File $runTri -Test $relTest -Tag $Tag -OutDir $out -LogDir (Join-Path $NotesDir 'logs') -GameDir $gameDir -TimeoutSec $TimeoutSec -MaxWaitSec $MaxWaitSec
    $code = $LASTEXITCODE
}
finally {
    Stop-Job $jan -ErrorAction SilentlyContinue; Remove-Job $jan -Force -ErrorAction SilentlyContinue
    Get-ChildItem -LiteralPath $out -Recurse -Filter *.bmp -ErrorAction SilentlyContinue | Remove-Item -Force -ErrorAction SilentlyContinue
    Remove-Item -LiteralPath $copyRoot -Recurse -Force -ErrorAction SilentlyContinue
}
$n = @(Get-ChildItem -LiteralPath $out -Recurse -Filter *.png -ErrorAction SilentlyContinue).Count
$glog = Get-ChildItem -LiteralPath $out -Recurse -Filter game_stdout.log -ErrorAction SilentlyContinue | Select-Object -First 1
$ended = $false
if ($glog) { $ended = [bool](Select-String -LiteralPath $glog.FullName -Pattern 'GV END' -Quiet) }
$verdict = if ($ended -and $code -eq 0) { 'RAN TO ITS END' } elseif ($ended) { "ran to its end, tri exit $code" } else { "DID NOT REACH ITS END (tri exit $code)" }
Add-Content -LiteralPath (Join-Path $NotesDir 'logs\runs.txt') -Value ("{0} {1} {2} : {3}, {4} frames, {5}" -f (Get-Date -Format s), $Name, $Tag, $verdict, $n, $out) -Encoding utf8
Write-Host "GVRUN $Tag : $verdict, $n frames"
Write-Host "GVOUT=$out"
exit $code
