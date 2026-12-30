<#
.SYNOPSIS
  Packs out\Release into out\foo_segno.fb2k-component: the component, the bridge, and the licence texts of everything in the two.
  scripts\build.ps1 calls it.
#>
param([Parameter(Mandatory)] [string]$DepsDir)
$ErrorActionPreference = 'Stop'
$repo = Split-Path -Parent $PSScriptRoot
$sdk = "$DepsDir\SDK-2026-12-03"
$line = '=' * 100

function Read-Texts($title, $files) { "$line`r`n$title`r`n$line`r`n"; foreach ($f in $files) { [IO.File]::ReadAllText($f); '' } }

$texts = @(
    Read-Texts 'foobar2000 SDK' "$sdk\sdk-license.txt"
    Read-Texts 'pfc' "$sdk\pfc\pfc-license.txt"
    Read-Texts 'Columns UI SDK' "$sdk\columns_ui-sdk\LICENCE"
    Read-Texts 'JSON for Modern C++' "$DepsDir\json-3.12.0\LICENSE.MIT"
)

# The crates that are in the bridge, without those that only run while it is built.
Push-Location "$repo\bridge" # its toolchain
try {
    $target = 'x86_64-pc-windows-msvc'
    $used = cargo tree --locked -e 'normal,no-proc-macro' --target $target --prefix none --format '{p}' |
        ForEach-Object { ($_ -split ' ')[0..1] -join ' ' } | Sort-Object -Unique
    if ($LASTEXITCODE -ne 0) { throw 'cargo tree failed' }
    $all = (cargo metadata --locked --format-version 1 --filter-platform $target | ConvertFrom-Json).packages
    $rust = "$(rustc --print sysroot)\share\doc\rust\COPYRIGHT-library.html"
} finally { Pop-Location }
$wanted = '^(LICEN[CS]E|COPYING|COPYRIGHT|NOTICE|UNLICENSE)'
foreach ($crate in $used) {
    $package = $all | Where-Object { "$($_.name) v$($_.version)" -eq $crate } | Select-Object -First 1
    if ($package.name -eq 'segno-bridge') { continue } # ours
    $folder = Split-Path -Parent $package.manifest_path
    $files = @(Get-ChildItem $folder -File -Recurse | Where-Object Name -match $wanted) # also those of code that a crate brings along
    if (-not $files -and (-not $package.source -or $package.source -like 'git+*')) { # a crate of a workspace: they are beside it
        $files = @(Get-ChildItem (Split-Path -Parent $folder) -File | Where-Object Name -match $wanted)
    }
    if (-not $files) { throw "$crate ($($package.license)) has no licence text" }
    $texts += Read-Texts "$crate ($($package.license))" $files.FullName
}

$licences = "$repo\out\Release\licences.txt"
[IO.File]::WriteAllText($licences, ($texts -join "`r`n"))
Add-Type -AssemblyName System.IO.Compression, System.IO.Compression.FileSystem
$package = "$repo\out\foo_segno.fb2k-component"
if (Test-Path $package) { Remove-Item $package }
$zip = [IO.Compression.ZipFile]::Open($package, 'Create')
try {
    # foobar2000 takes the files for 64 bits from the folder x64.
    $ours = "$repo\out\Release\foo_segno.dll", "$repo\out\Release\segno_bridge.dll", "$repo\LICENSE", "$repo\NOTICE"
    foreach ($file in $ours + $licences + $rust) {
        $name = switch (Split-Path -Leaf $file) { 'COPYRIGHT-library.html' { 'licences-rust-library.html' } default { $_ } }
        [void][IO.Compression.ZipFileExtensions]::CreateEntryFromFile($zip, $file, "x64/$name")
    }
} finally { $zip.Dispose() }
"$package"
