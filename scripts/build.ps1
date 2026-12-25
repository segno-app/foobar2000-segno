<#
.SYNOPSIS
  Builds the bridge, foo_segno.dll and its unit tests (x64) into out\<Configuration>, and from a Release build the package
  out\foo_segno.fb2k-component. Needs Visual Studio 2022 or its Build Tools with the C++ workload, rustup, and the SDKs of
  scripts\fetch-deps.ps1.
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
if (-not (Get-Command cargo -ErrorAction SilentlyContinue)) { throw 'cargo not found: install rustup (https://rustup.rs)' }
# Without these two the builder's folders, and with them a user name, stand in the DLL: for rustc, and for the C compiler of a crate.
$cargo = if ($env:CARGO_HOME) { $env:CARGO_HOME } else { "$env:USERPROFILE\.cargo" }
$before = $env:CARGO_ENCODED_RUSTFLAGS, $env:CL
$env:CARGO_ENCODED_RUSTFLAGS = "--remap-path-prefix=$cargo=cargo$([char]0x1f)--remap-path-prefix=$repo=."
$folder = (New-Item -ItemType Directory -Force $cargo).FullName
$short = (New-Object -ComObject Scripting.FileSystemObject).GetFolder($folder).ShortPath # it uses both
$env:CL = "/d1trimfile:`"$cargo`" /d1trimfile:`"$short`" $env:CL"
Push-Location "$repo\bridge" # its toolchain
try { cargo build --release --locked } finally { Pop-Location; $env:CARGO_ENCODED_RUSTFLAGS, $env:CL = $before }
if ($LASTEXITCODE -ne 0) { throw 'The bridge did not build' }
foreach ($project in 'foo_segno', 'foo_segno_tests') {
    & $msbuild "$repo\foo_segno\$project.vcxproj" -nologo -m -nr:false -v:minimal "-p:Configuration=$Configuration" -p:Platform=x64 `
        "-p:DepsDir=$DepsDir" "-p:ForceImportBeforeCppTargets=$repo\build\deps.props"
    if ($LASTEXITCODE -ne 0) { throw "$project ($Configuration) did not build" }
}
Copy-Item "$repo\bridge\target\release\segno_bridge.dll" "$repo\out\$Configuration"
if ($Configuration -eq 'Release') { & "$PSScriptRoot\package.ps1" -DepsDir $DepsDir }
