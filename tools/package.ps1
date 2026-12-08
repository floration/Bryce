# Make a release zip: a release build (build.bat -Release) of Bryce.exe with NOTICE and a short README, in
# release\Bryce-<version>.zip. The version is the one in src\bryce.rc (FileVersion), so there is one place to change it.
# The exe needs nothing next to it: the shaders are built in, and saves, settings and the log go to %APPDATA%\Bryce.
param([string]$Version = '')
$ErrorActionPreference = 'Stop'
Set-Location (Split-Path $PSScriptRoot)
if (-not $Version) {
    $m = Select-String -Path src\bryce.rc -Pattern 'VALUE "FileVersion", "([^"]+)"'
    $Version = $m.Matches[0].Groups[1].Value
}
& .\build.bat -Release
if ($LASTEXITCODE -ne 0) { exit 1 }
$stage = "release\Bryce-$Version"
Remove-Item -Recurse -Force $stage -ErrorAction SilentlyContinue
New-Item -ItemType Directory -Force $stage | Out-Null
Copy-Item build\Bryce.exe $stage
Copy-Item notice\NOTICE.txt "$stage\NOTICE.txt"
Copy-Item tools\release_readme.txt "$stage\README.txt"
(Get-Content "$stage\README.txt" -Raw).Replace('{VERSION}', $Version) | Set-Content "$stage\README.txt" -NoNewline
$zip = "release\Bryce-$Version.zip"
Remove-Item $zip -ErrorAction SilentlyContinue
Compress-Archive -Path "$stage\*" -DestinationPath $zip
Write-Host "Packaged $zip"
