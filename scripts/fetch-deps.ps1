<#
.SYNOPSIS
  Downloads and unpacks the SDKs that the build uses, at fixed versions and after checking their SHA-256. What is there already
  stays. The versions belong together with build\deps.props.
#>
param([string]$DepsDir = (Join-Path (Split-Path -Parent $PSScriptRoot) 'out\deps'))
$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue' # with it Windows PowerShell downloads many times slower
[Net.ServicePointManager]::SecurityProtocol = 'Tls12'

$deps = @(
    # The only way to write a component. Its licence allows use and shipping with a component.
    @{ Into = 'SDK-2026-12-03'; Url = 'https://www.foobar2000.org/downloads/SDK-2026-12-03.7z'
       Sha256 = '76C028CA824EF3FFD8F1339EA98C9CCEEBFCE7F47AA5416AE0CDEE7277E26150' }
    # Columns UI's panels (0BSD). It includes the foobar2000 SDK from the folder above its own.
    @{ Into = 'SDK-2026-12-03\columns_ui-sdk'; Url = 'https://github.com/reupen/columns_ui-sdk/releases/download/v8.1.0/columns_ui-sdk-8.1.0.7z'
       Sha256 = '4544057DF51C8A208CF645F00CD76F1A4CD8DF5907B56CE48D98B4AECC062A55' }
)

New-Item -ItemType Directory -Force $DepsDir | Out-Null
$DepsDir = (Resolve-Path $DepsDir).ProviderPath
foreach ($d in $deps) {
    $target = Join-Path $DepsDir $d.Into
    if (Test-Path $target) { "$($d.Into): there already"; continue }
    $archive = Join-Path $DepsDir (Split-Path -Leaf $d.Url)
    Invoke-WebRequest -UseBasicParsing $d.Url -OutFile $archive
    $hash = (Get-FileHash $archive -Algorithm SHA256).Hash
    if ($hash -ne $d.Sha256) { Remove-Item $archive; throw "$($d.Url): its SHA-256 is $hash, not $($d.Sha256)" }
    # Into a folder beside it first, so that a half unpacked one is never taken for the whole.
    $part = Join-Path $DepsDir 'unpacking'
    if (Test-Path $part) { Remove-Item -Recurse -Force $part }
    New-Item -ItemType Directory $part | Out-Null
    & "$env:SystemRoot\System32\tar.exe" -xf $archive -C $part # Windows' own, which reads .7z
    if ($LASTEXITCODE -ne 0) { throw "tar could not unpack $archive" }
    Move-Item $part $target
    Remove-Item $archive
    "$($d.Into): unpacked"
}
