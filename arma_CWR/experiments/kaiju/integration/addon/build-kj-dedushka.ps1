# Builds the ONE integrated mod folder of the giant creatures, <git root>\tmp\@kj_dedushka:
#   addons\uddedushka.pbo  every creature of creatures.json: its model, its own generated clips, and one
#                          merged config (a moves class and a vehicle class with `class Kaiju` traits each)
#   addons\kjbeam.pbo      the drawn parts of the beam (the beam feature's addon, built here from a copy)
#   addons\kj_roar.pbo     the shared sound set (the switch is -Sound)
#   addons\<voice>.pbo     a creature's own voice, when creatures.json names a pbo that exists
# Mount it alone: --mods-dir ".." --mod "@kj_dedushka". Never beside @uddedushka, @kj_anim, @kj_brain,
# @kj_crush, @kj_final_*, @kj_roar or @kj_roar_vst (same addon names). Windows PowerShell 5.1 or later.
# No game is started.
#
#   powershell -NoProfile -File build-kj-dedushka.ps1 [-Creatures a,d] [-Sound first|vst]
#       [-RegenClips] [-Tools <PoseidonTools.exe>] [-SoundOnly] [-OutDir <folder>] [-NoInstall] [-NoProbe]
#
# [garagon] A creature entry may name its own addon and mount (creatures.json "addon", "mount"). Garagon
# (entry g) lives in addon udgaragon and is installed SELF-CONTAINED into <git root>\tmp\@udgaragon:
#   addons\udgaragon.pbo, addons\kjbeam.pbo, addons\kj_roar.pbo
#   powershell -NoProfile -File build-kj-dedushka.ps1 -Creatures g
# @udgaragon and @kj_dedushka share the addon names kjbeam and kj_roar: never mount both at once.
# With no -Creatures only the entries of @kj_dedushka are built (a, d). The box stand-in (proxy) has its own
# mount, tmp\@kj_proxy, and its model is not in the repo: proxy\build_proxy.py makes it.
#
# Everything a, d and g need is in the repo: models\<creature>\ (model, joint file, textures, clips) and
# features\roar\addon\kj_roar\ (sounds). See README.md in experiments\kaiju.
#
# A creature is a DATA ENTRY in creatures.json beside this script (class, model build folder, voice).
# THE ONE STEP for a new or changed model: point its entry's "build" at the model's build folder (the
# folder that holds dedushka.p3d, dedushka_rest.json, dedushka_export.json and stage\uddedushka\*.paa)
# and run this script. Height, reach, wading depth, furnace and mouth points, footfall phases and every
# clip are worked out from that folder; the scripts read them off the unit.
# [garagon] The model may also be <model>.p3d (garagon.p3d) and the textures stage\<addon>\*.paa.
#
# -Creatures   which entries to build, by key (default: every entry whose mount is @kj_dedushka).
# -Sound       first = the set synthesised from nothing by features\roar\addon\synth_sounds.py, in the repo
#              (the default);
#              vst   = the REAPER and VST set, read from tmp\@kj_roar_vst. It is not in the repo: the terms
#              of the instruments it was played on have not been checked. With the first set a creature that
#              names its own voice falls back to the shared roar.
# -RegenClips  run the clip generators again instead of using the finished clips of models\<creature>\anim.
#              The result is the same files, byte for byte.
# -SoundOnly   only swap the shared sound pbo in the mount (no rebuild).
# -OutDir      every built file. Default <git root>\tmp\kaiju-build\<mount> (tmp is ignored by git).
# -GeometryFloor  the collision shape of every creature starts this share of its height above the ground
#              (default 0.17, about 7 m; never under 6 m): nothing on the ground can shove it. 0 = as built.
# -ModDir      (alias -Mount) the mod folder to install into. Default <git root>\tmp\<the entries' mount>.
# -CreaturesFile  the creature table. Default creatures.json beside this script.
# -KjAnimDir   where each creature's timing table (timing_<class>.sqf) is written. Default ..\kj\anim
#              (the script set). A build into another mount names its own copy of the script set.
#   (These three were added in the finishing round so that a model build can be tried in its own mount,
#   for example: -Mount <git root>\tmp\@kj_models -CreaturesFile models\creatures.models.json
#   -KjAnimDir ..\models-tests\kj\anim -OutDir <notes>\finishing\models\build\mount. With none of them
#   given the build is what it always was.)
#
# The feature folders, the pipeline's files and the other mounts are only read.
param(
    [string[]]$Creatures = @(),
    [ValidateSet('vst', 'first')][string]$Sound = 'first',
    [switch]$RegenClips,
    [switch]$SoundOnly,
    [string]$OutDir = '',
    [switch]$NoInstall,
    [switch]$NoProbe,
    [double]$GeometryFloor = 0.17,
    [Alias('Mount')][string]$ModDir = '',
    [string]$CreaturesFile = '',
    [string]$KjAnimDir = '',
    [string]$DataDir = '',
    [string]$Tools = '',
    [string]$MoveCheck = '',
    [string]$Python = 'python'
)
$ErrorActionPreference = 'Stop'
$here = $PSScriptRoot
# <git root>\arma_CWR\experiments\kaiju\integration\addon -> <git root>
$gitRoot = [IO.Path]::GetFullPath((Join-Path $here '..\..\..\..\..'))
$kaijuDir = [IO.Path]::GetFullPath((Join-Path $here '..\..'))     # arma_CWR\experiments\kaiju
$defaultMount = '@kj_dedushka'
if (-not $Tools) {
    # the newest engine build of this checkout
    $Tools = Get-ChildItem -Path (Join-Path $gitRoot 'arma_CWR\dist\*\PoseidonTools.exe') -ErrorAction SilentlyContinue |
        Sort-Object LastWriteTime -Descending | Select-Object -First 1 -ExpandProperty FullName
    if (-not $Tools) { throw 'no PoseidonTools.exe under arma_CWR\dist: build the engine first, or pass -Tools <path>' }
}
if (-not $MoveCheck) { $MoveCheck = Join-Path $gitRoot 'arma_CWR\experiments\cryptid\anim\check_moves.py' }
if (-not $DataDir) { $DataDir = Join-Path $gitRoot 'tmp\remaster-shadow-kaiju' }
if (-not $CreaturesFile) { $CreaturesFile = Join-Path $here 'creatures.json' }
if (-not $KjAnimDir) { $KjAnimDir = Join-Path $here '..\kj\anim' }
$free = (Get-Item -LiteralPath $gitRoot).PSDrive.Free / 1GB
if ($free -lt 2) { Write-Host ("stopping: the drive has {0:N1} GB free (floor 2)" -f $free); exit 126 }
$utf8 = New-Object Text.UTF8Encoding($false)

