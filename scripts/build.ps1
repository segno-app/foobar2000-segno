<#
.SYNOPSIS
  Builds foo_segno.dll and its unit tests (x64) into out\<Configuration>. Needs Visual Studio 2022 or its Build Tools with the C++
  workload, and the SDKs of scripts\fetch-deps.ps1.
#>
param(
    [ValidateSet('Debug', 'Release')] [string]$Configuration = 'Release',
    [string]$DepsDir = (Join-Path (Split-Path -Parent $PSScriptRoot) 'out\deps')
)
$ErrorActionPreference = 'Stop'
$repo = Split-Path -Parent $PSScriptRoot
if (-not (Test-Path $DepsDir)) { throw "No SDKs in ${DepsDir}: run scripts\fetch-deps.ps1 first" }
$DepsDir = (Resolve-Path $DepsDir).ProviderPath
$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$msbuild = & $vswhere -latest -products * -requires Microsoft.Component.MSBuild -find 'MSBuild\**\Bin\MSBuild.exe' | Select-Object -First 1
if (-not $msbuild) { throw 'MSBuild not found: install the Visual Studio 2022 Build Tools with the C++ workload' }
foreach ($project in 'foo_segno', 'foo_segno_tests') {
    & $msbuild "$repo\foo_segno\$project.vcxproj" -nologo -m -nr:false -v:minimal "-p:Configuration=$Configuration" -p:Platform=x64 `
        "-p:DepsDir=$DepsDir" "-p:ForceImportBeforeCppTargets=$repo\build\deps.props"
    if ($LASTEXITCODE -ne 0) { throw "$project ($Configuration) did not build" }
}
