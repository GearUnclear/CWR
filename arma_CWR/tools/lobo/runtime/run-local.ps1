param(
    [Parameter(Mandatory=$true)][string]$TestPath,
    [Parameter(Mandatory=$true)][string]$OutputDir,
    [string]$Tri = '',
    [string]$GameDir = 'D:\Arma_CWA\arma_CWR\dist\x64-win-rwdi',
    # Default: the prepared Remaster shadow, chosen like run-game.ps1 does
    # (Get-UDDefaultDataDir). Any other data, Classic included, must be passed.
    [string]$DataDir = '',
    [string]$Render = 'gl33',
    [int]$Retries = 0,
    [int]$TimeoutSeconds = 540
)
$ErrorActionPreference = 'Stop'
New-Item -ItemType Directory -Force -Path $OutputDir | Out-Null
$engineRoot = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '../../..')).Path
$dataDirFrom = 'parameter'
if (-not $DataDir) {
    Import-Module (Join-Path $engineRoot 'tools/runtime/UDDataDir.psm1') -Force
    $DataDir = Get-UDDefaultDataDir -EngineRoot $engineRoot -WarningAction SilentlyContinue
    $dataDirFrom = 'default'
    # The shared helper may still fall back to Classic data. This wrapper must not.
    if (-not (Test-Path -LiteralPath (Join-Path $DataDir 'dtaExt') -PathType Container)) {
        throw "No prepared Remaster shadow found (the default resolved to '$DataDir'). Build one (guerrilla-mode/FRESH-INSTALL.md), set UD_DATA_DIR, or pass -DataDir explicitly."
    }
}
if (-not (Test-Path -LiteralPath $DataDir -PathType Container)) { throw "Data dir not found: $DataDir" }
$DataDir = (Resolve-Path -LiteralPath $DataDir).ProviderPath.TrimEnd('\', '/')

# Writes roots.txt: the data dir the run uses and every mod folder its TOML
# files mount, so a missing mod or the wrong @LoBo copy is not read as an engine
# regression. It only reports; the engine itself refuses a missing --mod.
function Write-RunRoots {
    $lines = @("game_dir=$GameDir", "data_dir=$DataDir", "data_dir_from=$dataDirFrom",
        "data_dir_has_dtaExt=$(Test-Path -LiteralPath (Join-Path $DataDir 'dtaExt') -PathType Container)")
    $testItem = Join-Path $engineRoot $TestPath
    if ([IO.Path]::IsPathRooted($TestPath)) { $testItem = $TestPath }
    $tomls = @()
    if (Test-Path -LiteralPath $testItem -PathType Container) {
        $tomls = @(Get-ChildItem -LiteralPath $testItem -Filter '*.toml' -Recurse -File | Sort-Object FullName | ForEach-Object { $_.FullName })
    } else {
        $sidecar = $testItem -replace '\.sqf$', '.toml'
        if (Test-Path -LiteralPath $sidecar -PathType Leaf) { $tomls = @($sidecar) }
    }
    foreach ($toml in $tomls) {
        $name = [IO.Path]::GetFileName($toml)
        # Whole-line comments often quote the arguments they explain.
        $text = (Get-Content -LiteralPath $toml | Where-Object { $_ -notmatch '^\s*#' }) -join "`n"
        $root = $DataDir
        if ($text -match '(?m)^\s*data_dir\s*=\s*"([^"]+)"') {
            # A pinned data_dir wins over --data-dir; Trident resolves it from the engine root.
            $root = [IO.Path]::GetFullPath([IO.Path]::Combine($engineRoot, $Matches[1]))
            $lines += "pinned_data_dir=$root ($name)"
        }
        foreach ($argList in [regex]::Matches($text, '(?s)extra_args\s*=\s*\[(.*?)\]')) {
            $argText = $argList.Groups[1].Value
            $modsDir = $root
            if ($argText -match '"--mods-dir"\s*,\s*"([^"]+)"') { $modsDir = [IO.Path]::Combine($root, $Matches[1]) }
            if ($argText -notmatch '"--mod"\s*,\s*"([^"]+)"') { continue }
            foreach ($mod in $Matches[1].Split(';')) {
                if (-not $mod) { continue }
                $modPath = [IO.Path]::GetFullPath([IO.Path]::Combine($modsDir, $mod))
                $state = 'MISSING'
                if (Test-Path -LiteralPath $modPath -PathType Container) { $state = 'found' }
                $lines += "mod=$modPath $state ($name)"
            }
        }
    }
    $lines | Select-Object -Unique | Set-Content -LiteralPath (Join-Path $OutputDir 'roots.txt') -Encoding UTF8
    $lines | Select-Object -Unique
}
if (-not $Tri) { $Tri = Join-Path $engineRoot 'engine/Trident/target/debug/tri.exe' }
if (-not (Test-Path -LiteralPath $Tri -PathType Leaf)) { throw 'Build Trident in this checkout or pass -Tri with the current runner path.' }
Write-RunRoots
$argItems = @('test','--game-dir',$GameDir,'--data-dir',$DataDir,'--render',$Render,'--retries',"$Retries",'-j','1','--output-dir',$OutputDir,$TestPath)
$argLine = ($argItems | ForEach-Object { '"' + $_.Replace('"','\"') + '"' }) -join ' '
$runner = $null
try {
    $runner = Start-Process -FilePath $Tri -ArgumentList $argLine -WorkingDirectory $engineRoot -WindowStyle Hidden -PassThru -RedirectStandardOutput "$OutputDir\runner.stdout.log" -RedirectStandardError "$OutputDir\runner.stderr.log"
    $taskProcessHandle = $runner.Handle
    if (-not $runner.WaitForExit($TimeoutSeconds * 1000)) { throw "Acceptance runner exceeded $TimeoutSeconds seconds" }
    $runExit = $runner.ExitCode
    if ($null -eq $runExit) { throw 'Runner exited without an available exit code; inspect captured logs.' }
    "exit_code=$runExit" | Set-Content -LiteralPath "$OutputDir\exit.txt"
    Get-Content -LiteralPath "$OutputDir\runner.stdout.log" -Tail 20
    Get-Content -LiteralPath "$OutputDir\runner.stderr.log" -Tail 10
    exit $runExit
} finally {
    if ($runner) {
        Get-CimInstance Win32_Process | Where-Object { $_.ParentProcessId -eq $runner.Id -and $_.Name -in @('PoseidonGame.exe','PoseidonServer.exe') } | ForEach-Object { Stop-Process -Id $_.ProcessId -Force -ErrorAction SilentlyContinue }
        if (-not $runner.HasExited) { Stop-Process -Id $runner.Id -Force -ErrorAction SilentlyContinue }
    }
}
