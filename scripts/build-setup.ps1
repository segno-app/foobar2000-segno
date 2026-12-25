<#
.SYNOPSIS
  Makes the files of a release in out\dist from out\foo_segno.fb2k-component: the setup program, the component for people who have
  foobar2000 with Columns UI already, the layout for it, and SHA256SUMS. Run scripts\build.ps1 first. Needs Inno Setup 6.5 or newer.
#>
$ErrorActionPreference = 'Stop'
$repo = Split-Path -Parent $PSScriptRoot
$out = "$repo\out"
if (-not (Test-Path "$out\foo_segno.fb2k-component")) { throw 'No package: run scripts\build.ps1 first' }
$version = [regex]::Match([IO.File]::ReadAllText("$repo\foo_segno\src\foobar2000\version.h"), 'segno_version "([\d.]+)"').Groups[1].Value
if (-not $version) { throw 'version.h names no version' }
$iscc = "$env:LOCALAPPDATA\Programs", ${env:ProgramFiles(x86)}, $env:ProgramFiles | ForEach-Object { "$_\Inno Setup 6\ISCC.exe" } |
    Where-Object { Test-Path $_ } | Select-Object -First 1
if (-not $iscc) { throw 'Inno Setup 6 not found: https://jrsoftware.org/isdl.php' }

foreach ($folder in 'package', 'dist') { if (Test-Path "$out\$folder") { Remove-Item -Recurse -Force "$out\$folder" } }
New-Item -ItemType Directory "$out\package", "$out\dist" | Out-Null
Add-Type -AssemblyName System.IO.Compression.FileSystem
$zip = [IO.Compression.ZipFile]::OpenRead("$out\foo_segno.fb2k-component")
try {
    foreach ($entry in $zip.Entries | Where-Object { $_.FullName -like 'x64/*' }) {
        [IO.Compression.ZipFileExtensions]::ExtractToFile($entry, "$out\package\$($entry.Name)")
    }
} finally { $zip.Dispose() }

& $iscc /Qp "/DAppVersion=$version" "/O$out\dist" "$repo\setup\foobar2000-segno.iss"
if ($LASTEXITCODE -ne 0) { throw 'The setup program did not build' }
Copy-Item "$out\foo_segno.fb2k-component" "$out\dist\foo_segno-$version-x64.fb2k-component"
Copy-Item "$repo\setup\segno.fcl" "$out\dist\segno-columns-ui-layout.fcl"
$sums = Get-ChildItem "$out\dist" | Sort-Object Name | ForEach-Object { "$((Get-FileHash $_.FullName).Hash.ToLower())  $($_.Name)`n" }
[IO.File]::WriteAllText("$out\dist\SHA256SUMS", -join $sums)
Get-ChildItem "$out\dist" | ForEach-Object { "$($_.Length)  $($_.Name)" }
