# Two launches in the same second that share a log folder must not share log
# files (issue #114). No game and no game data: the clock is fixed, and
# Start-Process is replaced by a stub that writes the three logs the way a real
# launch does, truncating whatever is already there.
#
# play-guerrilla.ps1 needs PowerShell 7, so Windows PowerShell 5.1 only covers
# run-game.ps1.
$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest
$repo = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '../..'))
$scratch = Join-Path ([IO.Path]::GetTempPath()) ('ud-launch-logs-' + [guid]::NewGuid().ToString('N'))

function Put([string]$Path, [string]$Text) {
    [void][IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($Path))
    [IO.File]::WriteAllText($Path, $Text)
}
function Assert([bool]$Condition, [string]$Message) { if (-not $Condition) { throw $Message } }

# A function wins over a cmdlet of the same name, also inside a script called
# from here, so the launchers pick up both stubs.
function Get-Date { param([string]$Format) ([datetime]'2026-01-02T03:04:05').ToString($Format) }
$launches = New-Object System.Collections.ArrayList
function Start-Process {
    param($FilePath, $ArgumentList, $WorkingDirectory, $RedirectStandardOutput, $RedirectStandardError, [switch]$PassThru)
    $run = $launches.Count + 1
    Assert ((@($ArgumentList) -join ' ') -match '--log-file (\S+)') 'launcher passed no --log-file'
    $logs = [ordered]@{ engine = $Matches[1]; stdout = $RedirectStandardOutput; stderr = $RedirectStandardError }
    foreach ($kind in $logs.Keys) { Put $logs[$kind] "$kind of run $run" }
    [void]$launches.Add($logs)
    [pscustomobject]@{ Id = $run }
}

function Test-SameSecondLaunches([string]$Name, [scriptblock]$Launch) {
    $launches.Clear()
    & $Launch | Out-Null
    & $Launch | Out-Null
    Assert ($launches.Count -eq 2) "${Name}: expected 2 launches, got $($launches.Count)"
    for ($i = 0; $i -lt 2; $i++) {
        foreach ($kind in $launches[$i].Keys) {
            $path = $launches[$i][$kind]
            $text = [IO.File]::ReadAllText($path)
            Assert ($text -eq "$kind of run $($i + 1)") "${Name}: run $($i + 1) lost its $kind log, $path holds '$text'"
            Assert ([IO.Path]::GetFileName($path) -like 'game-20260102-030405*') "${Name}: no launch time in $path"
        }
    }
    Write-Host "OK $Name"
}

try {
    # run-game.ps1 finds the exe next to itself, so it runs from a scratch copy.
    $engineRoot = Join-Path $scratch 'engine'
    $exe = Join-Path $engineRoot 'dist/x64-win-rwdi/PoseidonGame.exe'
    Put $exe 'synthetic fixture'
    Copy-Item -LiteralPath (Join-Path $repo 'run-game.ps1') -Destination $engineRoot
    $game = Join-Path $scratch 'game'
    foreach ($rel in 'bin/remaster.cpp', 'bin/resource-extra.cpp', 'bin/ud-mainmenu.hpp', 'gmcore/init.sqs', 'fonts/cwr_body.ttf') {
        Put (Join-Path $game $rel) 'synthetic fixture'
    }

    Test-SameSecondLaunches 'run-game.ps1' {
        & (Join-Path $engineRoot 'run-game.ps1') -DataDir $game -SkipBuild -LogDir (Join-Path $scratch 'logs-run')
    }
    if ($PSVersionTable.PSVersion.Major -ge 7) {
        Test-SameSecondLaunches 'play-guerrilla.ps1' {
            & (Join-Path $repo 'play-guerrilla.ps1') -GameDir $game -GameExe $exe -LogDir (Join-Path $scratch 'logs-play')
        }
    } else {
        Write-Host 'SKIP play-guerrilla.ps1 (needs PowerShell 7)'
    }
} finally {
    if (Test-Path -LiteralPath $scratch) { Remove-Item -LiteralPath $scratch -Recurse -Force }
}