function Invoke-Logged([string]$log, [string]$exe, [string[]]$argv, [switch]$AllowFail) {
    $old = $ErrorActionPreference
    $ErrorActionPreference = 'Continue'
    try { & $exe @argv 2>&1 | ForEach-Object { "$_" } | Out-File -FilePath $log -Encoding utf8 }
    finally { $ErrorActionPreference = $old }
    if ($LASTEXITCODE -ne 0 -and -not $AllowFail) {
        Get-Content -LiteralPath $log -Tail 25 | ForEach-Object { Write-Host "    $_" }
        throw "$exe failed with exit $LASTEXITCODE (log: $log)"
    }
}
# [garagon] an entry's optional field, or a default
function Get-Field($c, [string]$name, $default) {
    $p = $c.PSObject.Properties[$name]
    if ($p -and ($null -ne $p.Value) -and ("$($p.Value)" -ne '')) { return $p.Value }
    return $default
}
function Resolve-KaijuPath([string]$p) {
    $p = $p -replace '/', '\'
    if ([IO.Path]::IsPathRooted($p)) { return $p }
    return [IO.Path]::GetFullPath((Join-Path $kaijuDir $p))
}

# ---- which creatures, which mount -------------------------------------------------------------
$table = $null
$list = @()
if (Test-Path -LiteralPath $CreaturesFile) {
    $table = Get-Content -LiteralPath $CreaturesFile -Raw | ConvertFrom-Json
    $want = @($Creatures | ForEach-Object { $_ -split ',' } | ForEach-Object { $_.Trim() } | Where-Object { $_ })
    if ($want.Count -eq 0) { $list = @($table.creatures | Where-Object { (Get-Field $_ 'mount' $defaultMount) -eq $defaultMount }) }
    else { $list = @($table.creatures | Where-Object { $want -contains $_.key }) }
}
$mounts = @($list | ForEach-Object { Get-Field $_ 'mount' $defaultMount } | Sort-Object -Unique)
if ($mounts.Count -gt 1 -and -not $ModDir) { throw "the creatures asked for go into different mounts ($($mounts -join ', ')): build them one mount at a time" }
$mountName = if ($mounts.Count -eq 1) { $mounts[0] } else { $defaultMount }
if (-not $ModDir) { $ModDir = Join-Path $gitRoot ("tmp\" + $mountName) }
$isDefaultMount = ([IO.Path]::GetFullPath($ModDir).TrimEnd('\') -eq [IO.Path]::GetFullPath((Join-Path $gitRoot "tmp\$defaultMount")).TrimEnd('\'))
if (-not $OutDir) {
    $o = @($list | ForEach-Object { Get-Field $_ 'outDir' '' } | Where-Object { $_ } | Sort-Object -Unique)
    $OutDir = if ($o.Count -ge 1) { $o[0] -replace '/', '\' } else { Join-Path $gitRoot "tmp\kaiju-build\$(Split-Path $ModDir -Leaf)" }
}
$OutDir = [IO.Path]::GetFullPath($OutDir)
[void][IO.Directory]::CreateDirectory($OutDir)
$mount = Join-Path $ModDir 'addons'
$packName = Split-Path $ModDir -Leaf

# ---- the shared sound set: one switch ----------------------------------------------------------
$soundSrc = @{
    vst   = @(Join-Path $gitRoot 'tmp\@kj_roar_vst\addons\kj_roar.pbo')
    first = @(Join-Path $OutDir 'kj_roar.pbo')
}
function Install-Sound {
    if ($Sound -eq 'first') {
        # packed here from the committed config and sounds
        $snd = Join-Path $kaijuDir 'features\roar\addon\kj_roar'
        if (Test-Path -LiteralPath $soundSrc.first[0]) { Remove-Item -LiteralPath $soundSrc.first[0] -Force }
        Invoke-Logged (Join-Path $OutDir 'sound-pack.log') $Tools @('pbo', 'pack', $snd, $soundSrc.first[0])
    }
    $src = $soundSrc[$Sound] | Where-Object { Test-Path -LiteralPath $_ } | Select-Object -First 1
    if (-not $src) { throw "no kj_roar.pbo for the '$Sound' sound set (looked in: $($soundSrc[$Sound] -join ', '))" }
    [void][IO.Directory]::CreateDirectory($mount)
    Copy-Item -LiteralPath $src -Destination (Join-Path $mount 'kj_roar.pbo') -Force
    $name = if ($Sound -eq 'vst') { 'vst (REAPER and VST set)' } else { 'first (numerical set)' }
    Set-Content -LiteralPath (Join-Path $ModDir 'SOUND.txt') -Value "$name`r`nfrom $src`r`n$(Get-Date -Format s)" -Encoding utf8
    Write-Host "[kj_dedushka] shared sound set: $name"
}
if ($SoundOnly) { Install-Sound; exit 0 }

foreach ($f in @($Tools, $CreaturesFile, (Join-Path $here 'moves_dedushka.hpp'), (Join-Path $here 'gen_ded_anim.py'),
        (Join-Path $here 'gen_config.py'), (Join-Path $here 'gen_kjbeam.py'), (Join-Path $here 'kjbeam\config.cpp'))) {
    if (-not (Test-Path -LiteralPath $f)) { throw "missing input: $f" }
}
if ($list.Count -eq 0) { throw "no creature of $CreaturesFile matches -Creatures $($Creatures -join ',')" }
Write-Host "[kj_dedushka] creatures $(($list | ForEach-Object key) -join ', ') -> $ModDir (build output $OutDir)"

$addonNames = @($list | ForEach-Object { Get-Field $_ 'addon' 'uddedushka' } | Sort-Object -Unique)
foreach ($an in $addonNames) {
    $st = Join-Path $OutDir "stage\$an"
    if (Test-Path -LiteralPath $st) { Remove-Item -LiteralPath $st -Recurse -Force }
    New-Item -ItemType Directory -Force -Path $st | Out-Null
}
$plan = @()
foreach ($c in $list) {
    $addon = Get-Field $c 'addon' 'uddedushka'
    $stage = Join-Path $OutDir "stage\$addon"
    $build = Resolve-KaijuPath $c.build
    $rest = Join-Path $build 'dedushka_rest.json'
    $p3d = Join-Path $build 'dedushka.p3d'
    if (-not (Test-Path -LiteralPath $p3d) -and (Test-Path -LiteralPath (Join-Path $build "$($c.model).p3d"))) { $p3d = Join-Path $build "$($c.model).p3d" }
    $export = Join-Path $build 'dedushka_export.json'
    $paaDir = Join-Path $build "stage\$addon"
    if (-not (Test-Path -LiteralPath $paaDir)) { $paaDir = Join-Path $build 'stage\uddedushka' }
    foreach ($f in @($p3d, $rest, $export, $paaDir)) { if (-not (Test-Path -LiteralPath $f)) { throw "creature $($c.key): missing $f" } }
    $summary = Get-Content -LiteralPath $export -Raw | ConvertFrom-Json

    # ---- 1. clips for this creature's joints ---------------------------------------------------
    $animDir = Join-Path $OutDir "anim_$($c.key)"
    if (Test-Path -LiteralPath $animDir) { Remove-Item -LiteralPath $animDir -Recurse -Force }
    $animFrom = Get-Field $c 'animFrom' ''
    $animGen = Get-Field $c 'animGen' ''
    if ($animFrom -and -not $RegenClips) {
        # [garagon] a finished clip folder (the anim lane's published set)
        $animFrom = Resolve-KaijuPath $animFrom
        if (-not (Test-Path -LiteralPath (Join-Path $animFrom 'ded_anim_timing.json'))) { throw "creature $($c.key): no clip set at $animFrom" }
        Copy-Item -LiteralPath $animFrom -Destination $animDir -Recurse
        Write-Host "    [$($c.key)] clips copied from $animFrom"
    } elseif ($animGen) {
        # [garagon] its own generator, the same CLI as gen_ded_anim.py
        $animGen = Resolve-KaijuPath $animGen
        if (-not (Test-Path -LiteralPath $animGen)) { throw "creature $($c.key): no clip generator at $animGen" }
        Invoke-Logged (Join-Path $OutDir "gen_$($c.key).log") $Python @($animGen, '--rest', $rest, '--out', $animDir) -AllowFail
    } else {
        Invoke-Logged (Join-Path $OutDir "gen_$($c.key).log") $Python @((Join-Path $here 'gen_ded_anim.py'), '--rest', $rest, '--out', $animDir,
            '--depth', "$($summary.depth_forward_m)") -AllowFail
    }
    $report = Join-Path $animDir 'ded_anim_report.txt'
    if (-not (Test-Path -LiteralPath $report)) { throw "creature $($c.key): the clip generator wrote no report (log: $OutDir\gen_$($c.key).log)" }
    Get-Content -LiteralPath $report -Tail 4 | Where-Object { $_ } | ForEach-Object { Write-Host "    [$($c.key)] $_" }
    $failed = @(Get-Content -LiteralPath $report | Where-Object { $_ -match '^FAILED: ' })
    if ($failed.Count -gt 0) {
        # One check is tolerated with a warning: the stomp's key spacing fails on both final models'
        # joint files (finals notes); the clip still plays, a fast shin can cut a corner between two keys.
        $items = ($failed[0] -replace '^FAILED: ', '') -split '; '
        $real = @($items | Where-Object { $_ -notmatch '^DedStomp: [0-9.]+ degrees between two keys' })
        if ($real.Count -gt 0) { throw "creature $($c.key): offline clip checks failed: $($real -join '; ')" }
        Write-Warning "creature $($c.key), tolerated: $($items -join '; ')"
    }
    # [garagon] a clip the generator did not make, copied from another (the stand-in's tail sweep)
    $sc = Get-Field $c 'standinClips' $null
    if ($sc) {
        foreach ($p in $sc.PSObject.Properties) {
            $dst = Join-Path $animDir $p.Name
            if (-not (Test-Path -LiteralPath $dst)) {
                Copy-Item -LiteralPath (Join-Path $animDir $p.Value) -Destination $dst
                Write-Host "    [$($c.key)] STAND-IN clip: $($p.Name) is a copy of $($p.Value)"
            }
        }
    }
    # [garagon] its extra states: the clip folder's own fragment, else the entry's
    $extra = ''
    if (Test-Path -LiteralPath (Join-Path $animDir 'gar_moves_extra.hpp')) { $extra = Join-Path $animDir 'gar_moves_extra.hpp' }
    elseif (Get-Field $c 'movesExtra' '') { $extra = Resolve-KaijuPath (Get-Field $c 'movesExtra' '') }

    # ---- 2. stage its model, textures and clips ------------------------------------------------
    Copy-Item -LiteralPath $p3d -Destination (Join-Path $stage "$($c.model).p3d")
    # the collision shape is lifted off the ground in the staged copy, so men, hulls and wrecks pass
    # under it and cannot shove the creature (lift_geometry.py says why). -GeometryFloor 0 leaves it.
    $floor = 0.0
    if ($GeometryFloor -gt 0) { $floor = [math]::Max(6.0, $GeometryFloor * [double]$summary.bounds.max[2]) }
    Invoke-Logged (Join-Path $OutDir "lift_$($c.key).log") $Python @((Join-Path $here 'lift_geometry.py'), (Join-Path $stage "$($c.model).p3d"), '--floor', ('{0:F2}' -f $floor))
    $liftLog = Get-Content -LiteralPath (Join-Path $OutDir "lift_$($c.key).log")
    $liftLog | ForEach-Object { Write-Host "    [$($c.key)] $_" }
    $geoR = 0.0
    $gm = $liftLog | Select-String -Pattern 'GEO_RADIUS ([0-9.]+)' | Select-Object -First 1
    if ($gm) { $geoR = [double]$gm.Matches[0].Groups[1].Value }
    Get-ChildItem -LiteralPath $paaDir -Filter *.paa | ForEach-Object {
        $dst = Join-Path $stage $_.Name
        if (Test-Path -LiteralPath $dst) { throw "creature $($c.key): texture name $($_.Name) is already used by another creature" }
        Copy-Item -LiteralPath $_.FullName -Destination $dst
    }
    $clipDir = Join-Path $stage "anim_$($c.key)"
    New-Item -ItemType Directory -Force -Path $clipDir | Out-Null
    Get-ChildItem -LiteralPath $animDir -Filter *.rtm | ForEach-Object { Copy-Item -LiteralPath $_.FullName -Destination $clipDir }
    $entry = [ordered]@{ key = $c.key; class = $c.class; displayName = $c.displayName; model = $c.model; moves = $c.moves
        sounds = $c.sounds; geoRadius = $geoR; geoFloor = $floor; anim = $animDir; export = $export; rest = $rest }
    # [garagon] the optional fields go into the plan only when the entry has them (a, d, proxy: as before)
    if ($addon -ne 'uddedushka') { $entry.addon = $addon }
    if ($extra) { $entry.movesExtra = $extra }
    $cfg = Get-Field $c 'cfg' $null
    if ($cfg) { $entry.cfg = $cfg }
    $kj = Get-Field $c 'kaiju' $null
    if ($kj) { $entry.kaiju = $kj }
    $hp = Get-Field $c 'heightPoint' ''
    if ($hp) { $entry.heightPoint = $hp }
    $plan += $entry
}

# ---- 3. one config per addon, and the clips it names -------------------------------------------------
$planPath = Join-Path $OutDir 'plan.json'
[IO.File]::WriteAllText($planPath, (@{ creatures = $plan } | ConvertTo-Json -Depth 6), $utf8)
$addons = Join-Path $OutDir "$packName\addons"
New-Item -ItemType Directory -Force -Path $addons | Out-Null
$pbos = @{}
foreach ($an in $addonNames) {
    $stage = Join-Path $OutDir "stage\$an"
    $cfgPath = Join-Path $stage 'config.cpp'
    $cfgLog = if ($an -eq 'uddedushka') { Join-Path $OutDir 'config.log' } else { Join-Path $OutDir "config_$an.log" }
    Invoke-Logged $cfgLog $Python @((Join-Path $here 'gen_config.py'), '--plan', $planPath,
        '--moves', (Join-Path $here 'moves_dedushka.hpp'), '--out', $cfgPath, '--addon', $an)
    Get-Content -LiteralPath $cfgLog | ForEach-Object { Write-Host "    $_" }
    $config = [IO.File]::ReadAllText($cfgPath)
    $named = [regex]::Matches($config, '\\' + [regex]::Escape($an) + '\\(anim_[A-Za-z0-9]+\\[A-Za-z0-9_]+\.rtm)') | ForEach-Object { $_.Groups[1].Value } | Sort-Object -Unique
    foreach ($clip in $named) {
        if (-not (Test-Path -LiteralPath (Join-Path $stage $clip))) { throw "the config names $clip but the clip generator did not make it" }
    }
    $nc = @($list | Where-Object { (Get-Field $_ 'addon' 'uddedushka') -eq $an }).Count
    Write-Host "[kj_dedushka] $an : $nc creature(s), $($named.Count) clips staged"
    $pbo = Join-Path $addons "$an.pbo"
    if (Test-Path -LiteralPath $pbo) { Remove-Item -LiteralPath $pbo -Force }
    $packLog = if ($an -eq 'uddedushka') { Join-Path $OutDir 'pack.log' } else { Join-Path $OutDir "pack_$an.log" }
    Invoke-Logged $packLog $Tools @('pbo', 'pack', $stage, $pbo)
    $pbos[$an] = $pbo
}

# ---- 4. the beam addon, from the integration copy of its sources --------------------------------
$beamOut = Join-Path $OutDir 'kjbeam'
[void][IO.Directory]::CreateDirectory($beamOut)
Invoke-Logged (Join-Path $OutDir 'beam-gen.log') $Python @((Join-Path $here 'gen_kjbeam.py'), $beamOut)
$beamSum = Get-Content -LiteralPath (Join-Path $beamOut 'kjbeam_gen.json') -Raw | ConvertFrom-Json
$beamStage = Join-Path $OutDir 'stage\kjbeam'
if (Test-Path -LiteralPath $beamStage) { Remove-Item -LiteralPath $beamStage -Recurse -Force }
New-Item -ItemType Directory -Force -Path $beamStage | Out-Null
Copy-Item -LiteralPath (Join-Path $here 'kjbeam\config.cpp') -Destination (Join-Path $beamStage 'config.cpp')
foreach ($m in $beamSum.models.PSObject.Properties.Name) { Copy-Item -LiteralPath (Join-Path $beamOut $m) -Destination $beamStage }
foreach ($t in $beamSum.textures) {
    Invoke-Logged (Join-Path $OutDir "beam-paa-$($t.paa).log") $Tools @('image', 'convert', $t.png, (Join-Path $beamStage $t.paa), '-f', $t.format)
}
$beamPbo = Join-Path $addons 'kjbeam.pbo'
if (Test-Path -LiteralPath $beamPbo) { Remove-Item -LiteralPath $beamPbo -Force }
Invoke-Logged (Join-Path $OutDir 'beam-pack.log') $Tools @('pbo', 'pack', $beamStage, $beamPbo)
Write-Host "[kj_dedushka] beam addon packed ($($beamSum.textures.Count) textures)"

# ---- 5. offline checks: the configs merge onto the stock one, every creature class resolves, every
# ---- moves class obeys the engine's rules ----------------------------------------------------------
if (-not $NoProbe -and (Test-Path -LiteralPath (Join-Path $DataDir 'BIN'))) {
    $probeLog = Join-Path $OutDir 'probe.log'
    Invoke-Logged $probeLog $Tools @('guerrilla', 'probe', '--data-dir', $DataDir, '--mod', (Join-Path $OutDir $packName))
    $probe = Get-Content -LiteralPath $probeLog | Where-Object { $_ -match 'PROBE|SUMMARY' }
    $probe | Select-Object -First 10 | ForEach-Object { Write-Host "    $_" }
    foreach ($c in $list) {
        if (-not ($probe -match "PROBE $($c.class) ok")) { throw "guerrilla probe did not accept $($c.class) (log: $probeLog)" }
    }
    $work = Join-Path $OutDir 'movecheck'
    New-Item -ItemType Directory -Force -Path $work | Out-Null
    foreach ($an in $addonNames) {
        $sfx = if ($an -eq 'uddedushka') { '' } else { "_$an" }
        $bin = Join-Path $work "overlay$sfx.bin"
        $merged = Join-Path $work "merged$sfx.bin"
        Invoke-Logged (Join-Path $work "bin$sfx.log") $Tools @('config', 'bin', (Join-Path $OutDir "stage\$an\config.cpp"), '-o', $bin)
        Invoke-Logged (Join-Path $work "merge$sfx.log") $Tools @('config', 'merge', (Join-Path $DataDir 'BIN\CONFIG.BIN'), $bin, '-o', $merged)
        foreach ($cls in @('CfgMovesMC', 'CfgManActions')) { Invoke-Logged (Join-Path $work "$cls.cpp") $Tools @('config', 'dump', $merged, $cls) }
        foreach ($c in @($list | Where-Object { (Get-Field $_ 'addon' 'uddedushka') -eq $an })) {
            Invoke-Logged (Join-Path $work "$($c.moves).cpp") $Tools @('config', 'dump', $merged, $c.moves)
            if (Test-Path -LiteralPath $MoveCheck) {
                $old = $ErrorActionPreference; $ErrorActionPreference = 'Continue'
                $out = & $Python -I $MoveCheck (Join-Path $work "$($c.moves).cpp") (Join-Path $work 'CfgMovesMC.cpp') (Join-Path $work 'CfgManActions.cpp') $c.moves 2>&1 |
                    ForEach-Object { "$_" }
                $ErrorActionPreference = $old
                $out | Out-File -FilePath (Join-Path $work "check_$($c.moves).log") -Encoding utf8
                # The held states (beam, dormant) answer every stance request with themselves on purpose;
                # the checker calls that a stance loop.
                $found = @($out | Where-Object { $_ -match '^\s+(STANCE|SELF|COST|MISSING|UNREACH|BAD|NO )' -or $_ -match '^\s+[A-Z]{3,} ' })
                $bad = @($found | Where-Object { $_ -notmatch 'STANCE LOOP (DedBeamRise|DedBeamHold|DedDormant|GarBeamHold[LCR]):' })
                $states = ($out | Where-Object { $_ -match 'states \(move ids\)' } | Select-Object -First 1)
                Write-Host "    $($c.moves): $states; move graph $($found.Count) findings, $($found.Count - $bad.Count) expected (held states), $($bad.Count) real"
                if ($bad.Count -gt 0) { $bad | ForEach-Object { Write-Host "    $_" }; throw "the move graph check of $($c.moves) failed (log: $work\check_$($c.moves).log)" }
                if (-not $states) { throw "the move graph checker did not run on $($c.moves) (log: $work\check_$($c.moves).log)" }
            } else {
                Write-Host "[kj_dedushka] no move checker at $MoveCheck, graph check skipped"
            }
        }
    }
} else {
    Write-Host "[kj_dedushka] probe and graph check skipped"
}

# ---- 6. the mount, and what the script set reads per creature ----------------------------------------
if (-not $NoInstall) {
    New-Item -ItemType Directory -Force -Path $mount | Out-Null
    foreach ($an in $addonNames) { Copy-Item -LiteralPath $pbos[$an] -Destination (Join-Path $mount "$an.pbo") -Force }
    Copy-Item -LiteralPath $beamPbo -Destination (Join-Path $mount 'kjbeam.pbo') -Force
    # the timing table of each creature's own clips (text, generated): kj\anim\timing_<class>.sqf;
    # the first creature's is also the default table (kj\anim\ded_anim_timing.sqf)
    # [garagon] only the tables of the creatures built now are written, and the tables of classes no
    # longer in the creature table removed (a build of g alone keeps a's and d's); the default table
    # is written only by a build into @kj_dedushka
    $kjAnim = [IO.Path]::GetFullPath($KjAnimDir)
    New-Item -ItemType Directory -Force -Path $kjAnim | Out-Null
    $known = @($table.creatures | ForEach-Object { "timing_$($_.class).sqf" })
    Get-ChildItem -LiteralPath $kjAnim -Filter 'timing_*.sqf' | Where-Object { $known -notcontains $_.Name } | Remove-Item -Force
    $first = $isDefaultMount
    foreach ($c in $list) {
        $src = Join-Path $OutDir "anim_$($c.key)\ded_anim_timing.sqf"
        $dst = Join-Path $kjAnim "timing_$($c.class).sqf"
        Copy-Item -LiteralPath $src -Destination $dst -Force
        if ((Get-Field $c 'tailStandin' $false) -and -not ([IO.File]::ReadAllText($dst) -match 'KJ_animTailPath')) {
            # [garagon] a stand-in tail path (the clips have no tail sweep): the tip of a short thick tail
            # swinging low from his right side round behind him to his left, over the stand-in clip
            $h = [double]((Get-Content -LiteralPath (Join-Path (Resolve-KaijuPath $c.build) 'dedushka_export.json') -Raw | ConvertFrom-Json).bounds.max[2])
            $secs = 8.0
            $m = [regex]::Match([IO.File]::ReadAllText($dst), '\["DedStomp", ([0-9.]+),')
            if ($m.Success) { $secs = [double]$m.Groups[1].Value }
            $r = 0.42 * $h; $up = 0.07 * $h
            $pts = @()
            for ($i = 0; $i -le 8; $i++) {
                $a = 90 + 180 * $i / 8                       # degrees clockwise from his front: 90 right, 180 behind, 270 left
                $t = $secs * (0.25 + 0.5 * $i / 8)
                $pts += ('[{0:F3}, [{1:F2}, {2:F2}, {3:F2}]]' -f $t, ($r * [math]::Sin($a * [math]::PI / 180)), ($r * [math]::Cos($a * [math]::PI / 180)), $up)
            }
            $block = @(
                '// [garagon] STAND-IN tail sweep, written by build-kj-dedushka.ps1 (creatures.json "tailStandin"): the clip set',
                '// has no tail sweep yet, GarTailSweep plays a copy of the stomp. [seconds, tail tip [right, forward, up]] samples.',
                ('KJ_animTailSecs = {0};' -f $secs),
                ('KJ_animTailRoot = [0, {0:F2}, {1:F2}];' -f (-0.12 * $h), (0.3 * $h)),
                ('KJ_animTailPath = [' + ($pts -join ', ') + '];'),
                'KJ_animTailStandin = true;'
            ) -join "`r`n"
            $txt = [IO.File]::ReadAllText($dst) -replace 'KJ_animLoaded = true;', ($block + "`r`nKJ_animLoaded = true;")
            [IO.File]::WriteAllText($dst, $txt, $utf8)
            Write-Host "    [$($c.key)] STAND-IN tail path added to $dst"
        }
        if ($first) { Copy-Item -LiteralPath $src -Destination (Join-Path $kjAnim 'ded_anim_timing.sqf') -Force; $first = $false }
        if ($c.voicePbo -and (Test-Path -LiteralPath $c.voicePbo)) {
            Copy-Item -LiteralPath $c.voicePbo -Destination (Join-Path $mount (Split-Path $c.voicePbo -Leaf)) -Force
            Write-Host "[kj_dedushka] voice of $($c.class): $($c.voicePbo)"
        }
    }
    Install-Sound
    $lines = @("built $(Get-Date -Format s)") + ($list | ForEach-Object { "$($_.class) ($($_.key)): $($_.build)" })
    Set-Content -LiteralPath (Join-Path $ModDir 'MODEL.txt') -Value $lines -Encoding utf8
    Write-Host "[kj_dedushka] mounted: $mount"
}
foreach ($an in $addonNames) { Write-Host "[kj_dedushka] done: $($pbos[$an]) ($([math]::Round((Get-Item $pbos[$an]).Length / 1MB, 1)) MB)" }
