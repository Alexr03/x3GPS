<#
.SYNOPSIS
    Builds the release zip: x3GPS.dll, to drag into larp's mods folder, and the licence.
    Nothing else at the zip's top: AmericasLauncher installs a zip by itself only when every file
    there is a mod DLL or a licence or readme (the menu writes x3gps.ini when a setting changes).
#>
[CmdletBinding()]
param(
    [string]$Version = "dev",
    [switch]$SkipBuild
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$dist = Join-Path $root "dist"
$stage = Join-Path $dist "stage"
$zip = Join-Path $dist "x3GPS-$Version.zip"

if (-not $SkipBuild) {
    cmake -S $root -B "$root\build" -A x64
    if ($LASTEXITCODE -ne 0) { throw "cmake configure failed" }
    cmake --build "$root\build" --config Release
    if ($LASTEXITCODE -ne 0) { throw "cmake build failed" }
}

Remove-Item $stage, $zip -Recurse -Force -ErrorAction SilentlyContinue
New-Item -ItemType Directory -Path $stage -Force | Out-Null
Copy-Item "$root\build\Release\x3GPS.dll" $stage
# One file for both licences: GPS-Tools' search is in the DLL.
(Get-Content "$root\LICENSE" -Raw) + "`n---`n`nParts of x3GPS are GPS-Tools (https://github.com/Broekmans/GPS-Tools):`n`n" + (Get-Content "$root\vendor\gps-tools\LICENSE" -Raw) |
    Set-Content "$stage\LICENSE.txt" -Encoding utf8
if ((Get-Item "$stage\x3GPS.dll").Length -lt 10KB) { throw "x3GPS.dll is missing or empty" }

Compress-Archive -Path "$stage\*" -DestinationPath $zip -Force
Remove-Item $stage -Recurse -Force
Write-Host "wrote $zip"
