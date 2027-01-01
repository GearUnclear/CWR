# Runs priest tri tests (one or several, one game at a time) under the shared machine game slots.
# Windows PowerShell 5.1. Adapted from the hen's run-hen.ps1 (read only; not edited).
#
#   powershell -NoProfile -ExecutionPolicy Bypass -File run-priest.ps1 -Test priest_spawn[,priest_moves,...] [-Priest]
#              [-Width 1920 -Height 1080] [-Env "K=V;K2=V2"] [-Name label] [-RelativeMission] [-KeepMount]
#
# -Test: one or more .test.sqf paths (absolute, or bare names / paths relative to ..\tests), comma separated. Each
#   .test.toml must sit beside its .test.sqf. All of them run in ONE tri call (-j1: one game at a time, one slot held
#   for the whole batch), so a batch queues once.
# Each test pair is copied into the run folder <runs>\<name>-<stamp>\test\ and the copy's toml is rewritten:
#   - mission = a relative path is made absolute against the priest-build arma_CWR root (tri resolves a relative
#     mission against ITS current directory; see the hen's infra\NOTES.md). -RelativeMission keeps it relative (tri
#     runs with the priest-build arma_CWR root as its current directory either way).
#   - --width / --height replaced when -Width / -Height are given.
#   - -Priest SNAPSHOTS mount\@udpriest into <run>\mount\@udpriest and appends
#     --mods-dir <run>/mount --mod @udpriest (absolute), so a rebuild of the pbo never hits a running game.
#     Refuses to start when the pbo is missing. The snapshot is deleted after the run (its SHA256 and the mount's
#     READY.txt first line go into run.json) unless -KeepMount.
# Slot protocol copied from run-hen.ps1 / run-scout.ps1: one GAME.slotN file in the FIRE-SPREAD direct folder, waits
# while OWNER-HOLD.txt exists, all slots are taken, max PoseidonGame processes of anyone run, or D: has under
# BaseFreeGB (25) + 15 GB per running game; then tri (--retries 0 -j1 --global-slots <max> --render gl33) through the
# hidden-desktop wrapper, and frees the slot. --nosound comes from the toml.
# Ownership: the wrapper is started as a child process whose PID we know; while it runs, every PoseidonGame whose
# parent chain reaches that PID is recorded (PID + creation time, also in owned-pids.txt). Afterwards only those
# PIDs (still alive, same creation time) are stopped. Other games on the same data dir (the anim agent's) are never
# touched, and nothing is ever stopped globally.
# Output: tri.log, cmd.txt, env.txt, owned-pids.txt, run.json, the test copies, and tri's per-test folders
# (screenshots, game logs). triRecord dumps are encoded to mp4 (crf 18) and deleted; *.bmp is deleted.
# Exit code = tri's.
param(
    [int]$BaseFreeGB = 25,
    [Parameter(Mandatory)][string[]]$Test,
    [string]$Name = '',
    [int]$Width = 0,
    [int]$Height = 0,
    [switch]$Priest,
    [switch]$KeepMount,
    [switch]$RelativeMission,
    [string]$Env = '',
    [int]$TimeoutSec = 0,
    [int]$MaxWaitSec = 14400,
    [string]$Runs = 'D:\Arma_CWA_worktrees\kaiju-notes\priest\runs',
    [string]$Mount = 'D:\Arma_CWA_worktrees\kaiju-notes\priest\mount',
    [string]$SrcRoot = 'D:\Arma_CWA_worktrees\priest-build\arma_CWR',
    [string]$GameDir = 'D:\Arma_CWA_worktrees\video-production\arma_CWR\dist\video-rwdi',
    [string]$DataDir = 'D:\Arma_CWA\tmp\remaster-shadow-priest',
    [string]$Tri = 'D:\Arma_CWA_worktrees\video-production\arma_CWR\target\debug\tri.exe',
    [string]$Wrapper = 'D:\Arma_CWA\tmp\tri-hidden-desktop.ps1',
    [string]$StopOwned = 'D:\Arma_CWA_worktrees\video-production\arma_CWR\tools\stop-owned-games.ps1',
    [string]$SlotDir = 'D:\Arma_CWA_worktrees\graphics-remaster\tmp\perf-squad\items\FIRE-SPREAD\direct',
    [string]$HoldFile = 'D:\Arma_CWA_worktrees\graphics-remaster\tmp\perf-squad\queue\OWNER-HOLD.txt'
)
$ErrorActionPreference = 'Stop'
$here = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
$utf8 = New-Object Text.UTF8Encoding $false
# ---- the test pairs
$tests = @($Test | ForEach-Object { $_ -split '[,;\s]+' } | Where-Object { $_ })
$pairs = @()
foreach ($t in $tests) {
    $src = $t
    if (-not $src.EndsWith('.test.sqf')) { $src = "$src.test.sqf" }
    if (-not [IO.Path]::IsPathRooted($src)) {
        $cand = Join-Path (Join-Path $here 'tests') $src
        if (Test-Path -LiteralPath $cand) { $src = $cand } else { $src = Join-Path (Get-Location) $src }
    }
    $src = [IO.Path]::GetFullPath($src)
    $pairs += , @($src, ($src -replace '\.test\.sqf$', '.test.toml'))
}
$need = @($Tri, $Wrapper, (Join-Path $GameDir 'PoseidonGame.exe'), (Join-Path $DataDir 'BIN'), (Join-Path $SlotDir 'max-games.txt'))
foreach ($p in $pairs) { $need += $p[0]; $need += $p[1] }
foreach ($f in $need) { if (-not (Test-Path -LiteralPath $f)) { Write-Host "missing: $f"; exit 2 } }
$bases = @($pairs | ForEach-Object { [IO.Path]::GetFileName($_[0]) -replace '\.test\.sqf$', '' })
if (-not $Name) { $Name = $(if ($bases.Count -eq 1) { $bases[0] } else { 'batch_' + ($bases -join '+') }) }
if ($Name.Length -gt 60) { $Name = $Name.Substring(0, 60) }
$srcPbo = Join-Path $Mount '@udpriest\addons\udpriest.pbo'
$ready = ''
if ($Priest) {
    if (-not (Test-Path -LiteralPath $srcPbo)) { Write-Host "missing priest mount: $srcPbo"; exit 2 }
    $rf = Join-Path $Mount 'READY.txt'
    if (Test-Path -LiteralPath $rf) { $ready = ((Get-Content -LiteralPath $rf -Raw) -split "`r?`n")[0].Trim() }
}
$stamp = Get-Date -Format 'MMdd-HHmmss'
$out = Join-Path $Runs "$Name-$stamp"
$tdir = Join-Path $out 'test'
[void][IO.Directory]::CreateDirectory($tdir)
$log = Join-Path $out 'tri.log'
# ---- the mount snapshot
$snapMount = Join-Path $out 'mount'
$pboHash = ''; $pboSize = 0
if ($Priest) {
    [void][IO.Directory]::CreateDirectory($snapMount)
    Copy-Item -LiteralPath (Join-Path $Mount '@udpriest') -Destination $snapMount -Recurse
    $snapPbo = Join-Path $snapMount '@udpriest\addons\udpriest.pbo'
    if (-not (Test-Path -LiteralPath $snapPbo)) { Write-Host "snapshot failed: $snapPbo"; exit 2 }
    $pboHash = (Get-FileHash -LiteralPath $snapPbo -Algorithm SHA256).Hash
    $pboSize = (Get-Item -LiteralPath $snapPbo).Length
    Write-Host "mount snapshot $snapPbo ($pboSize bytes, sha256 $pboHash, READY '$ready')"
}
# ---- copy and rewrite each toml
$tomlTimeoutSum = 0
$missions = @()
$copies = @()
foreach ($p in $pairs) {
    $testCopy = Join-Path $tdir ([IO.Path]::GetFileName($p[0]))
    Copy-Item -LiteralPath $p[0] -Destination $testCopy
    $copies += $testCopy
    $tomlTimeout = 600
    $outLines = New-Object Collections.Generic.List[string]
    foreach ($ln in [IO.File]::ReadAllLines($p[1])) {
        if ($ln -match '^\s*mission\s*=\s*"(.*)"\s*$') {
            $m = $Matches[1]
            if ((-not $RelativeMission) -and (-not [IO.Path]::IsPathRooted($m))) {
                $m = ([IO.Path]::GetFullPath((Join-Path $SrcRoot $m))) -replace '\\', '/'
            }
            $missions += $m
            $outLines.Add("mission = `"$m`"")
            continue
        }
        if ($ln -match '^\s*timeout\s*=\s*(\d+)') { $tomlTimeout = [int]$Matches[1] }
        if ($ln -match '^\s*extra_args\s*=') {
            $args0 = @([regex]::Matches($ln, '"((?:[^"\\]|\\.)*)"') | ForEach-Object { $_.Groups[1].Value })
            $a = New-Object Collections.Generic.List[string]
            for ($i = 0; $i -lt $args0.Count; $i++) {
                $v = $args0[$i]
                if (($Width -gt 0 -and $v -eq '--width') -or ($Height -gt 0 -and $v -eq '--height') -or ($Priest -and ($v -eq '--mods-dir' -or $v -eq '--mod'))) { $i++; continue }
                $a.Add($v)
            }
            if ($Width -gt 0) { $a.Add('--width'); $a.Add("$Width") }
            if ($Height -gt 0) { $a.Add('--height'); $a.Add("$Height") }
            if ($Priest) { $a.Add('--mods-dir'); $a.Add(($snapMount -replace '\\', '/')); $a.Add('--mod'); $a.Add('@udpriest') }
            $outLines.Add('extra_args = [' + (($a | ForEach-Object { '"' + $_ + '"' }) -join ', ') + ']')
            continue
        }
        $outLines.Add($ln)
    }
    [IO.File]::WriteAllLines((Join-Path $tdir ([IO.Path]::GetFileName($p[1]))), $outLines, $utf8)
    $tomlTimeoutSum += $tomlTimeout
}
if ($TimeoutSec -le 0) { $TimeoutSec = $tomlTimeoutSum + 3600 }
# ---- env
foreach ($kv in ($Env -split ';')) {
    if ($kv -match '^\s*([A-Za-z0-9_]+)=(.*)$') { [Environment]::SetEnvironmentVariable($Matches[1], $Matches[2], 'Process'); Write-Host "env $($Matches[1])=$($Matches[2])" }
}
[IO.File]::WriteAllText((Join-Path $out 'env.txt'), $Env, $utf8)
# ---- slots (same protocol as run-hen.ps1 / run-scout.ps1)
$agentName = "priest-$Name"
$slotLog = Join-Path $SlotDir 'run-locked.log'
$me = Get-Process -Id $PID
function SlotLog($m) {
    $line = "$(Get-Date -Format 'yyyy-MM-dd HH:mm:ss') [$agentName] $m"
    Write-Host $line
    $share = [IO.FileShare]([int][IO.FileShare]::ReadWrite -bor [int][IO.FileShare]::Delete)
    for ($t = 0; $t -lt 5; $t++) {
        try {
            $fs = New-Object IO.FileStream($slotLog, [IO.FileMode]::Append, [IO.FileAccess]::Write, $share)
            $b = (New-Object Text.UTF8Encoding $false).GetBytes("$line`r`n"); $fs.Write($b, 0, $b.Length); $fs.Close(); return
        } catch { Start-Sleep -Milliseconds 200 }
    }
}
function SlotHeld($p) {
    if (-not (Test-Path $p)) { return $false }
    $h = (Get-Content -Raw $p -ErrorAction SilentlyContinue) -split ';'
    $it = Get-Item $p -ErrorAction SilentlyContinue
    if (-not $it) { return $false }
    $age = ((Get-Date) - $it.LastWriteTime).TotalSeconds
    if ($h.Count -lt 3) {
        if ($age -lt 30) { return $true }
        SlotLog "stale slot removed ($(Split-Path -Leaf $p), unreadable)"; Remove-Item $p -Force -ErrorAction SilentlyContinue; return $false
    }
    $hp = Get-Process -Id ([int]$h[1]) -ErrorAction SilentlyContinue
    $dead = (-not $hp) -or ([Math]::Abs(($hp.StartTime - [datetime]::Parse($h[2])).TotalSeconds) -gt 1)
    if (($age -ge 30) -and $dead) { SlotLog "stale slot removed ($(Split-Path -Leaf $p): $($h -join ';'))"; Remove-Item $p -Force -ErrorAction SilentlyContinue; return $false }
    return $true
}
function SlotTry($p) {
    try {
        $fs = [IO.File]::Open($p, 'CreateNew', 'Write', 'None')
        $b = [Text.Encoding]::UTF8.GetBytes("$agentName;$PID;$($me.StartTime.ToString('o'))")
        $fs.Write($b, 0, $b.Length); $fs.Close(); return $true
    } catch { return $false }
}
$t0 = Get-Date
$mySlot = ''; $said = ''; $waited = 0; $max = 1
while (-not $mySlot) {
    try { $max = [int]((Get-Content -Raw (Join-Path $SlotDir 'max-games.txt')).Trim()) } catch { $max = 1 }
    if ($max -lt 1) { $max = 1 }
    if (Test-Path -LiteralPath $HoldFile) { $why = 'owner hold' }
    else {
        $slots = @(1..$max | ForEach-Object { Join-Path $SlotDir "GAME.slot$_" })
        $taken = @($slots | Where-Object { SlotHeld $_ }).Count + $(if (SlotHeld (Join-Path $SlotDir 'GAME.lock')) { 1 } else { 0 })
        $games = @(Get-Process -Name 'PoseidonGame*' -ErrorAction SilentlyContinue)
        $freeGB = (Get-PSDrive D).Free / 1GB
        $why = ''
        if ($taken -ge $max) { $why = "all $max slot(s) taken" }
        elseif ($games.Count -ge $max) { $why = "$($games.Count) PoseidonGame running (max $max)" }
        elseif ($freeGB -lt ($BaseFreeGB + 15 * $games.Count)) { $why = ('D: has {0:N1} GB free, need {1}' -f $freeGB, ($BaseFreeGB + 15 * $games.Count)) }
        if (-not $why) {
            foreach ($s in $slots) { if (-not (SlotHeld $s) -and (SlotTry $s)) { $mySlot = $s; break } }
            if (-not $mySlot) { $why = 'lost the race for a slot' }
        }
    }
    if ($mySlot) { break }
    if ($why -ne $said) { SlotLog "waiting: $why"; $said = $why }
    Start-Sleep -Seconds 10
    $waited += 10
    if ($waited -gt $MaxWaitSec) { SlotLog "gave up after $MaxWaitSec s: $why"; exit 125 }
}
$cmd = "$Tri test --retries 0 -j1 --global-slots $max --render gl33 --game-dir $GameDir --data-dir $DataDir --output-dir $out " + ($copies -join ' ')
[IO.File]::WriteAllText((Join-Path $out 'cmd.txt'), "cwd $SrcRoot`r`n$cmd`r`n", $utf8)
SlotLog "slot taken ($(Split-Path -Leaf $mySlot)), running $Name ($($copies.Count) test(s), tri --global-slots $max)"
# ---- run the wrapper as a child we know, and record every game under it
$owned = @{}
$ownedFile = Join-Path $out 'owned-pids.txt'
function ScanOwned([int]$root) {
    try {
        $all = @{}
        foreach ($q in @(Get-CimInstance Win32_Process -Property ProcessId, ParentProcessId, Name, CreationDate, CommandLine -ErrorAction Stop)) { $all[[int]$q.ProcessId] = $q }
        foreach ($g in @($all.Values | Where-Object { $_.Name -ieq 'PoseidonGame.exe' })) {
            $gid = [int]$g.ProcessId
            if ($owned.ContainsKey($gid)) { continue }
            $cur = $g; $seen = @{}; $mine = $false
            while ($cur) {
                $id = [int]$cur.ProcessId
                if ($seen.ContainsKey($id)) { break }
                $seen[$id] = $true
                $pp = [int]$cur.ParentProcessId
                if (-not $all.ContainsKey($pp)) { break }
                $par = $all[$pp]
                if ($par.CreationDate -and $cur.CreationDate -and $par.CreationDate -gt $cur.CreationDate) { break }
                if ($pp -eq $root) { $mine = $true; break }
                $cur = $par
            }
            if ($mine) {
                $owned[$gid] = $g.CreationDate
                $line = "$gid;$($g.CreationDate.ToString('o'));$(Get-Date -Format o);$($g.CommandLine)"
                [IO.File]::AppendAllText($ownedFile, "$line`r`n", $utf8)
                Write-Host "owned game pid $gid started $($g.CreationDate.ToString('HH:mm:ss'))"
            }
        }
    } catch { Write-Host "owned scan failed: $($_.Exception.Message)" }
}
$tRun = Get-Date
$code = -999
try {
    $psi = New-Object Diagnostics.ProcessStartInfo
    $psi.FileName = (Get-Command powershell.exe).Source
    $psi.Arguments = "-NoProfile -ExecutionPolicy Bypass -File `"$Wrapper`" -Log `"$log`" -WorkDir `"$SrcRoot`" -TimeoutSec $TimeoutSec -Cmd `"$cmd`""
    $psi.UseShellExecute = $false
    $wp = [Diagnostics.Process]::Start($psi)
    Write-Host "wrapper pid $($wp.Id)"
    [IO.File]::WriteAllText((Join-Path $out 'wrapper-pid.txt'), "$($wp.Id)`r`n", $utf8)
    while (-not $wp.WaitForExit(4000)) { ScanOwned $wp.Id }
    $wp.WaitForExit()
    $code = $wp.ExitCode
    SlotLog "tri exit $code ($([int]((Get-Date) - $tRun).TotalSeconds) s)"
} finally {
    Remove-Item $mySlot -Force -ErrorAction SilentlyContinue
    SlotLog 'slot released'
    # ---- stop only the games this run started (by PID and creation time), never anyone else's
    $kill = @()
    foreach ($gid in $owned.Keys) {
        $gp = Get-CimInstance Win32_Process -Filter "ProcessId = $gid" -ErrorAction SilentlyContinue
        if ($gp -and $gp.Name -ieq 'PoseidonGame.exe' -and $gp.CreationDate -eq $owned[$gid]) { $kill += $gid }
    }
    if ($kill.Count -and (Test-Path -LiteralPath $StopOwned)) {
        Write-Host "stopping our leftover game(s): $($kill -join ',')"
        powershell -NoProfile -File $StopOwned -ProcessId ($kill -join ',') | Out-Host
    } elseif ($kill.Count) {
        foreach ($gid in $kill) { Stop-Process -Id $gid -Force -ErrorAction SilentlyContinue }
    }
}
Get-ChildItem -LiteralPath $out -Recurse -Filter *.bmp -ErrorAction SilentlyContinue | Remove-Item -Force
# triRecord dumps: encode to mp4 (crf 18) and delete at once
if (@(Get-ChildItem -LiteralPath $out -Recurse -Filter *.raw -ErrorAction SilentlyContinue).Count) {
    python (Join-Path $PSScriptRoot 'encode_priest.py') $out | Out-Host
}
if ($Priest -and -not $KeepMount) { Remove-Item -LiteralPath $snapMount -Recurse -Force -ErrorAction SilentlyContinue }
$raws = @(Get-ChildItem -LiteralPath $out -Recurse -Filter *.raw -ErrorAction SilentlyContinue)
$shots = @(Get-ChildItem -LiteralPath $out -Recurse -Filter *.png -ErrorAction SilentlyContinue)
$mp4s = @(Get-ChildItem -LiteralPath $out -Recurse -Filter *.mp4 -ErrorAction SilentlyContinue | ForEach-Object { $_.FullName })
$stdouts = @(Get-ChildItem -LiteralPath $out -Recurse -Filter game_stdout.log -ErrorAction SilentlyContinue | ForEach-Object { $_.FullName })
$passed = $false; $passedLine = ''
$tail = @(Get-Content -LiteralPath $log -Tail 40 -ErrorAction SilentlyContinue)
foreach ($l in $tail) {
    $c = $l -replace '\x1b\[[0-9;]*m', ''
    if ($c -match '(\d+) passed.*?/\s*(\d+)') { $passedLine = $c.Trim(); $passed = ($Matches[1] -eq $Matches[2]) }
    elseif ($c -match 'passed\W+(\d+)/(\d+)') { $passedLine = $c.Trim(); $passed = ($Matches[1] -eq $Matches[2]) }
}
$info = [ordered]@{
    name = $Name; tests = @($pairs | ForEach-Object { $_[0] }); test = $pairs[0][0]; stamp = $stamp; started = $t0.ToString('o'); ran = $tRun.ToString('o')
    seconds = [int]((Get-Date) - $tRun).TotalSeconds; waitedSeconds = [int]($tRun - $t0).TotalSeconds
    exit = $code; passed = $passed; passedLine = $passedLine; missions = $missions; relativeMission = [bool]$RelativeMission
    width = $Width; height = $Height; priest = [bool]$Priest; mountReady = $ready; pboSha256 = $pboHash; pboBytes = $pboSize
    env = $Env; engine = 'video-production c95cb9dc'; gameDir = $GameDir; dataDir = $DataDir; tri = $Tri; cwd = $SrcRoot
    slot = (Split-Path -Leaf $mySlot); maxGames = $max; out = $out; ownedGamePids = @($owned.Keys)
    gameStdouts = $stdouts; screenshots = $shots.Count; mp4s = $mp4s; raws = $raws.Count
}
[IO.File]::WriteAllText((Join-Path $out 'run.json'), ($info | ConvertTo-Json -Depth 4), $utf8)
$tail | Select-Object -Last 10 | ForEach-Object { Write-Host "  $_" }
Write-Host "exit $code"
Write-Host "OUT=$out"
exit $code
