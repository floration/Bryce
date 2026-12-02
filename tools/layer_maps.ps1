# One labelled sheet per world-gen layer (seed 1), each at 128 km, 32 km, 8 km and 1 km around the spawn, above the
# finished map at the same scales. Usage: powershell -ExecutionPolicy Bypass -File tools\layer_maps.ps1 <tag> [layer]
# Writes docs\shots\layers\<tag>_<layer>.png
param([string]$tag = 'latest', [string]$only = '')
$ErrorActionPreference = 'Stop'
Set-Location (Split-Path $PSScriptRoot -Parent)
Add-Type -AssemblyName System.Drawing
$out = 'docs\shots\layers'
$tmp = "$env:TEMP\bryce_layers"
New-Item -ItemType Directory -Force $out, $tmp | Out-Null
& g++ -std=c++17 -O2 -Isrc tools\layer_maps.cpp src\gen.cpp src\blocks.cpp -o build\layer_maps.exe
if ($LASTEXITCODE -ne 0) { exit 1 }
& build\layer_maps.exe 1 $tmp 400
$font = New-Object System.Drawing.Font('Segoe UI', 13, [System.Drawing.FontStyle]::Bold)
$small = New-Object System.Drawing.Font('Segoe UI', 10)
$white = [System.Drawing.Brushes]::White
$bg = New-Object System.Drawing.SolidBrush ([System.Drawing.Color]::FromArgb(190, 15, 15, 20))
$spans = '128 km', '32 km', '8 km', '1 km'
foreach ($f in Get-ChildItem "$tmp\layer_*.ppm") {
    $name = $f.BaseName.Substring(6)
    if ($only -and $name -ne $only) { continue }
    $b = [IO.File]::ReadAllBytes($f.FullName)
    $pos = 0; $tok = 0
    while ($tok -lt 4) { while ($b[$pos] -le 32) { $pos++ }; while ($b[$pos] -gt 32) { $pos++ }; $tok++ }
    $hdr = [Text.Encoding]::ASCII.GetString($b, 0, $pos).Split(" `n", [StringSplitOptions]::RemoveEmptyEntries)
    $pos++
    $w = [int]$hdr[1]; $h = [int]$hdr[2]
    $top = 34
    $bmp = New-Object System.Drawing.Bitmap $w, ($h + $top), ([System.Drawing.Imaging.PixelFormat]::Format24bppRgb)
    $d = $bmp.LockBits((New-Object System.Drawing.Rectangle 0, 0, $w, ($h + $top)), 'WriteOnly', $bmp.PixelFormat)
    $row = New-Object byte[] ($w * 3)
    for ($j = 0; $j -lt $h; $j++) {
        $o = $pos + $j * $w * 3
        for ($i = 0; $i -lt $w * 3; $i += 3) { $row[$i] = $b[$o + $i + 2]; $row[$i + 1] = $b[$o + $i + 1]; $row[$i + 2] = $b[$o + $i] }
        [Runtime.InteropServices.Marshal]::Copy($row, 0, [IntPtr]($d.Scan0.ToInt64() + ($j + $top) * $d.Stride), $w * 3)
    }
    $bmp.UnlockBits($d)
    $g = [System.Drawing.Graphics]::FromImage($bmp)
    $g.TextRenderingHint = 'AntiAlias'
    $g.FillRectangle((New-Object System.Drawing.SolidBrush ([System.Drawing.Color]::FromArgb(26, 26, 26))), 0, 0, $w, $top)
    $g.DrawString("$tag  -  $name (top) vs the finished map (bottom), centred on the spawn", $font, $white, 8, 6)
    $T = 400; $gap = 6
    for ($s = 0; $s -lt 4; $s++) {
        $x = $gap + $s * ($T + $gap)
        foreach ($yy in @(($top + $gap), ($top + 2 * $gap + $T))) {
            $sz = $g.MeasureString($spans[$s], $small)
            $g.FillRectangle($bg, $x + 4, $yy + 4, $sz.Width + 6, $sz.Height + 2)
            $g.DrawString($spans[$s], $small, $white, $x + 7, $yy + 5)
        }
        # spawn marker
        $cx = $x + $T / 2; $cy = $top + $gap + $T / 2
        foreach ($cyy in @($cy, ($cy + $T + $gap))) {
            $g.DrawLine([System.Drawing.Pens]::Magenta, $cx - 6, $cyy, $cx + 6, $cyy); $g.DrawLine([System.Drawing.Pens]::Magenta, $cx, $cyy - 6, $cx, $cyy + 6)
        }
    }
    $bmp.Save("$out\$($tag)_$name.png", [System.Drawing.Imaging.ImageFormat]::Png)
    $g.Dispose(); $bmp.Dispose()
    Write-Host "$out\$($tag)_$name.png"
}
