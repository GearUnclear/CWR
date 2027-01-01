# The launch scripts must hand every option to the game as its own argument,
# also when a folder has a space in its name and ends in "\" (issue #146).
# Runs the real scripts from a scratch copy against a tiny stand-in
# PoseidonGame.exe that only writes down the arguments it received. Windows
# only (argv rules, .exe); works in Windows PowerShell 5.1 and PowerShell 7.
$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest
$repo = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..\..'))
$scratch = Join-Path ([IO.Path]::GetTempPath()) ('ud-launch-' + [guid]::NewGuid().ToString('N'))
$engine = Join-Path $scratch 'engine'
$argvFile = Join-Path $scratch 'argv.txt'
$previousArgvFile = $env:UD_TEST_ARGV_FILE

# Runs a launch script and returns the arguments the stand-in game saw.
function Get-LaunchedArgv([string]$Script, [hashtable]$Params) {
    if (Test-Path -LiteralPath $argvFile) { Remove-Item -LiteralPath $argvFile -Force }
    & (Join-Path $engine $Script) -SkipBuild -Preset stub -DataDir $data @Params 6>$null 3>$null | Out-Null
    $deadline = [DateTime]::UtcNow.AddSeconds(30)
    while (-not (Test-Path -LiteralPath $argvFile)) {
        if ([DateTime]::UtcNow -gt $deadline) { throw "The stand-in game never reported its arguments ($Script)." }
        Start-Sleep -Milliseconds 50
    }
    return ,[IO.File]::ReadAllLines($argvFile)
}
function Assert-Argv([string]$Case, [string[]]$Expected, [string[]]$Actual) {
    if (($Expected -join "`n") -cne ($Actual -join "`n")) {
        throw ("{0}: wrong arguments.`nExpected:`n  {1}`nActual:`n  {2}" -f $Case, ($Expected -join "`n  "), ($Actual -join "`n  "))
    }
    Write-Output "PASS: $Case"
}

try {
    foreach ($dir in @('engine\tools\runtime', 'engine\dist\stub', 'data', 'mods root\@Space Mod', 'plain\@Mod')) {
        [void][IO.Directory]::CreateDirectory((Join-Path $scratch $dir))
    }
    foreach ($name in @('run-game.ps1', 'run-game-with-mods.ps1')) {
        Copy-Item -LiteralPath (Join-Path $repo $name) -Destination $engine
    }
    Copy-Item -Path (Join-Path $repo 'tools\runtime\*.psm1') -Destination (Join-Path $engine 'tools\runtime')

    # PowerShell 7's Add-Type cannot emit an .exe, so use the .NET Framework compiler.
    $source = Join-Path $scratch 'argv.cs'
    [IO.File]::WriteAllText($source, @'
using System;
using System.IO;
static class ArgvRecorder
{
    static void Main(string[] args)
    {
        string path = Environment.GetEnvironmentVariable("UD_TEST_ARGV_FILE");
        File.WriteAllLines(path + ".tmp", args);
        File.Move(path + ".tmp", path);
    }
}
'@)
    $csc = Join-Path $env:WINDIR 'Microsoft.NET\Framework64\v4.0.30319\csc.exe'
    & $csc /nologo /target:winexe "/out:$engine\dist\stub\PoseidonGame.exe" $source
    if ($LASTEXITCODE -ne 0) { throw "csc.exe failed with exit code $LASTEXITCODE" }

    $env:UD_TEST_ARGV_FILE = $argvFile
    $data = Join-Path $scratch 'data'
    $spaced = Join-Path $scratch 'mods root'
    $plain = Join-Path $scratch 'plain'
    $head = @('--window', '--no-splash')

    $argv = Get-LaunchedArgv 'run-game-with-mods.ps1' @{ ModsDir = "$spaced\"; Mod = '@Space Mod'; NoLog = $true }
    Assert-Argv 'mods dir with a space and a trailing separator' `
        ($head + @('--mods-dir', "$spaced\", '--mod', "$spaced\@Space Mod")) $argv

    # Logging on: --log-file is the option that follows --mod.
    $argv = Get-LaunchedArgv 'run-game-with-mods.ps1' @{
        ModsDir = $spaced; Mod = @("$plain\@Mod", "$spaced\@Space Mod\"); LogDir = (Join-Path $scratch 'log dir') }
    $log = $argv[-1]
    Assert-Argv 'last mod with a space and a trailing separator, log option after it' `
        ($head + @('--mods-dir', $spaced, '--mod', "$plain\@Mod;$spaced\@Space Mod\", '--log-file', $log)) $argv
    if ($log -notlike "$scratch\log dir\game-*.log") { throw "Unexpected log file: $log" }

    $argv = Get-LaunchedArgv 'run-game-with-mods.ps1' @{ ModsDir = "$plain\"; Mod = '@Mod\'; NoLog = $true }
    Assert-Argv 'trailing separators without a space' `
        ($head + @('--mods-dir', "$plain\", '--mod', "$plain\@Mod\")) $argv

    $argv = Get-LaunchedArgv 'run-game.ps1' @{
        Mission = 'Missions\My Test.Abel\'; Mod = "$spaced\@Space Mod\"; ExtraArgs = @('--dev'); NoLog = $true }
    Assert-Argv 'run-game.ps1 mission and mod with a space and a trailing separator' `
        ($head + @('--test-mission', 'Missions\My Test.Abel\', '--mod', "$spaced\@Space Mod\", '--dev')) $argv
} finally {
    $env:UD_TEST_ARGV_FILE = $previousArgvFile
    # The last stand-in may still be closing and hold its .exe or log files.
    for ($try = 0; (Test-Path -LiteralPath $scratch) -and $try -lt 20; $try++) {
        try { Remove-Item -LiteralPath $scratch -Recurse -Force -ErrorAction Stop } catch { Start-Sleep -Milliseconds 250 }
    }
}
