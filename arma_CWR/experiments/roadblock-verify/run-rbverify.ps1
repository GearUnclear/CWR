# Roadblock verify repro: one command per island and tag. Windows PowerShell 5.1.
#
#   powershell -NoProfile -ExecutionPolicy Bypass -File run-rbverify.ps1 -Island l80 -Tag before   (pre-patch: -Lift false -Arm 4.6)
#   powershell -NoProfile -ExecutionPolicy Bypass -File run-rbverify.ps1 -Island l80 -Tag after -Lift true -Arm 2.27
#   powershell -NoProfile -ExecutionPolicy Bypass -File run-rbverify.ps1 -Island abel -Tag before [-AbelBar FenceWood] [-AbelArm 1.5]
#
# 1. copies the shoot scripts (rbswing.sqs, rbopen.sqs, promo_lib.sqf, promo_cam.sqs, civclear.sqs) from this
#    worktree's experiments\lebanon80-promo\PromoShoot.Lebanon80 into RbVerify.Lebanon80 and RbVerify.Abel, so a
#    patch applied to those tracked files is what runs (a staging patch to gen_promo.py's roadblock lines must
#    be mirrored by hand into RbVerify.*\rbstage.sqf);
# 2. writes the test with gen_rbv.py;
# 3. waits for a machine game slot: a GAME.slotN file in the fire lane's slot folder (max-games.txt there, the
#    shared 3-game budget) AND fewer than that many PoseidonGame processes AND 30 GB free on D:; then runs tri
#    (--retries 0 -j1 --global-slots 3, --nosound in the toml) on the hidden desktop, and releases the slot;
# 4. post_rbv.py: 1x mp4s + contact sheets + probe CSV + stills into the output folder, raw dumps deleted.
# Never kills anything. A leftover game of THIS run: tools\stop-owned-games.ps1 -Pid <pid> (never -DataDir: the
# shadow is shared with the video lane).
param(
    [Parameter(Mandatory)][ValidateSet('l80', 'abel')][string]$Island,
    [Parameter(Mandatory)][string]$Tag,
    [string]$AbelBar = 'FenceWood',
    [double]$AbelArm = 1.5,
    [ValidateSet('true', 'false')][string]$Lift = 'false',
    [double]$Arm = 4.6,
    [string]$Variant = '',
    [string]$Taa = '',
    [string]$DataDir = 'D:\Arma_CWA\tmp\remaster-shadow-video',
    [string]$OutRoot = 'D:\Arma_CWA\tmp\trailer-bonfire\fixes\roadblock',
    [string]$SlotDir = 'D:\Arma_CWA_worktrees\graphics-remaster\tmp\perf-squad\items\FIRE-SPREAD\direct',
    [int]$PollSec = 15
)
$ErrorActionPreference = 'Stop'
$here = $PSScriptRoot
$work = [IO.Path]::GetFullPath((Join-Path $here '..\..'))
$src = Join-Path $work 'experiments\lebanon80-promo\PromoShoot.Lebanon80'
foreach ($m in @('RbVerify.Lebanon80', 'RbVerify.Abel')) {
    foreach ($f in @('rbswing.sqs', 'rbopen.sqs', 'promo_lib.sqf', 'promo_cam.sqs', 'civclear.sqs')) {
        Copy-Item -LiteralPath (Join-Path $src $f) -Destination (Join-Path $here $m) -Force
    }
}
$genArgs = @('--island', $Island)
if ($Variant) { $genArgs += @('--variant', $Variant) }
if ($Taa) { $genArgs += @('--taa', $Taa) }
if ($Island -eq 'abel') { $genArgs += @('--bar', $AbelBar, '--arm', "$AbelArm") } else { $genArgs += @('--lift', $Lift, '--arm', "$Arm") }
& py -3.13 (Join-Path $here 'gen_rbv.py') @genArgs
if ($LASTEXITCODE -ne 0) { throw 'gen_rbv.py failed' }
$stamp = Get-Date -Format 'MMdd-HHmmss'
$run = Join-Path $OutRoot "runs\$Island-$Tag$Variant-$stamp"
$out = Join-Path $OutRoot $Tag
[void][IO.Directory]::CreateDirectory($run)
[void][IO.Directory]::CreateDirectory($out)
$log = Join-Path $run 'tri.log'
$tri = Join-Path $work 'target\debug\tri.exe'
$game = Join-Path $work 'dist\verify-rwdi'
$vs = ''; if ($Variant) { $vs = "_$Variant" }
$test = "experiments/roadblock-verify/rbv_$Island$vs.test.sqf"
$wrapper = 'D:\Arma_CWA\tmp\tri-hidden-desktop.ps1'
foreach ($p in @($tri, (Join-Path $game 'PoseidonGame.exe'), $wrapper, (Join-Path $work $test), (Join-Path $DataDir '@LoBo'))) {
    if (-not (Test-Path -LiteralPath $p)) { Write-Host "missing: $p"; exit 2 }
}
# ---- machine game slot (same protocol as the fire lane's run-locked.ps1: "agent;pid;start" in GAME.slotN)
$me = Get-Process -Id $PID
$agent = 'roadblock-verify'
function MaxGames { try { $n = [int]((Get-Content -Raw (Join-Path $SlotDir 'max-games.txt')).Trim()); if ($n -ge 1) { return $n } } catch {}; return 1 }
function Held($p) {
    if (-not (Test-Path $p)) { return $false }
    $h = (Get-Content -Raw $p -ErrorAction SilentlyContinue) -split ';'
    if ($h.Count -lt 3) { return $true }
    $hp = Get-Process -Id ([int]$h[1]) -ErrorAction SilentlyContinue
    if (-not $hp) { return $false }
    try { if ([Math]::Abs(($hp.StartTime - [datetime]::Parse($h[2])).TotalSeconds) -gt 1) { return $false } } catch {}
    return $true
}
function TryCreate($p) {
    try {
        $fs = [IO.File]::Open($p, 'CreateNew', 'Write', 'None')
        $b = [Text.Encoding]::UTF8.GetBytes("$agent;$PID;$($me.StartTime.ToString('o'))")
        $fs.Write($b, 0, $b.Length); $fs.Close(); return $true
    } catch { return $false }
}
$mine = $null; $said = ''
while (-not $mine) {
    $max = MaxGames
    $games = @(Get-Process -Name 'PoseidonGame*' -ErrorAction SilentlyContinue)
    $free = (Get-PSDrive D).Free / 1GB
    $why = ''
    if ($games.Count -ge $max) { $why = "$($games.Count) PoseidonGame running (max $max)" }
    elseif ($free -lt 30) { $why = ('D: has {0:N1} GB free (need 30)' -f $free) }
    else {
        foreach ($i in 1..$max) { $s = Join-Path $SlotDir "GAME.slot$i"; if (-not (Held $s) -and (TryCreate $s)) { $mine = $s; break } }
        if (-not $mine) { $why = "all $max slot(s) taken" }
    }
    if ($why -and $why -ne $said) { Write-Host ("[{0}] waiting: {1}" -f (Get-Date -Format HH:mm:ss), $why); $said = $why }
    if (-not $mine) { Start-Sleep -Seconds $PollSec }
}
Write-Host ("[{0}] slot {1}; running {2}" -f (Get-Date -Format HH:mm:ss), (Split-Path -Leaf $mine), $test)
try {
    $cmd = "$tri test --retries 0 -j1 --global-slots 3 --render gl33 --game-dir $game --data-dir $DataDir --output-dir $run $test"
    powershell -NoProfile -ExecutionPolicy Bypass -File $wrapper -Log $log -WorkDir $work -TimeoutSec 2400 -Cmd $cmd
    $code = $LASTEXITCODE
} finally {
    Remove-Item -LiteralPath $mine -Force -ErrorAction SilentlyContinue
}
Write-Host ("[{0}] tri exit {1}; log {2}" -f (Get-Date -Format HH:mm:ss), $code, $log)
Get-Content -LiteralPath $log -Tail 6 -ErrorAction SilentlyContinue | ForEach-Object { Write-Host "  $_" }
$prefix = $Island
if ($Island -eq 'l80' -and $Tag -ne 'before') { $prefix = "l80_lift$Lift" + ('_arm{0}' -f $Arm) + $vs }
if ($Island -eq 'abel') { $prefix = "abel_$AbelBar" + ('_arm{0}' -f $AbelArm) }
& py -3.13 (Join-Path $here 'post_rbv.py') $run $out $prefix
Write-Host "OUT=$out RUN=$run"
exit $code
