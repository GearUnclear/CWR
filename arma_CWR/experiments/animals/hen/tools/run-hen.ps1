# Runs one hen tri test under the shared machine game slots (up to max-games.txt games at once, machine-wide).
# Windows PowerShell 5.1.
#
#   powershell -NoProfile -ExecutionPolicy Bypass -File run-hen.ps1 -Test hen_spawn [-Hen] [-Width 1920 -Height 1080]
#              [-Env "K=V;K2=V2"] [-Name label] [-RelativeMission]
#
# -Test: a .test.sqf path (absolute, or a bare name / path relative to ..\tests). Its .test.toml must sit beside it.
# The test pair is copied into the run folder <runs>\<name>-<stamp>\test\ and the copy's toml is rewritten:
#   - mission = a relative path is made absolute against the hen-build arma_CWR root (tri resolves a relative
#     mission against ITS current directory, not CARGO_MANIFEST_DIR; see infra\NOTES.md). -RelativeMission keeps it
#     relative; tri then runs with the hen-build arma_CWR root as its current directory (it always does).
#   - --width / --height replaced when -Width / -Height are given.
#   - -Hen appends --mods-dir D:/Arma_CWA_worktrees/kaiju-notes/hen/mount --mod @udhen (absolute: the mount lives
#     outside the data dir). Refuses to start when the pbo is missing.
# Slot protocol copied from the scout launcher (run-scout.ps1): one GAME.slotN file in the FIRE-SPREAD direct folder,
# waits while all slots are taken, while max PoseidonGame processes of anyone run, or while D: has under 25 GB + 15 GB
# per running game; then tri (--retries 0 -j1 --global-slots <max> --render gl33) through the hidden-desktop wrapper,
# and frees the slot. --nosound comes from the toml. Never stops anybody's process; afterwards it lists games on OUR
# data dir (stop-owned-games -DryRun) and never stops any: the lead and this lane share the data dir, so a game
# still there may be another hen run's. tri stops its own game.
# Output: tri.log, cmd.txt, env.txt, run.json, the test copy, and tri's per-test folder (screenshots, game logs).
# *.bmp is deleted. Exit code = tri's.
param(
    [Parameter(Mandatory)][string]$Test,
    [string]$Name = '',
    [int]$Width = 0,
    [int]$Height = 0,
    [switch]$Hen,
    [switch]$RelativeMission,
    [string]$Env = '',
    [int]$TimeoutSec = 0,
    [int]$MaxWaitSec = 10800,
    [string]$Runs = 'D:\Arma_CWA_worktrees\kaiju-notes\hen\runs',
    [string]$Mount = 'D:\Arma_CWA_worktrees\kaiju-notes\hen\mount',
    [string]$SrcRoot = 'D:\Arma_CWA_worktrees\hen-build\arma_CWR',
    [string]$GameDir = 'D:\Arma_CWA_worktrees\video-production\arma_CWR\dist\video-rwdi',
    [string]$DataDir = 'D:\Arma_CWA\tmp\remaster-shadow-hen',
    [string]$Tri = 'D:\Arma_CWA_worktrees\video-production\arma_CWR\target\debug\tri.exe',
    [string]$Wrapper = 'D:\Arma_CWA\tmp\tri-hidden-desktop.ps1',
    [string]$StopOwned = 'D:\Arma_CWA_worktrees\video-production\arma_CWR\tools\stop-owned-games.ps1',
    [string]$SlotDir = 'D:\Arma_CWA_worktrees\graphics-remaster\tmp\perf-squad\items\FIRE-SPREAD\direct'
)
$ErrorActionPreference = 'Stop'
$here = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
# ---- the test pair
$src = $Test
if (-not $src.EndsWith('.test.sqf')) { $src = "$src.test.sqf" }
if (-not [IO.Path]::IsPathRooted($src)) {
    $cand = Join-Path (Join-Path $here 'tests') $src
    if (Test-Path -LiteralPath $cand) { $src = $cand } else { $src = Join-Path (Get-Location) $src }
}
$src = [IO.Path]::GetFullPath($src)
$srcToml = $src -replace '\.test\.sqf$', '.test.toml'
foreach ($f in @($Tri, $Wrapper, (Join-Path $GameDir 'PoseidonGame.exe'), (Join-Path $DataDir 'BIN'), $src, $srcToml, (Join-Path $SlotDir 'max-games.txt'))) {
    if (-not (Test-Path -LiteralPath $f)) { Write-Host "missing: $f"; exit 2 }
}
$base = [IO.Path]::GetFileName($src) -replace '\.test\.sqf$', ''
if (-not $Name) { $Name = $base }
$pbo = Join-Path $Mount '@udhen\addons\udhen.pbo'
$ready = ''
if ($Hen) {
    if (-not (Test-Path -LiteralPath $pbo)) { Write-Host "missing hen mount: $pbo"; exit 2 }
    $rf = Join-Path $Mount 'READY.txt'
    if (Test-Path -LiteralPath $rf) { $ready = ((Get-Content -LiteralPath $rf -Raw) -split "`r?`n")[0].Trim() }
}
$stamp = Get-Date -Format 'MMdd-HHmmss'
$out = Join-Path $Runs "$Name-$stamp"
$tdir = Join-Path $out 'test'
[void][IO.Directory]::CreateDirectory($tdir)
$log = Join-Path $out 'tri.log'
$utf8 = New-Object Text.UTF8Encoding $false
$testCopy = Join-Path $tdir ([IO.Path]::GetFileName($src))
Copy-Item -LiteralPath $src -Destination $testCopy
# ---- rewrite the toml copy
$tomlTimeout = 600
$lines = [IO.File]::ReadAllLines($srcToml)
$outLines = New-Object Collections.Generic.List[string]
$mission = ''
foreach ($ln in $lines) {
    if ($ln -match '^\s*mission\s*=\s*"(.*)"\s*$') {
        $m = $Matches[1]
        if ((-not $RelativeMission) -and (-not [IO.Path]::IsPathRooted($m))) {
            $m = ([IO.Path]::GetFullPath((Join-Path $SrcRoot $m))) -replace '\\', '/'
        }
        $mission = $m
        $outLines.Add("mission = `"$m`"")
        continue
    }
    if ($ln -match '^\s*timeout\s*=\s*(\d+)') { $tomlTimeout = [int]$Matches[1] }
    if ($ln -match '^\s*extra_args\s*=') {
        $args0 = @([regex]::Matches($ln, '"((?:[^"\\]|\\.)*)"') | ForEach-Object { $_.Groups[1].Value })
        $a = New-Object Collections.Generic.List[string]
        for ($i = 0; $i -lt $args0.Count; $i++) {
            $v = $args0[$i]
            if (($Width -gt 0 -and $v -eq '--width') -or ($Height -gt 0 -and $v -eq '--height') -or ($Hen -and ($v -eq '--mods-dir' -or $v -eq '--mod'))) { $i++; continue }
            $a.Add($v)
        }
        if ($Width -gt 0) { $a.Add('--width'); $a.Add("$Width") }
        if ($Height -gt 0) { $a.Add('--height'); $a.Add("$Height") }
        if ($Hen) { $a.Add('--mods-dir'); $a.Add(($Mount -replace '\\', '/')); $a.Add('--mod'); $a.Add('@udhen') }
        $outLines.Add('extra_args = [' + (($a | ForEach-Object { '"' + $_ + '"' }) -join ', ') + ']')
        continue
    }
    $outLines.Add($ln)
}
[IO.File]::WriteAllLines((Join-Path $tdir ([IO.Path]::GetFileName($srcToml))), $outLines, $utf8)
if ($TimeoutSec -le 0) { $TimeoutSec = $tomlTimeout + 3600 }
# ---- env
foreach ($kv in ($Env -split ';')) {
    if ($kv -match '^\s*([A-Za-z0-9_]+)=(.*)$') { [Environment]::SetEnvironmentVariable($Matches[1], $Matches[2], 'Process'); Write-Host "env $($Matches[1])=$($Matches[2])" }
}
[IO.File]::WriteAllText((Join-Path $out 'env.txt'), $Env, $utf8)
# ---- slots (same protocol as run-scout.ps1)
$agentName = "hen-$Name"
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
    if (Test-Path 'D:\Arma_CWA_worktrees\graphics-remaster\tmp\perf-squad\queue\OWNER-HOLD.txt') { $why = 'owner hold' }
    else {
        $slots = @(1..$max | ForEach-Object { Join-Path $SlotDir "GAME.slot$_" })
        $taken = @($slots | Where-Object { SlotHeld $_ }).Count + $(if (SlotHeld (Join-Path $SlotDir 'GAME.lock')) { 1 } else { 0 })
        $games = @(Get-Process -Name 'PoseidonGame*' -ErrorAction SilentlyContinue)
        $freeGB = (Get-PSDrive D).Free / 1GB
        $why = ''
        if ($taken -ge $max) { $why = "all $max slot(s) taken" }
        elseif ($games.Count -ge $max) { $why = "$($games.Count) PoseidonGame running (max $max)" }
        elseif ($freeGB -lt (25 + 15 * $games.Count)) { $why = ('D: has {0:N1} GB free, need {1}' -f $freeGB, (25 + 15 * $games.Count)) }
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
$cmd = "$Tri test --retries 0 -j1 --global-slots $max --render gl33 --game-dir $GameDir --data-dir $DataDir --output-dir $out $testCopy"
[IO.File]::WriteAllText((Join-Path $out 'cmd.txt'), "cwd $SrcRoot`r`n$cmd`r`n", $utf8)
SlotLog "slot taken ($(Split-Path -Leaf $mySlot)), running $Name (tri --global-slots $max)"
$tRun = Get-Date
$code = -999
try {
    powershell -NoProfile -File $Wrapper -Log $log -WorkDir $SrcRoot -TimeoutSec $TimeoutSec -Cmd $cmd
    $code = $LASTEXITCODE
    SlotLog "tri exit $code ($([int]((Get-Date) - $tRun).TotalSeconds) s)"
} finally {
    Remove-Item $mySlot -Force -ErrorAction SilentlyContinue
    SlotLog 'slot released'
}
# ---- list games on the data dir, stop none (several hen runs share it; tri stops its own game)
if (Test-Path -LiteralPath $StopOwned) {
    $dry = powershell -NoProfile -File $StopOwned -DataDir $DataDir -DryRun 2>&1 | Out-String
    if ($dry -match 'WOULD KILL') { Write-Host "games still on $DataDir (not stopped; check whose):"; Write-Host $dry }
}
Get-ChildItem -LiteralPath $out -Recurse -Filter *.bmp -ErrorAction SilentlyContinue | Remove-Item -Force
# triRecord dumps: encode to mp4 and delete at once
if (@(Get-ChildItem -LiteralPath $out -Recurse -Filter *.raw -ErrorAction SilentlyContinue).Count) {
    python (Join-Path $PSScriptRoot 'encode_hen.py') $out | Out-Host
}
$raws =@(Get-ChildItem -LiteralPath $out -Recurse -Filter *.raw -ErrorAction SilentlyContinue)
$shots = @(Get-ChildItem -LiteralPath $out -Recurse -Filter *.png -ErrorAction SilentlyContinue)
$stdout = @(Get-ChildItem -LiteralPath $out -Recurse -Filter game_stdout.log -ErrorAction SilentlyContinue | Select-Object -First 1)
$passed = $false
$tail = @(Get-Content -LiteralPath $log -Tail 30 -ErrorAction SilentlyContinue)
foreach ($l in $tail) { if (($l -replace "$([char]27)\[[0-9;]*m", '') -match 'passed\s+1/1') { $passed = $true } }
$info = [ordered]@{
    name = $Name; test = $src; toml = $srcToml; stamp = $stamp; started = $t0.ToString('o'); ran = $tRun.ToString('o')
    seconds = [int]((Get-Date) - $tRun).TotalSeconds; waitedSeconds = [int]($tRun - $t0).TotalSeconds
    exit = $code; passed = $passed; mission = $mission; relativeMission = [bool]$RelativeMission
    width = $Width; height = $Height; hen = [bool]$Hen; mountReady = $ready; env = $Env
    engine = 'video-production c95cb9dc'; gameDir = $GameDir; dataDir = $DataDir; tri = $Tri; cwd = $SrcRoot
    slot = (Split-Path -Leaf $mySlot); maxGames = $max; out = $out
    gameStdout = $(if ($stdout.Count) { $stdout[0].FullName } else { '' }); screenshots = $shots.Count; raws = $raws.Count
}
[IO.File]::WriteAllText((Join-Path $out 'run.json'), ($info | ConvertTo-Json), $utf8)
$tail | Select-Object -Last 8 | ForEach-Object { Write-Host "  $_" }
Write-Host "exit $code"
Write-Host "OUT=$out"
exit $code
