<#
.SYNOPSIS
  All checks of the component: colours are made in one place only, Release and Debug build without warnings, and the unit tests pass
  in both. Ends with "all checks passed", or with an error.
#>
param([string]$DepsDir = (Join-Path (Split-Path -Parent $PSScriptRoot) 'out\deps'))
$ErrorActionPreference = 'Stop'
$repo = Split-Path -Parent $PSScriptRoot

$colour = 'ColorF\b|D2D1_COLOR_F\b|\bRGB\s*\(|\bfrom_rgb\b|GetSysColor|\b0x([0-9A-Fa-f]{6}|[0-9A-Fa-f]{8})\b'
$found = Get-ChildItem "$repo\foo_segno\src" -Recurse -Include *.h, *.cpp | Where-Object { $_.FullName -notlike '*\look\*colours.*' } |
    Select-String -Pattern $colour | Where-Object { $_.Line -notmatch 'constexpr GUID' }
if ($found) { $found | ForEach-Object { "$($_.Path):$($_.LineNumber): $($_.Line.Trim())" }; throw 'Only look\colours.cpp and look\cover_colours.cpp may make a colour' }

foreach ($configuration in 'Release', 'Debug') {
    & "$PSScriptRoot\build.ps1" -Configuration $configuration -DepsDir $DepsDir
    & "$repo\out\$configuration\foo_segno_tests.exe"
    if ($LASTEXITCODE -ne 0) { throw "Unit tests failed ($configuration)" }
}
'all checks passed'
