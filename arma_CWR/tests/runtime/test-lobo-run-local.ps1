# Checks tools/lobo/runtime/run-local.ps1 with a stand-in Trident runner and
# synthetic folders: no game data, no game. Windows only, because the wrapper
# is. Works in Windows PowerShell 5.1 and PowerShell 7.
$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest
$repo = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '../..'))
$scratch = Join-Path ([IO.Path]::GetTempPath()) ('ud-runlocal-' + [guid]::NewGuid().ToString('N'))
$engine = Join-Path $scratch 'Repo\arma_CWR'
$shadow = Join-Path $engine 'packages\RemasterUD'
$classic = Join-Path $scratch 'Repo\ARMA Cold War Assault [Classic]'
$wrapper = Join-Path $engine 'tools\lobo\runtime\run-local.ps1'
$tri = Join-Path $scratch 'tri.cmd'
$hostExe = (Get-Process -Id $PID).Path
$savedOverride = $env:UD_DATA_DIR
function Put([string]$Path, [string]$Text) {
    [void][IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($Path))
    [IO.File]::WriteAllText($Path, $Text)
}
function Assert([bool]$Condition, [string]$Message) { if (-not $Condition) { throw $Message } }
$script:runs = 0
function Invoke-Wrapper([string]$Test, [string[]]$Extra = @()) {
    $script:runs++
    $out = Join-Path $scratch "out$($script:runs)"
    $console = Join-Path $scratch "console$($script:runs).txt"
    $list = @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', $wrapper, '-Tri', $tri, '-TestPath', $Test, '-OutputDir', $out, '-TimeoutSeconds', '60') + $Extra
    $line = ($list | ForEach-Object { '"' + $_ + '"' }) -join ' '
    $process = Start-Process -FilePath $hostExe -ArgumentList $line -PassThru -Wait -WindowStyle Hidden -RedirectStandardOutput $console -RedirectStandardError "$console.err"
    $read = { param($p) if (Test-Path -LiteralPath $p) { [string](Get-Content -LiteralPath $p -Raw) } else { '' } }
    return [pscustomobject]@{
        Exit  = $process.ExitCode
        Runner = & $read (Join-Path $out 'runner.stdout.log')
        Roots = & $read (Join-Path $out 'roots.txt')
        Error = (& $read "$console.err") -replace '\s+', ' '
    }
}
try {
    foreach ($rel in @('tools/lobo/runtime/run-local.ps1', 'tools/runtime/UDDataDir.psm1')) {
        Put (Join-Path $engine $rel) ([IO.File]::ReadAllText((Join-Path $repo $rel)))
    }
    Put $tri "@echo off`r`necho ARGS %*`r`nexit /b 0`r`n"
    [void][IO.Directory]::CreateDirectory((Join-Path $shadow 'dtaExt'))
    [void][IO.Directory]::CreateDirectory((Join-Path $shadow '@LoBo'))
    [void][IO.Directory]::CreateDirectory($classic)
    Put (Join-Path $engine 't\mods.test.sqf') 'x'
    Put (Join-Path $engine 't\mods.test.toml') "# was: extra_args = [`"--mod`", `"@commented`"]`nextra_args = [`"--dev`", `"--mods-dir`", `".`", `"--mod`", `"@LoBo;@gone`"]`n"
    Put (Join-Path $engine 't\pinned.test\test.toml') "data_dir = `"packages/Other`"`nextra_args = [`n  `"--mods-dir`", `".`",`n  `"--mod`", `"@LoBo`",`n]`n"
    $env:UD_DATA_DIR = $null

    $run = Invoke-Wrapper 't/mods.test.sqf'
    Assert ($run.Exit -eq 0) "Default run failed: $($run.Error)"
    Assert ($run.Runner.Contains("--data-dir`" `"$shadow`"")) "Default data dir is not the Remaster shadow: $($run.Runner)"
    Assert ($run.Roots.Contains("data_dir=$shadow")) 'roots.txt lacks the data dir'
    Assert ($run.Roots.Contains("mod=$shadow\@LoBo found (mods.test.toml)")) "roots.txt lacks the mounted mod: $($run.Roots)"
    Assert ($run.Roots.Contains("mod=$shadow\@gone MISSING (mods.test.toml)")) "roots.txt hides a missing mod: $($run.Roots)"
    Assert (-not $run.Roots.Contains('@commented')) 'roots.txt lists a mod from a comment'

    # A pinned data_dir wins in Trident, so its mods must be looked up there.
    $run = Invoke-Wrapper 't/pinned.test'
    Assert ($run.Exit -eq 0) "Pinned run failed: $($run.Error)"
    Assert ($run.Roots.Contains("pinned_data_dir=$engine\packages\Other (test.toml)")) "roots.txt lacks the pin: $($run.Roots)"
    Assert ($run.Roots.Contains("mod=$engine\packages\Other\@LoBo MISSING (test.toml)")) "Pinned mod resolved elsewhere: $($run.Roots)"

    # Classic stays reachable, but only by name.
    $run = Invoke-Wrapper 't/mods.test.sqf' @('-DataDir', $classic)
    Assert ($run.Exit -eq 0) "Explicit Classic run failed: $($run.Error)"
    Assert ($run.Runner.Contains("--data-dir`" `"$classic`"")) 'Explicit -DataDir was not passed through'
    Assert ($run.Roots.Contains('data_dir_has_dtaExt=False')) 'roots.txt does not mark non-Remaster data'

    Remove-Item -LiteralPath (Join-Path $engine 'packages') -Recurse -Force
    $run = Invoke-Wrapper 't/mods.test.sqf'
    Assert ($run.Exit -ne 0) 'Without a shadow the wrapper ran anyway'
    Assert ($run.Runner -eq '') "Without a shadow the runner was started: $($run.Runner)"
    Write-Output 'PASS: run-local.ps1 defaults to the Remaster shadow, records data and mod roots, and uses Classic only when told.'
} finally {
    $env:UD_DATA_DIR = $savedOverride
    if (Test-Path -LiteralPath $scratch) { Remove-Item -LiteralPath $scratch -Recurse -Force }
}
