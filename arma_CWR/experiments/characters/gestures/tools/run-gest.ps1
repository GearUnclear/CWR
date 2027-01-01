# udgest copy of the Bonfire kit's run-shot.ps1 (production/kit/run-shot.ps1, read only there): the same slots,
# disk floor, priority and hidden desktop; only the run folder (kaiju-notes/soldier-gestures/runs) and the default
# engine (the relight dist film-lights/arma_CWR/dist/fl-rwdi) differ.
# Bonfire trailer kit: runs one take (a generated .test.sqf) under the shared machine game slots. Windows PowerShell 5.1.
#
#   powershell -NoProfile -ExecutionPolicy Bypass -File D:\Arma_CWA\tmp\trailer-bonfire\production\kit\run-shot.ps1 `
#       -Test D:\Arma_CWA\tmp\trailer-bonfire\production\scenes\crewA\takes\b17.test.sqf -Crew crewA [-Heavy] [-Env "K=V;K2=V2"]
#
# - Env of the game: POSEIDON_XP_FIRESPREAD=1, then every K=V line of kit\look.env (PROFILE= is metadata, not set),
#   then -Env. All of it is written to <run>\env.txt.
# - Disk: waits while D: has under 40 GB free or under 25 GB + 15 GB per running game; exits 126 when D: is under
#   25 GB free (encode and delete your raws, then run again).
# - -Heavy (fine-step, slow-motion, blur and fire-heavy takes): also takes production\tools\HEAVY.lock, one heavy take
#   at a time across all crews; a lock whose PID is dead (or reused) is stale and is removed.
# - Slots: one GAME.slotN in the fire lane's direct folder (max-games.txt, shared with every agent on this machine),
#   waits while all are taken, while that many PoseidonGame processes run, or while the owner hold file exists.
#   Logs to the shared run-locked.log as bonfire-<crew>-<test>.
# - Runs tri test --retries 0 -j1 --global-slots <max> --render gl33 through the hidden-desktop wrapper; --nosound
#   comes from the take's toml. Never stops anybody's process: tri stops its own game, and afterwards this only
#   LISTS games still on our data dir (stop a leftover of yours with tools\stop-owned-games.ps1 -Pid <pid>).
# - Output: production\scenes\<crew>\runs\<test>-<MMdd-HHmmss>\ (tri.log, cmd.txt, env.txt, the game log and the
#   raw dumps); prints OUT=<run folder> last. Exit code = tri's (125 gave up waiting, 126 disk, 2 missing file).
param(
    [Parameter(Mandatory = $true)][string]$Test,
    [Parameter(Mandatory = $true)][string]$Crew,
    [string]$Env = '',
    [switch]$Heavy,
    [ValidateSet('Core','Wide')][string]$Look = 'Core',
    [string]$DataDir = 'D:\Arma_CWA\tmp\remaster-shadow-video',
    [int]$TimeoutSec = 5400,
    [int]$MaxWaitSec = 21600,
    [string]$GameDir = 'D:\Arma_CWA_worktrees\film-lights\arma_CWR\dist\fl-rwdi',
    [string]$Tri = 'D:\Arma_CWA_worktrees\video-production\arma_CWR\target\debug\tri.exe',
    [string]$Wrapper = 'D:\Arma_CWA\tmp\tri-hidden-desktop.ps1',
    [string]$WorkDir = 'D:\Arma_CWA_worktrees\video-production\arma_CWR',
    [string]$StopOwned = 'D:\Arma_CWA_worktrees\video-production\arma_CWR\tools\stop-owned-games.ps1',
    [string]$SlotDir = 'D:\Arma_CWA_worktrees\graphics-remaster\tmp\perf-squad\items\FIRE-SPREAD\direct',
    [string]$RunsDir = 'D:\Arma_CWA_worktrees\kaiju-notes\soldier-gestures\runs',
    [string]$OwnerHold = 'D:\Arma_CWA_worktrees\graphics-remaster\tmp\perf-squad\queue\OWNER-HOLD.txt'
)
$ErrorActionPreference = 'Stop'
$kit = 'D:\Arma_CWA\tmp\trailer-bonfire\production\kit'   # look.env, look-wide.env and the priority file live with the kit
$prod = Split-Path -Parent $kit
$heavyLock = Join-Path $prod 'tools\HEAVY.lock'
$Test = [IO.Path]::GetFullPath($Test)
foreach ($f in @($Tri, $Wrapper, (Join-Path $GameDir 'PoseidonGame.exe'), (Join-Path $DataDir 'BIN'), $Test, (Join-Path $SlotDir 'max-games.txt'))) {
    if (-not (Test-Path -LiteralPath $f)) { Write-Host "missing: $f"; exit 2 }
}
if ($Crew -notmatch '^[A-Za-z0-9_.-]+$') { Write-Host "bad crew name: $Crew"; exit 2 }
$name = [IO.Path]::GetFileName($Test) -replace '\.test\.sqf$', ''
$stamp = Get-Date -Format 'MMdd-HHmmss'
$out = Join-Path $RunsDir "$name-$stamp"
[void][IO.Directory]::CreateDirectory($out)
$log = Join-Path $out 'tri.log'
$agent = "bonfire-$Crew-$name"
$slotLog = Join-Path $SlotDir 'run-locked.log'
$me = Get-Process -Id $PID

