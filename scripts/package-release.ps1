<#
.SYNOPSIS
    Builds the release zip: x3GPS.dll and x3gps.ini, to drag into larp's mods folder.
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
Copy-Item "$root\build\Release\x3GPS.dll", "$root\x3gps.ini" $stage
Copy-Item "$root\LICENSE" "$stage\x3GPS-LICENSE.txt"
if ((Get-Item "$stage\x3GPS.dll").Length -lt 10KB) { throw "x3GPS.dll is missing or empty" }

Compress-Archive -Path "$stage\*" -DestinationPath $zip -Force
Remove-Item $stage -Recurse -Force
Write-Host "wrote $zip"
