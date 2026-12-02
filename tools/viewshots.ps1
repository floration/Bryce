# The standard views of the start area after a world-generation change (fixed seed, a new world each run):
#   ground (eye level, flat), 100 up 20 deg, 250 flat, 500 down 20 deg, 1000 down 45 deg.
# Usage: powershell -ExecutionPolicy Bypass -File tools\viewshots.ps1 <tag>
# Writes docs\shots\views\<tag>_<view>.png (real PNGs; the game writes BMP data).
param([string]$tag = 'latest')
$ErrorActionPreference = 'Stop'
Set-Location (Split-Path $PSScriptRoot -Parent)
Add-Type -AssemblyName System.Drawing
$out = 'docs\shots\views'
New-Item -ItemType Directory -Force $out | Out-Null
$views = @(
    @{ n = 'ground'; a = '-pitch 0' },
    @{ n = 'y100';   a = '-y 100 -pitch 0.349' },
    @{ n = 'y250';   a = '-y 250 -pitch 0' },
    @{ n = 'y500';   a = '-y 500 -pitch -0.349' },
    @{ n = 'y1000';  a = '-y 1000 -pitch -0.785' }
)
foreach ($v in $views) {
    $raw = "$env:TEMP\bryce_$($v.n).bmp"
    if (Test-Path $raw) { Remove-Item $raw }
    $p = Start-Process -FilePath 'build\Bryce.exe' -ArgumentList "-shot $raw $($v.a) -tod 0.35 -frames 300000" -PassThru -Wait
    if (-not (Test-Path $raw)) {  # (retry once: a run can exit early on a slow start)
        $p = Start-Process -FilePath 'build\Bryce.exe' -ArgumentList "-shot $raw $($v.a) -tod 0.35 -frames 300000" -PassThru -Wait
    }
    if (Test-Path $raw) {
        $img = [System.Drawing.Image]::FromFile($raw)
        $img.Save("$out\$($tag)_$($v.n).png", [System.Drawing.Imaging.ImageFormat]::Png)
        $img.Dispose()
        Write-Host "$($v.n): ok"
    } else { Write-Host "$($v.n): FAILED (no image)" }
}
# terrain shares (mountain / hilly / flat / water) and biome shares around the spawn
& g++ -std=c++17 -O2 -Isrc tools\terrain_stats.cpp src\gen.cpp src\blocks.cpp -o build\terrain_stats.exe
if ($LASTEXITCODE -eq 0) { & build\terrain_stats.exe 1 | Tee-Object -FilePath "$out\$($tag)_stats.txt" }