# ---- environment
$envLines = New-Object System.Collections.Generic.List[string]
$envLines.Add('POSEIDON_XP_FIRESPREAD=1')
$envLines.Add('HARNESS_CMD_TIMEOUT_SEC=7200')
$lookEnv = Join-Path $kit 'look.env'
if (Test-Path -LiteralPath $lookEnv) {
    foreach ($ln in (Get-Content -LiteralPath $lookEnv)) {
        $t = $ln.Trim()
        if ($t -and -not $t.StartsWith('#')) { $envLines.Add($t) }
    }
} else { Write-Host "WARNING: no $lookEnv (engine defaults)" }
if ($Look -eq 'Wide') {
    $lookWide = Join-Path $kit 'look-wide.env'
    foreach ($ln in (Get-Content -LiteralPath $lookWide)) { $t = $ln.Trim(); if ($t -and -not $t.StartsWith('#')) { $envLines.Add($t) } }
}
foreach ($kv in ($Env -split ';')) { if ($kv.Trim()) { $envLines.Add($kv.Trim()) } }
$profileName = 'none'
foreach ($kv in $envLines) {
    if ($kv -match '^\s*([A-Za-z0-9_]+)=(.*)$') {
        if ($Matches[1] -eq 'PROFILE') { $profileName = $Matches[2]; continue }
        [Environment]::SetEnvironmentVariable($Matches[1], $Matches[2], 'Process')
    }
}
Set-Content -Encoding utf8 (Join-Path $out 'env.txt') ($envLines -join "`r`n")
Write-Host "env: $($envLines -join '; ')"

