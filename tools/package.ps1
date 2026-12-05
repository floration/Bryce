# Make a release zip (v113): build\Bryce.exe and build\shaders\*.spv in release\Bryce-<version>.zip.
# The game needs nothing else next to it; saves, settings and the log go next to the exe, or under %APPDATA%\Bryce
# when the game is put somewhere that can't be written to (Program Files).
param([string]$Version = '0.113')
$ErrorActionPreference = 'Stop'
Set-Location (Split-Path $PSScriptRoot)
& .\build.bat -Release  # (no headless self-test in a release)
if ($LASTEXITCODE -ne 0) { exit 1 }
$stage = "release\Bryce-$Version"
Remove-Item -Recurse -Force $stage -ErrorAction SilentlyContinue
New-Item -ItemType Directory -Force "$stage\shaders" | Out-Null
Copy-Item build\Bryce.exe $stage
Copy-Item build\shaders\*.spv "$stage\shaders"
Copy-Item notice\NOTICE.txt "$stage\NOTICE.txt"
Set-Content "$stage\README.txt" "Bryce $Version`r`n`r`nRun Bryce.exe. It needs a graphics card with Vulkan 1.1 support (any NVIDIA, AMD or Intel card from the last ten years with a current driver).`r`nSaves are kept in the saves folder next to Bryce.exe (or in %APPDATA%\Bryce if this folder is read-only).`r`n"
$zip = "release\Bryce-$Version.zip"
Remove-Item $zip -ErrorAction SilentlyContinue
Compress-Archive -Path "$stage\*" -DestinationPath $zip
Write-Host "Packaged $zip"
