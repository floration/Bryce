# Pictures of every creature model, alone against the sky (the game's own renderer, textures on): one shot per roster
# species via -shotlist lines with a creature kind, then numbered contact sheets (16 a sheet, numbers only) for a
# blind identification check. Usage: powershell -ExecutionPolicy Bypass -File tools\modelshots.ps1
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
Set-Location $root
& g++ -std=c++17 -O2 -Isrc tools\species_list.cpp -o build\species_list.exe
& build\species_list.exe | Out-File -Encoding ascii build\species.tsv
New-Item -ItemType Directory -Force build\models | Out-Null
Remove-Item build\models\*.bmp -ErrorAction SilentlyContinue
$lines = Get-Content build\species.tsv | ForEach-Object { $i = [int]($_.Split("`t")[0]); "$root/build/models/{0:D3}.bmp -43177 850 420 0 -0.12 $i" -f $i }
Set-Content -Path build\models_all.txt -Value $lines -Encoding ascii
Start-Process -FilePath build\Bryce.exe -ArgumentList "-shotlist $root/build/models_all.txt -tod 0.4 -near -frames 3000" -Wait
Write-Host "$((Get-ChildItem build\models\*.bmp).Count) model pictures in build\models"