function SlotLog($m) {
    $line = "$(Get-Date -Format 'yyyy-MM-dd HH:mm:ss') [$agent] $m"
    Write-Host $line
    $share = [IO.FileShare]([int][IO.FileShare]::ReadWrite -bor [int][IO.FileShare]::Delete)
    for ($t = 0; $t -lt 5; $t++) {
        try {
            $fs = New-Object IO.FileStream($slotLog, [IO.FileMode]::Append, [IO.FileAccess]::Write, $share)
            $b = (New-Object Text.UTF8Encoding $false).GetBytes("$line`r`n"); $fs.Write($b, 0, $b.Length); $fs.Close(); return
        } catch { Start-Sleep -Milliseconds 200 }
    }
}
# a lock file holds "<agent>;<pid>;<process start time, o format>"; stale when that process is gone (or the PID reused)
function LockHeld($p) {
    if (-not (Test-Path -LiteralPath $p)) { return $false }
    $h = (Get-Content -Raw -LiteralPath $p -ErrorAction SilentlyContinue) -split ';'
    $it = Get-Item -LiteralPath $p -ErrorAction SilentlyContinue
    if (-not $it) { return $false }
    $age = ((Get-Date) - $it.LastWriteTime).TotalSeconds
    if ($h.Count -lt 3) {
        if ($age -lt 30) { return $true }
        SlotLog "stale lock removed ($(Split-Path -Leaf $p), unreadable)"; Remove-Item -LiteralPath $p -Force -ErrorAction SilentlyContinue; return $false
    }
    $hp = Get-Process -Id ([int]$h[1]) -ErrorAction SilentlyContinue
    $dead = $true
    if ($hp) { try { $dead = [Math]::Abs(($hp.StartTime - [datetime]::Parse($h[2])).TotalSeconds) -gt 1 } catch { $dead = $false } }
    if (($age -ge 30) -and $dead) { SlotLog "stale lock removed ($(Split-Path -Leaf $p): $($h -join ';'))"; Remove-Item -LiteralPath $p -Force -ErrorAction SilentlyContinue; return $false }
    return $true
}
function LockTry($p) {
    try {
        $fs = [IO.File]::Open($p, 'CreateNew', 'Write', 'None')
        $b = [Text.Encoding]::UTF8.GetBytes("$agent;$PID;$($me.StartTime.ToString('o'))")
        $fs.Write($b, 0, $b.Length); $fs.Close(); return $true
    } catch { return $false }
}
function FreeGB { return (Get-PSDrive D).Free / 1GB }

