# Two shots of each biome type (seed 1): straight down from a given height, and angled (150 higher, 300 south,
# looking north and down 35 degrees), combined into one labelled sheet docs\shots\views\<tag>_biomes.png.
# Spots come from tools\biome_spots.cpp (or are passed in spots.txt lines: name x z y).
# Usage: powershell -ExecutionPolicy Bypass -File tools\biomeshots.ps1 <tag> [spots file]
param([string]$tag = 'latest', [string]$spots = '')
$ErrorActionPreference = 'Stop'
Set-Location (Split-Path $PSScriptRoot -Parent)
Add-Type -AssemblyName System.Drawing
$out = 'docs\shots\views'
if (-not $spots) {
    & g++ -std=c++17 -O2 -Isrc tools\biome_spots.cpp src\gen.cpp src\blocks.cpp -o build\biome_spots.exe
    $list = & build\biome_spots.exe 1 | Where-Object { $_ -notmatch 'none' } | ForEach-Object {
        $p = $_.Split(' '); "$($p[1]) $($p[2]) $($p[3]) $([int]$p[4] + 50)" }
} else { $list = Get-Content $spots | Where-Object { $_.Trim() } }
$rows = @()
foreach ($line in $list) {
    $p = $line.Split(' ', [StringSplitOptions]::RemoveEmptyEntries)
    $name = $p[0]; $x = [int]$p[1]; $z = [int]$p[2]; $y = [int]$p[3]
    $shots = @(
        # (straight down: only the chunks right below, a short view; angled: the full near view, no wait for the far terrain)
        @{ k = 'down'; a = "-at $x $z -y $y -pitch -1.5707 -yaw 0 -near -view 8 -frames 120000" },
        @{ k = 'angle'; a = "-at $x $($z + 300) -y $($y + 150) -pitch -0.6109 -yaw 0 -near -frames 120000" }
    )
    $imgs = @()
    foreach ($s in $shots) {
        $raw = "$env:TEMP\bryce_biome_$($name)_$($s.k).bmp"  # (one file each: the loaded image keeps it locked)
        if (Test-Path $raw) { Remove-Item $raw }
        Start-Process -FilePath 'build\Bryce.exe' -ArgumentList "-shot $raw $($s.a) -tod 0.35" -Wait
        if (Test-Path $raw) { $imgs += [System.Drawing.Image]::FromFile($raw) } else { $imgs += $null }
    }
    $rows += , @($name, $x, $z, $y, $imgs)
    Write-Host "$name ok"
}
# sheet: one row per biome, label strip on the left, two 640x360 shots
$cw = 640; $ch = 360; $lw = 230
$sheet = New-Object System.Drawing.Bitmap ($lw + 2 * $cw + 12), ($rows.Count * ($ch + 6) + 6)
$g = [System.Drawing.Graphics]::FromImage($sheet)
$g.InterpolationMode = 'HighQualityBicubic'; $g.TextRenderingHint = 'AntiAlias'
$g.Clear([System.Drawing.Color]::FromArgb(26, 25, 30))
$f1 = New-Object System.Drawing.Font('Segoe UI', 20, [System.Drawing.FontStyle]::Bold)
$f2 = New-Object System.Drawing.Font('Segoe UI', 11)
$white = [System.Drawing.Brushes]::White; $dim = New-Object System.Drawing.SolidBrush ([System.Drawing.Color]::FromArgb(180, 180, 170))
for ($i = 0; $i -lt $rows.Count; $i++) {
    $r = $rows[$i]; $y0 = 6 + $i * ($ch + 6)
    $g.DrawString(($r[0] -replace '_', ' '), $f1, $white, 10, $y0 + 10)
    $g.DrawString("X $($r[1])  Z $($r[2])`nleft: straight down from Y $($r[3])`nright: from Y $($r[3] + 150),`n300 south, down 35" + [char]176, $f2, $dim, 12, $y0 + 52)
    for ($k = 0; $k -lt 2; $k++) {
        $im = $r[4][$k]
        if ($im) { $g.DrawImage($im, $lw + $k * ($cw + 6), $y0, $cw, $ch); $im.Dispose() }
    }
}
$sheet.Save("$out\$($tag)_biomes.png", [System.Drawing.Imaging.ImageFormat]::Png)
$g.Dispose(); $sheet.Dispose()
Write-Host "sheet: $out\$($tag)_biomes.png"
