<#
.SYNOPSIS
    Copy the unmodified retail Remaster out of the Steam library, for the tests
    that pin packages/Game.
.DESCRIPTION
    Runs on Windows PowerShell 5.1 and on PowerShell 7. Every file is a real
    copy: unlike new-remaster-shadow.ps1 there are no junctions back to the
    source, and unlike a shadow it must never be prepared by setup.

    Only Bohemia's payload is copied. Mod folders (@*) and engine logs in the
    source root are skipped. A source that setup-guerrilla.ps1 has prepared, or
    that holds links, is refused because it is not the retail package. Run
    Steam's "Verify integrity of game files" first so the source is pristine.

    The copy is checked by hash, then <Destination>.manifest.json is written
    beside it with the Remaster version and every file's path, size and
    SHA-256. A copy without a manifest is an interrupted one. An existing copy
    is never updated in place: after a Steam update, delete the copy and its
    manifest and run this again.
.EXAMPLE
    powershell -NoProfile -File tools/runtime/new-remaster-retail-copy.ps1 `
      -Source 'D:/SteamLibrary/steamapps/common/ARMA Cold War Assault/Remastered' `
      -Destination 'D:/Arma_CWA/tmp/remaster-retail'
#>
#requires -Version 5.1
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$Source,
    [Parameter(Mandatory)][string]$Destination
)
$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest
Import-Module (Join-Path $PSScriptRoot 'InstallTree.psm1') -Force
# Relative paths resolve against the PowerShell location, which Windows
# PowerShell 5.1 does not mirror into the process working directory.
$separators = [char[]]@('/', '\')
$Source = [IO.Path]::GetFullPath($ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Source)).TrimEnd($separators)
$Destination = [IO.Path]::GetFullPath($ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Destination)).TrimEnd($separators)
$manifestPath = "$Destination.manifest.json"

if (-not (Test-Path -LiteralPath $Source -PathType Container)) { throw "Source missing: $Source" }
if ($Destination.Split($separators) -contains 'steamapps') { throw "Destination must be outside the Steam library: $Destination" }
# No link anywhere on the way, so the destination cannot lead back into Steam.
Assert-PlainPath $Destination
if (($Destination + '/').Replace('\', '/').StartsWith(($Source + '/').Replace('\', '/'), [StringComparison]::OrdinalIgnoreCase)) {
    throw 'Destination must not sit inside the source package.'
}
foreach ($path in @($Destination, $manifestPath)) {
    if (Test-Path -LiteralPath $path) { throw "Already exists, delete the copy and its manifest to rebuild: $path" }
}

$payload = @(Get-ChildItem -LiteralPath $Source -Force | Where-Object { $_.Name -notlike '@*' -and $_.Extension -ine '.log' })
$names = @($payload | ForEach-Object { $_.Name })
if ($names -inotcontains 'BIN' -or $names -inotcontains 'dtaExt') { throw "Not a Remaster folder (BIN and dtaExt expected): $Source" }
if ($names -icontains 'gmcore' -or $names -icontains '.ud-backups') { throw "Source was prepared by setup-guerrilla.ps1, so it is not the retail package: $Source" }
$entries = @($payload) + @($payload | Where-Object { $_.PSIsContainer } | ForEach-Object { Get-ChildItem -LiteralPath $_.FullName -Recurse -Force })
foreach ($entry in $entries) {
    if ($entry.Attributes -band [IO.FileAttributes]::ReparsePoint) { throw "Source holds a link, so it is not the retail package: $($entry.FullName)" }
}

[void][IO.Directory]::CreateDirectory($Destination)
$files = New-Object System.Collections.Generic.List[object]
foreach ($entry in $entries) {
    $relative = $entry.FullName.Substring($Source.Length + 1)
    $target = Join-Path $Destination $relative
    if ($entry.PSIsContainer) { [void][IO.Directory]::CreateDirectory($target); continue }
    [void][IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($target))
    [IO.File]::Copy($entry.FullName, $target)
    $hash = (Get-FileHash -LiteralPath $target -Algorithm SHA256).Hash
    if ($hash -ne (Get-FileHash -LiteralPath $entry.FullName -Algorithm SHA256).Hash) { throw "Copy differs from the source: $relative" }
    $files.Add([pscustomobject]@{ path = $relative.Replace('\', '/'); size = $entry.Length; sha256 = $hash })
}

$version = $null
$engine = Join-Path $Source 'PoseidonGame.exe'
if (Test-Path -LiteralPath $engine) { $version = [Diagnostics.FileVersionInfo]::GetVersionInfo($engine).FileVersion }
if (-not $version) { $version = 'unknown' }
$manifest = [pscustomobject]@{
    source = $Source
    remasterVersion = $version
    copiedUtc = [DateTime]::UtcNow.ToString('yyyy-MM-ddTHH:mm:ssZ')
    files = $files.ToArray()
}
[IO.File]::WriteAllText($manifestPath, (ConvertTo-Json -InputObject $manifest -Depth 4))
Write-Output "Retail copy ready: $Destination (Remaster $version, $($files.Count) files, manifest $manifestPath)"