$t0wait = Get-Date
# ---- the heavy lock first (so a heavy take never sits on a game slot while it waits for another crew's heavy take)
$haveHeavy = $false
if ($Heavy) {
    $said = ''
    while (-not $haveHeavy) {
        if (-not (LockHeld $heavyLock) -and (LockTry $heavyLock)) { $haveHeavy = $true; SlotLog 'HEAVY.lock taken'; break }
        $who = (Get-Content -Raw -LiteralPath $heavyLock -ErrorAction SilentlyContinue)
        if ("$who" -ne $said) { SlotLog "waiting for HEAVY.lock ($who)"; $said = "$who" }
        Start-Sleep -Seconds 10
        if (((Get-Date) - $t0wait).TotalSeconds -gt $MaxWaitSec) { SlotLog "gave up waiting for HEAVY.lock"; exit 125 }
    }
}
# ---- priority (lead 2): production\tools\PRIORITY.txt names one crew; while that crew's run-shot is waiting for a slot
# (its latest slot-log line is a "waiting" line AND its run-shot process is alive), other crews do not take a slot.
function PriorityWaiting {
    $pf = Join-Path $prod 'tools\PRIORITY.txt'
    if (-not (Test-Path -LiteralPath $pf)) { return '' }
    $p = "$(Get-Content -Raw -LiteralPath $pf -ErrorAction SilentlyContinue)".Trim()
    if (-not $p -or $p -eq $Crew) { return '' }
    try {
        $last = Get-Content -LiteralPath $slotLog -Tail 400 -ErrorAction Stop | Where-Object { $_.Contains("[bonfire-$p-") } | Select-Object -Last 1
    } catch { return '' }
    if (-not $last -or $last -notmatch '\] waiting') { return '' }
    $alive = @(Get-CimInstance Win32_Process -Filter "Name='powershell.exe'" -ErrorAction SilentlyContinue |
        Where-Object { $_.CommandLine -match 'run-shot\.ps1' -and $_.CommandLine -match ("-Crew\s+""?" + [regex]::Escape($p) + "(""|\s|$)") }).Count
    if ($alive -lt 1) { return '' }
    return $p
}
$mySlot = ''
$code = 1
try {
    # ---- a game slot
    $said = ''; $max = 1
    while (-not $mySlot) {
        try { $max = [int]((Get-Content -Raw (Join-Path $SlotDir 'max-games.txt')).Trim()) } catch { $max = 1 }
        if ($max -lt 1) { $max = 1 }
        $free = FreeGB
        if ($free -lt 25) {
            SlotLog ('D: has {0:N1} GB free (under 25 GB): not starting; encode and delete raw dumps first' -f $free)
            Write-Host 'DISK LOW: D: under 25 GB free. Encode and delete raws, then run again.'
            Write-Host "OUT=$out"
            exit 126
        }
        $why = ''
        $prioCrew = PriorityWaiting
        if (Test-Path -LiteralPath $OwnerHold) { $why = 'owner hold' }
        elseif ($prioCrew) { $why = "priority crew $prioCrew is waiting for a slot (production\tools\PRIORITY.txt)" }
        else {
            $slots = @(1..$max | ForEach-Object { Join-Path $SlotDir "GAME.slot$_" })
            $taken = @($slots | Where-Object { LockHeld $_ }).Count + $(if (LockHeld (Join-Path $SlotDir 'GAME.lock')) { 1 } else { 0 })
            $games = @(Get-Process -Name 'PoseidonGame*' -ErrorAction SilentlyContinue)
            $need = [Math]::Max(40, 25 + 15 * $games.Count)
            if ($taken -ge $max) { $why = "all $max slot(s) taken" }
            elseif ($games.Count -ge $max) { $why = "$($games.Count) PoseidonGame running (max $max)" }
            elseif ($free -lt $need) { $why = ('D: has {0:N1} GB free, need {1}' -f $free, $need) }
            if (-not $why) {
                foreach ($s in $slots) { if (-not (LockHeld $s) -and (LockTry $s)) { $mySlot = $s; break } }
                if (-not $mySlot) { $why = 'lost the race for a slot' }
            }
        }
        if ($mySlot) { break }
        if ($why -ne $said) { SlotLog "waiting: $why"; $said = $why }
        Start-Sleep -Seconds 3
        if (((Get-Date) - $t0wait).TotalSeconds -gt $MaxWaitSec) { SlotLog "gave up after $MaxWaitSec s: $why"; exit 125 }
    }
    $waited = [int]((Get-Date) - $t0wait).TotalSeconds
    $others = @(Get-Process -Name 'PoseidonGame*' -ErrorAction SilentlyContinue).Count
    $cmd = "$Tri test --retries 0 -j1 --global-slots $max --render gl33 --game-dir $GameDir --data-dir $DataDir --output-dir $out $Test"
    Set-Content -Encoding utf8 (Join-Path $out 'cmd.txt') $cmd
    SlotLog ("slot taken ({0}) after {1} s, running {2} (profile {3}, heavy {4}, other games {5}, D: {6:N0} GB free)" -f (Split-Path -Leaf $mySlot), $waited, $name, $profileName, [bool]$Heavy, $others, (FreeGB))
    $t0 = Get-Date
    powershell -NoProfile -ExecutionPolicy Bypass -File $Wrapper -Log $log -WorkDir $WorkDir -TimeoutSec $TimeoutSec -Cmd $cmd
    $code = $LASTEXITCODE
    SlotLog ("tri exit {0} after {1} s" -f $code, [int]((Get-Date) - $t0).TotalSeconds)
} finally {
    if ($mySlot) { Remove-Item -LiteralPath $mySlot -Force -ErrorAction SilentlyContinue; SlotLog 'slot released' }
    if ($haveHeavy) { Remove-Item -LiteralPath $heavyLock -Force -ErrorAction SilentlyContinue; SlotLog 'HEAVY.lock released' }
}
Set-Content -Encoding ascii (Join-Path $out 'DONE') "exit $code"
if (Test-Path -LiteralPath $StopOwned) { powershell -NoProfile -ExecutionPolicy Bypass -File $StopOwned -DataDir $DataDir -DryRun }
Get-ChildItem -LiteralPath $out -Recurse -Filter *.bmp -ErrorAction SilentlyContinue | Remove-Item -Force
Get-Content -LiteralPath $log -Tail 8 -ErrorAction SilentlyContinue | ForEach-Object { Write-Host "  $_" }
Write-Host "exit $code"
Write-Host "OUT=$out"
exit $code
