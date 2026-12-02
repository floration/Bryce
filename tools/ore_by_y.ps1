# Chart of every ore and resource as a percent of all blocks (air included) by Y, around the spawn.
# Usage: powershell -ExecutionPolicy Bypass -File tools\ore_by_y.ps1 <tag> [square blocks, 16384] [chunks, 160]
# Writes docs\shots\views\<tag>_ore_by_y.png (columns: resources; rows: Y; colour: log of percent of all blocks).
param([string]$tag = 'latest', [int]$size = 16384, [int]$chunks = 160)
$ErrorActionPreference = 'Stop'
Set-Location (Split-Path $PSScriptRoot -Parent)
& g++ -std=c++17 -O2 -Isrc tools\ore_by_y.cpp src\voxel.cpp src\gen.cpp src\blocks.cpp -o build\ore_by_y.exe
if ($LASTEXITCODE -ne 0) { exit 1 }
& build\ore_by_y.exe 1 build\ore_by_y.csv $size $chunks 16 2>$null
Add-Type -AssemblyName System.Drawing
$rows = Import-Csv build\ore_by_y.csv
$skip = 'Dry grass', 'Mushroom stem', 'Red mushroom cap', 'Brown mushroom cap', 'Lush grass', 'Sandy grass', 'Peat'
$cols = @($rows[0].PSObject.Properties.Name | Where-Object { $_ -ne 'y' -and $skip -notcontains $_ })
# keep only Y bins from the highest bin with anything down to the lowest
$ys = @($rows | ForEach-Object { [int]$_.y })
$any = @(for ($i = 0; $i -lt $rows.Count; $i++) { $s = 0.0; foreach ($c in $cols) { $s += [double]$rows[$i].$c }; if ($s -gt 0) { $i } })
$i0 = [Math]::Max(0, $any[0] - 2); $i1 = [Math]::Min($rows.Count - 1, $any[-1] + 2)
$n = $i1 - $i0 + 1
$cw = 34; $rh = 3; $left = 90; $top = 230; $right = 260
$W = $left + $cols.Count * $cw + $right; $H = $top + $n * $rh + 60
$bmp = New-Object System.Drawing.Bitmap $W, $H
$g = [System.Drawing.Graphics]::FromImage($bmp)
$g.TextRenderingHint = 'AntiAlias'
$g.Clear([System.Drawing.Color]::FromArgb(22, 22, 26))
$font = New-Object System.Drawing.Font('Segoe UI', 9); $big = New-Object System.Drawing.Font('Segoe UI', 14, [System.Drawing.FontStyle]::Bold)
$white = [System.Drawing.Brushes]::White; $dim = New-Object System.Drawing.SolidBrush ([System.Drawing.Color]::FromArgb(170, 170, 170))
$g.DrawString("Ores and resources: percent of ALL blocks (air included) at each Y, $chunks chunks in a $($size/1024)k x $($size/1024)k square around the spawn (seed 1)", $big, $white, 10, 8)
# colour: log10(percent) from -4 (0.0001%) to 1 (10%)
function Col([double]$p) {
    if ($p -le 0) { return [System.Drawing.Color]::FromArgb(32, 32, 38) }
    $t = ([Math]::Log10($p) + 4) / 5; $t = [Math]::Max(0, [Math]::Min(1, $t))
    $stops = @(@(30, 40, 120), @(30, 150, 200), @(120, 210, 120), @(245, 220, 70), @(220, 60, 40))
    $s = $t * 4; $k = [Math]::Min(3, [int][Math]::Floor($s)); $f = $s - $k
    $c = @(0, 1, 2 | ForEach-Object { [int]($stops[$k][$_] + ($stops[$k + 1][$_] - $stops[$k][$_]) * $f) })
    return [System.Drawing.Color]::FromArgb($c[0], $c[1], $c[2])
}
for ($c = 0; $c -lt $cols.Count; $c++) {
    $x = $left + $c * $cw
    $st = $g.Save(); $g.TranslateTransform($x + 10, $top - 6); $g.RotateTransform(-60)
    $g.DrawString($cols[$c], $font, $white, 0, 0); $g.Restore($st)
    for ($r = 0; $r -lt $n; $r++) {
        $p = [double]$rows[$i0 + $r].($cols[$c])
        $b = New-Object System.Drawing.SolidBrush (Col $p)
        $g.FillRectangle($b, $x, $top + $r * $rh, $cw - 2, $rh); $b.Dispose()
    }
}
for ($r = 0; $r -lt $n; $r += 16) {
    $y = [int]$rows[$i0 + $r].y
    $g.DrawString("Y $y", $font, $dim, 8, $top + $r * $rh - 6)
    $g.DrawLine([System.Drawing.Pens]::DimGray, $left - 6, $top + $r * $rh, $left + $cols.Count * $cw, $top + $r * $rh)
}
# sea level line
for ($r = 0; $r -lt $n; $r++) { if ([int]$rows[$i0 + $r].y -le 0) { $g.DrawLine([System.Drawing.Pens]::DeepSkyBlue, $left - 6, $top + $r * $rh, $left + $cols.Count * $cw, $top + $r * $rh); $g.DrawString('sea level', $font, [System.Drawing.Brushes]::DeepSkyBlue, $left + $cols.Count * $cw + 4, $top + $r * $rh - 7); break } }
# legend
$lx = $left + $cols.Count * $cw + 30; $ly = $top + 40
$g.DrawString('percent of all blocks', $font, $white, $lx, $ly - 22)
foreach ($e in 1, 0, -1, -2, -3, -4) {
    $b = New-Object System.Drawing.SolidBrush (Col ([Math]::Pow(10, $e)))
    $g.FillRectangle($b, $lx, $ly, 24, 18); $b.Dispose()
    $g.DrawString(('{0}%' -f [Math]::Pow(10, $e)), $font, $white, $lx + 30, $ly + 2); $ly += 22
}
$b = New-Object System.Drawing.SolidBrush (Col 0); $g.FillRectangle($b, $lx, $ly, 24, 18); $g.DrawString('none', $font, $white, $lx + 30, $ly + 2)
$out = "docs\shots\views\$($tag)_ore_by_y.png"
$bmp.Save($out, [System.Drawing.Imaging.ImageFormat]::Png); $g.Dispose(); $bmp.Dispose()
Write-Host $out
