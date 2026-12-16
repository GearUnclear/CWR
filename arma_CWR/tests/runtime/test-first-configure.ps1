# run-game.ps1 must configure a missing build directory from any caller
# directory, and stop when that configure fails (issue #113). Runs the real
# script from a scratch copy with the real cmake and Ninja, on a stand-in
# project whose PoseidonGame target only copies a file, so it needs no compiler
# and no game data. Works in Windows PowerShell 5.1 and PowerShell 7.
$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest
$repo = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '../..'))
$scratch = Join-Path ([IO.Path]::GetTempPath()) ('ud-first-configure-' + [guid]::NewGuid().ToString('N'))
# The space checks that the source path reaches cmake as one argument.
$engine = Join-Path $scratch 'repo root/engine'
$game = Join-Path $scratch 'game'

function Put([string]$Path, [string]$Text) {
    [void][IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($Path))
    [IO.File]::WriteAllText($Path, $Text)
}
function Assert([bool]$Condition, [string]$Message) { if (-not $Condition) { throw $Message } }

# A function wins over a cmdlet of the same name, also inside a script called
# from here, so the launcher starts this instead of a game.
$launches = New-Object System.Collections.ArrayList
function Start-Process {
    param($FilePath, $ArgumentList, $WorkingDirectory, [switch]$PassThru)
    [void]$launches.Add($FilePath)
    [pscustomobject]@{ Id = $launches.Count }
}

# Runs the launcher from $From with no build directory; returns its error text.
function Invoke-FirstRun([string]$From, [string]$Preset) {
    $launches.Clear()
    foreach ($dir in 'build', 'dist') {
        $path = Join-Path $engine $dir
        if (Test-Path -LiteralPath $path) { Remove-Item -LiteralPath $path -Recurse -Force }
    }
    Push-Location -LiteralPath $From
    try {
        & (Join-Path $engine 'run-game.ps1') -DataDir $game -Preset $Preset -NoLog | Out-Host
        return ''
    } catch {
        return $_.ToString()
    } finally {
        Pop-Location
    }
}

$savedPath = $env:Path
try {
    [void][IO.Directory]::CreateDirectory($game)
    Put (Join-Path $engine 'stand-in.txt') 'synthetic fixture'
    Copy-Item -LiteralPath (Join-Path $repo 'run-game.ps1') -Destination $engine
    Put (Join-Path $engine 'CMakeLists.txt') @'
cmake_minimum_required(VERSION 3.21)
project(StandIn NONE)
if(BROKEN)
    message(FATAL_ERROR "stand-in configure failure")
endif()
add_custom_target(PoseidonGame COMMAND ${CMAKE_COMMAND} -E copy
    ${CMAKE_SOURCE_DIR}/stand-in.txt ${CMAKE_SOURCE_DIR}/dist/x64-win-rwdi/PoseidonGame.exe)
'@
    Put (Join-Path $engine 'CMakePresets.json') @'
{
  "version": 3,
  "configurePresets": [
    { "name": "win-x64-clang-rwdi", "generator": "Ninja", "binaryDir": "${sourceDir}/build/${presetName}" },
    { "name": "broken", "inherits": "win-x64-clang-rwdi", "cacheVariables": { "BROKEN": "ON" } }
  ]
}
'@

    $callers = [ordered]@{ 'the engine folder' = $engine; 'the repository root' = (Split-Path -Parent $engine) }
    foreach ($name in $callers.Keys) {
        $failure = Invoke-FirstRun $callers[$name] 'win-x64-clang-rwdi'
        Assert (-not $failure) "First run from ${name} failed: $failure"
        Assert ($launches.Count -eq 1) "First run from ${name}: expected 1 launch, got $($launches.Count)"
        Assert (Test-Path -LiteralPath $launches[0]) "First run from ${name}: nothing was built at $($launches[0])"
        Write-Host "PASS: first run from $name configures, builds and launches"

        $failure = Invoke-FirstRun $callers[$name] 'broken'
        Assert ($failure -like '*configure failed*') "Failed configure from ${name} was not reported as one: '$failure'"
        Assert ($launches.Count -eq 0) "Failed configure from ${name} still launched the game"
        Write-Host "PASS: a failed configure from $name stops the launcher"
    }
} finally {
    $env:Path = $savedPath
    if (Test-Path -LiteralPath $scratch) { Remove-Item -LiteralPath $scratch -Recurse -Force }
}
# A failed cmake leaves its exit code behind, which would fail the CI step.
$global:LASTEXITCODE = 0
