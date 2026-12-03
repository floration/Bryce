# Close-up shots of mobs in the game: for each spot, run the game with mobs on (-mobs), let them spawn and wander,
# then frame the nth nearest ground creature (-mobcam N) and save a picture. Prints what each picture shows.
# Usage: powershell -ExecutionPolicy Bypass -File tools\mobshots.ps1 <tag> "x z nth" ["x z nth" ...]
param([string]$tag = 'mobs', [Parameter(ValueFromRemainingArguments = $true)][string[]]$spots)
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
Set-Location $root
Add-Type -AssemblyName System.Drawing
$i = 0
foreach ($s in $spots) {
    $p = $s.Split(' ', [StringSplitOptions]::RemoveEmptyEntries)
    $raw = Join-Path $root "build\$($tag)_$i.bmp"
    if (Test-Path $raw) { Remove-Item $raw }
    Start-Process -FilePath 'build\Bryce.exe' -ArgumentList "-shot $raw -at $($p[0]) $($p[1]) -up 22 -pitch -0.45 -tod 0.4 -near -mobs -mobcam $($p[2]) -frames 200000" -Wait
    $what = (Get-Content build\bryce_log.txt | Select-String 'mobcam:' | Select-Object -Last 1).Line
    if (Test-Path $raw) {
        $png = Join-Path $root "docs\shots\views\$($tag)_$i.png"
        $b = [System.Drawing.Image]::FromFile($raw); $b.Save($png, [System.Drawing.Imaging.ImageFormat]::Png); $b.Dispose()
        Write-Host "$png  $what"
    }
    $i++
}
