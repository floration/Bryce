# Two shots of each biome type (seed 1): straight down from a given height, and angled (150 higher, 300 south,
# looking north and down 35 degrees), combined into one labelled sheet docs\shots\views\<tag>_biomes.png.
# Spots come from tools\biome_spots.cpp (or are passed in spots.txt lines: name x z y).
# Usage: powershell -ExecutionPolicy Bypass -File tools\biomeshots.ps1 <tag> [spots file]
param([string]$tag = 'latest', [string]$spots = '', [switch]$reuse)  # -reuse: make the sheet from shots already taken
$ErrorActionPreference = 'Stop'
Set-Location (Split-Path $PSScriptRoot -Parent)
Add-Type -AssemblyName System.Drawing
$out = Join-Path (Get-Location) 'docs/shots/views'  # (full path: .NET saves relative to the process folder)
if (-not $spots) {
    & g++ -std=c++17 -O2 -Isrc tools\biome_spots.cpp src\gen.cpp src\blocks.cpp -o build\biome_spots.exe
    $list = & build\biome_spots.exe 1 | Where-Object { $_ -notmatch 'none' } | ForEach-Object {
        $p = $_.Split(' '); "$($p[1]) $($p[2]) $($p[3]) $([int]$p[4] + 50)" }
} else { $list = Get-Content $spots | Where-Object { $_.Trim() } }
# All 30 shots in one run of the game (-shotlist): the camera moves from spot to spot in the same world
$specs = @(); $spotRows = @()
foreach ($line in $list) {
    $p = $line.Split(' ', [StringSplitOptions]::RemoveEmptyEntries)
    $name = $p[0]; $x = [int]$p[1]; $z = [int]$p[2]; $y = [int]$p[3]
    $raws = @()
    foreach ($s in @(@('down', $x, $z, $y, -1.5707), @('angle', $x, ($z + 300), ($y + 150), -0.6109))) {
        $raw = "$env:TEMP\bryce_biome_$($name)_$($s[0]).bmp"  # (one file each: the loaded image keeps it locked)
        if (-not $reuse -and (Test-Path $raw)) { Remove-Item $raw }
        $specs += "$raw $($s[1]) $($s[2]) $($s[3]) 0 $($s[4])"
        $raws += $raw
    }
    $spotRows += , @($name, $x, $z, $y, $raws)
}
$listFile = "$env:TEMP\bryce_biome_shots.txt"
Set-Content -Path $listFile -Value $specs -Encoding ascii
$t0 = [Diagnostics.Stopwatch]::StartNew()
if (-not $reuse) { Start-Process -FilePath 'build\Bryce.exe' -ArgumentList "-shotlist $listFile -tod 0.35 -near -frames 200000" -Wait }
Write-Host ("{0} shots in {1:N0} s" -f $specs.Count, $t0.Elapsed.TotalSeconds)
$rows = @()
foreach ($r in $spotRows) {
    $imgs = @()
    foreach ($raw in $r[4]) { if (Test-Path $raw) { $imgs += [System.Drawing.Image]::FromFile($raw) } else { $imgs += $null } }
    $rows += , @($r[0], $r[1], $r[2], $r[3], $imgs)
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
