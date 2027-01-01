# Windows command-line quoting for the launch scripts (run-game.ps1,
# run-game-with-mods.ps1). Works in Windows PowerShell 5.1 and PowerShell 7.
Set-StrictMode -Version Latest

function ConvertTo-NativeArgument {
    <#
    .SYNOPSIS
        Quotes one value so the started program reads it back unchanged.
    .DESCRIPTION
        Start-Process joins -ArgumentList elements with spaces and quotes
        nothing, so a value with a space must carry its own quotes. By the
        Windows argv rules a backslash is special only before a quote, so the
        backslashes there, and the ones at the end of the value (before the
        closing quote), are doubled. Plain '"' + $Value + '"' is wrong for a
        folder that ends in "\": the \" reads as a literal quote, and the
        value runs on into the options after it (issue #146).
    #>
    [CmdletBinding()]
    [OutputType([string])]
    param([Parameter(Position = 0)][AllowEmptyString()][string]$Value)

    if ($Value -and $Value -notmatch '[\s"]') { return $Value }
    $escaped = [regex]::Replace($Value, '(\\*)"', { param($m) ($m.Groups[1].Value * 2) + '\"' })
    $escaped = [regex]::Replace($escaped, '(\\+)$', { param($m) $m.Groups[1].Value * 2 })
    return '"' + $escaped + '"'
}

Export-ModuleMember -Function ConvertTo-NativeArgument
