# Renders many world-gen variations as one contact sheet (no game window, no GPU).
# Usage: powershell -ExecutionPolicy Bypass -File tools\genvary.ps1 [count=100] [seed=1] [amount=0.35] [base knobs file]
# Output: build\genvary\sheet.png (tile 0 = the base knobs, magenta dot = spawn, 7680 blocks across, north up),
# stats.csv, and var_NNN.txt for each tile: copy one over build\worldgen.ini while the game runs to walk it.
param([int]$count = 100, [int]$seed = 1, [double]$amount = 0.35, [string]$base = '')
$ErrorActionPreference = 'Stop'
Set-Location (Split-Path $PSScriptRoot -Parent)
$out = 'build\genvary'
New-Item -ItemType Directory -Force $out | Out-Null
& g++ -std=c++17 -O2 -Isrc tools\genvary.cpp src\gen.cpp src\blocks.cpp -o build\genvary.exe
if ($LASTEXITCODE -ne 0) { exit 1 }
$a = @($count, $seed, $amount.ToString([Globalization.CultureInfo]::InvariantCulture), $out)
if ($base) { $a += $base }
& build\genvary.exe @a
if ($LASTEXITCODE -ne 0) { exit 1 }
# PPM -> PNG
Add-Type -AssemblyName System.Drawing
$b = [IO.File]::ReadAllBytes("$out\sheet.ppm")
$pos = 0; $tok = 0
while ($tok -lt 4) { while ($b[$pos] -le 32) { $pos++ }; while ($b[$pos] -gt 32) { $pos++ }; $tok++ }
$hdr = [Text.Encoding]::ASCII.GetString($b, 0, $pos).Split(" `n", [StringSplitOptions]::RemoveEmptyEntries)
$pos++
$w = [int]$hdr[1]; $h = [int]$hdr[2]
$bmp = New-Object System.Drawing.Bitmap $w, $h, ([System.Drawing.Imaging.PixelFormat]::Format24bppRgb)
$d = $bmp.LockBits((New-Object System.Drawing.Rectangle 0, 0, $w, $h), 'WriteOnly', $bmp.PixelFormat)
$row = New-Object byte[] ($w * 3)
for ($j = 0; $j -lt $h; $j++) {
    $o = $pos + $j * $w * 3
    for ($i = 0; $i -lt $w * 3; $i += 3) { $row[$i] = $b[$o + $i + 2]; $row[$i + 1] = $b[$o + $i + 1]; $row[$i + 2] = $b[$o + $i] }
    [Runtime.InteropServices.Marshal]::Copy($row, 0, [IntPtr]($d.Scan0.ToInt64() + $j * $d.Stride), $w * 3)
}
$bmp.UnlockBits($d)
$bmp.Save("$out\sheet.png", [System.Drawing.Imaging.ImageFormat]::Png)
$bmp.Dispose()
Remove-Item "$out\sheet.ppm"
Write-Host "sheet: $out\sheet.png  (copy $out\var_NNN.txt to build\worldgen.ini to load one live)"
