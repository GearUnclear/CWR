# Draws UD's own vehicle lamp lens as a DXT1 .pac, entirely from the maths below.
# The stock data\ural_svetlomet.pac is 32x32 with purple and green blocks that read
# as a face under long lenses (#242). No stock pixels are read or copied, and the
# image is generated at setup time so no game-format binary has to be tracked.
Set-StrictMode -Version Latest

<#
.SYNOPSIS
    Return the bytes of the lamp lens .pac (DXT1, full mip chain down to 4x4).
#>
function Get-LampLensPac {
    $size = 128   # the stock texture is 32
    # Grey level (0..1) by distance from the centre, where 1 is the circle touching
    # the texture edge: bright glass falling off outwards, then a dark seat ring.
    # Radially symmetric, so it looks the same whichever way a model maps it.
    # t * t * (3 - 2 * t) is the usual smooth step.
    $grey = [double[]]::new($size * $size)
    for ($y = 0; $y -lt $size; $y++) {
        $dy = (2 * $y + 1 - $size) / $size
        for ($x = 0; $x -lt $size; $x++) {
            $dx = (2 * $x + 1 - $size) / $size
            $radius = [Math]::Sqrt($dx * $dx + $dy * $dy)
            $t = [Math]::Clamp($radius / 0.86, 0.0, 1.0)
            $glass = 0.97 - 0.24 * $t * $t * (3 - 2 * $t)
            $t = [Math]::Clamp(($radius - 0.92) / 0.08, 0.0, 1.0)
            $ring = 0.36 + 0.12 * $t * $t * (3 - 2 * $t)
            $t = [Math]::Clamp(($radius - 0.82) / 0.10, 0.0, 1.0)
            $edge = $t * $t * (3 - 2 * $t)
            $grey[$y * $size + $x] = $glass * (1 - $edge) + $ring * $edge
        }
    }
    $average = [byte][Math]::Round(255 * ($grey | Measure-Object -Average).Average)

    $memory = [IO.MemoryStream]::new()
    $writer = [IO.BinaryWriter]::new($memory)
    try {
        $writer.Write([uint16]0xFF01)                                    # DXT1
        $writer.Write([Text.Encoding]::ASCII.GetBytes('GGATCGVA'))       # average colour
        $writer.Write([uint32]4)
        $writer.Write([byte[]]@($average, $average, $average, 255))
        $writer.Write([Text.Encoding]::ASCII.GetBytes('GGATSFFO'))       # mip offsets, filled in below
        $writer.Write([uint32]64)
        $offsetTable = $memory.Position
        $writer.Write([byte[]]::new(64))
        $writer.Write([uint16]0)                                         # no palette
        $offsets = @()
        $texels = [double[]]::new(16)
        $codes = @(1, 3, 2, 0)                                           # low, 1/3, 2/3, high
        for ($side = $size; $side -ge 4; $side = $side -shr 1) {
            if ($side -ne $size) {
                # Halve with a 2x2 box filter.
                $smaller = [double[]]::new($side * $side)
                for ($y = 0; $y -lt $side; $y++) {
                    for ($x = 0; $x -lt $side; $x++) {
                        $i = 4 * $y * $side + 2 * $x
                        $smaller[$y * $side + $x] = ($grey[$i] + $grey[$i + 1] +
                            $grey[$i + 2 * $side] + $grey[$i + 2 * $side + 1]) / 4
                    }
                }
                $grey = $smaller
            }
            $offsets += [uint32]$memory.Position
            $writer.Write([uint16]$side)
            $writer.Write([uint16]$side)
            $bytes = $side * $side / 2
            $writer.Write([byte[]]@(($bytes -band 255), (($bytes -shr 8) -band 255), ($bytes -shr 16)))
            for ($by = 0; $by -lt $side; $by += 4) {
                for ($bx = 0; $bx -lt $side; $bx += 4) {
                    $darkest = 31.0
                    $brightest = 0.0
                    for ($i = 0; $i -lt 16; $i++) {
                        $texel = 31 * $grey[($by + ($i -shr 2)) * $side + $bx + ($i -band 3)]
                        $texels[$i] = $texel
                        if ($texel -lt $darkest) { $darkest = $texel }
                        if ($texel -gt $brightest) { $brightest = $texel }
                    }
                    $low = [int][Math]::Floor($darkest)
                    # The first endpoint must be the larger, or DXT1 switches to its
                    # 1-bit alpha mode and the lens stops being opaque.
                    $high = [Math]::Max([int][Math]::Ceiling($brightest), $low + 1)
                    foreach ($level in @($high, $low)) {
                        # Same level in all three channels: 5 bits, and 6 for green.
                        $green = ($level -shl 1) -bor ($level -shr 4)
                        $writer.Write([uint16](($level -shl 11) -bor ($green -shl 5) -bor $level))
                    }
                    [uint32]$indices = 0
                    for ($i = 0; $i -lt 16; $i++) {
                        $third = [int][Math]::Round(3 * ($texels[$i] - $low) / ($high - $low))
                        $indices = $indices -bor ([uint32]$codes[$third] -shl (2 * $i))
                    }
                    $writer.Write($indices)
                }
            }
        }
        $writer.Write([byte[]]::new(6))                                  # end of mips
        $writer.Flush()
        $memory.Position = $offsetTable
        foreach ($offset in $offsets) { $writer.Write($offset) }
        $writer.Flush()
        return , $memory.ToArray()
    } finally {
        $writer.Dispose()
    }
}

Export-ModuleMember -Function Get-LampLensPac
