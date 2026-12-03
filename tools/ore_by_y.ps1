# Chart of every ore and resource as a percent of all blocks (air included) by Y, around the spawn.
# Usage: powershell -ExecutionPolicy Bypass -File tools\ore_by_y.ps1 <tag> [square blocks, 16384] [chunks, 160] [-csv existing.csv]
# Writes docs\shots\views\<tag>_ore_by_y.png (columns: resources; rows: Y; colour: log of percent of all blocks).
# The cells are drawn by build\heat.exe (C++); PowerShell only adds the labels.
param([string]$tag = 'latest', [int]$size = 16384, [int]$chunks = 160, [string]$csv = '')
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
Set-Location $root
if (-not $csv) {
    & g++ -std=c++17 -O2 -Isrc tools\ore_by_y.cpp src\voxel.cpp src\gen.cpp src\blocks.cpp -o build\ore_by_y.exe
    if ($LASTEXITCODE -ne 0) { exit 1 }
    $csv = 'build\ore_by_y.csv'
    & build\ore_by_y.exe 1 $csv $size $chunks 16 2>$null
}
& g++ -std=c++17 -O2 tools\heat.cpp -o build\heat.exe
& g++ -std=c++17 -O2 tools\ppm2bmp.cpp -o build\ppm2bmp.exe
& build\heat.exe $csv build\heat.ppm build\heat.txt | Out-Null
& build\ppm2bmp.exe build\heat.ppm build\heat.bmp | Out-Null
Add-Type -AssemblyName System.Drawing
$lay = Get-Content build\heat.txt
$hd = $lay[0].Split(' ') | ForEach-Object { [int]$_ }
$nc = $hd[0]; $n = $hd[1]; $cw = $hd[2]; $rh = $hd[3]
$cols = $lay[1..$nc]; $ys = $lay[($nc + 1)..($nc + $n)] | ForEach-Object { [int]$_ }
$cells = [System.Drawing.Bitmap]::FromFile((Join-Path $root 'build\heat.bmp'))
$left = 90; $top = 230; $right = 260
$W = $left + $nc * $cw + $right; $H = $top + $n * $rh + 60
$bmp = New-Object System.Drawing.Bitmap $W, $H
$g = [System.Drawing.Graphics]::FromImage($bmp)
$g.TextRenderingHint = 'AntiAlias'
$g.Clear([System.Drawing.Color]::FromArgb(22, 22, 26))
$g.DrawImageUnscaled($cells, $left, $top)
$font = New-Object System.Drawing.Font('Segoe UI', 9); $big = New-Object System.Drawing.Font('Segoe UI', 14, [System.Drawing.FontStyle]::Bold)
$white = [System.Drawing.Brushes]::White; $dim = New-Object System.Drawing.SolidBrush ([System.Drawing.Color]::FromArgb(170, 170, 170))
$g.DrawString("Ores and resources: percent of ALL blocks (air included) at each Y, $chunks chunks in a $($size/1024)k x $($size/1024)k square around the spawn (seed 1), $tag", $big, $white, 10, 8)
for ($c = 0; $c -lt $nc; $c++) {
    $st = $g.Save(); $g.TranslateTransform($left + $c * $cw + 10, $top - 6); $g.RotateTransform(-60)
    $g.DrawString($cols[$c], $font, $white, 0, 0); $g.Restore($st)
}
for ($r = 0; $r -lt $n; $r += 16) {
    $g.DrawString("Y $($ys[$r])", $font, $dim, 8, $top + $r * $rh - 6)
    $g.DrawLine([System.Drawing.Pens]::DimGray, $left - 6, $top + $r * $rh, $left + $nc * $cw, $top + $r * $rh)
}
for ($r = 0; $r -lt $n; $r++) { if ($ys[$r] -le 0) { $yy = $top + $r * $rh; $g.DrawLine([System.Drawing.Pens]::DeepSkyBlue, $left - 6, $yy, $left + $nc * $cw, $yy); $g.DrawString('sea level', $font, [System.Drawing.Brushes]::DeepSkyBlue, $left + $nc * $cw + 4, $yy - 7); break } }
# legend (same colour ramp as heat.cpp)
$stops = @(@(30, 40, 120), @(30, 150, 200), @(120, 210, 120), @(245, 220, 70), @(220, 60, 40))
$lx = $left + $nc * $cw + 30; $ly = $top + 40
$g.DrawString('percent of all blocks', $font, $white, $lx, $ly - 22)
$labels = '10%', '1%', '0.1%', '0.01%', '0.001%', '0.0001%'
for ($i = 0; $i -lt 6; $i++) {
    $t = (5 - $i) / 5.0; $s = $t * 4; $k = [Math]::Min(3, [int][Math]::Floor($s)); $f = $s - $k
    $col = [System.Drawing.Color]::FromArgb([int]($stops[$k][0] + ($stops[$k + 1][0] - $stops[$k][0]) * $f), [int]($stops[$k][1] + ($stops[$k + 1][1] - $stops[$k][1]) * $f), [int]($stops[$k][2] + ($stops[$k + 1][2] - $stops[$k][2]) * $f))
    $b = New-Object System.Drawing.SolidBrush $col; $g.FillRectangle($b, $lx, $ly, 24, 18); $b.Dispose()
    $g.DrawString($labels[$i], $font, $white, $lx + 30, $ly + 2); $ly += 22
}
$b = New-Object System.Drawing.SolidBrush ([System.Drawing.Color]::FromArgb(32, 32, 38)); $g.FillRectangle($b, $lx, $ly, 24, 18); $g.DrawString('none', $font, $white, $lx + 30, $ly + 2)
$out = Join-Path $root "docs\shots\views\$($tag)_ore_by_y.png"
$bmp.Save($out, [System.Drawing.Imaging.ImageFormat]::Png); $g.Dispose(); $bmp.Dispose(); $cells.Dispose()
Write-Host $out
