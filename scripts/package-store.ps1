#requires -Version 7.2
[CmdletBinding()]
param(
    [Parameter(Mandatory)][ValidateSet('x64', 'arm64')][string]$Architecture,
    [Parameter(Mandatory)][string]$StagePath,
    [Parameter(Mandatory)][string]$OutputDir,
    [Parameter(Mandatory)][ValidatePattern('\A[A-Za-z0-9.-]{3,50}\z')][string]$IdentityName,
    [Parameter(Mandatory)][ValidatePattern('\ACN=\S')][string]$Publisher,
    [Parameter(Mandatory)][ValidatePattern('\S')][string]$PublisherDisplayName,
    [ValidatePattern('\S')][string]$DisplayName = 'BitFly',
    [string]$MakeAppxPath
)

$ErrorActionPreference = 'Stop'
$repo = Split-Path $PSScriptRoot -Parent
$stage = [IO.Path]::TrimEndingDirectorySeparator((Get-Item -LiteralPath $StagePath).FullName)
$output = [IO.Path]::TrimEndingDirectorySeparator([IO.Path]::GetFullPath($OutputDir, $PWD.Path))
$Architecture = $Architecture.ToLowerInvariant()
if ($output -eq $stage -or $output.StartsWith("$stage\", [StringComparison]::OrdinalIgnoreCase)) {
    throw 'Keep Store output outside the staging directory.'
}

function Find-MakeAppx {
    if ($MakeAppxPath) { return (Get-Item -LiteralPath $MakeAppxPath).FullName }
    $bin = Join-Path ([Environment]::GetFolderPath('ProgramFilesX86')) 'Windows Kits\10\bin'
    $versions = Get-ChildItem -LiteralPath $bin -Directory -ErrorAction SilentlyContinue |
        Where-Object Name -Match '^10\.0\.\d+\.\d+$' | Sort-Object { [version]$_.Name } -Descending
    $hostArch = [Runtime.InteropServices.RuntimeInformation]::OSArchitecture.ToString().ToLowerInvariant()
    foreach ($version in $versions) {
        foreach ($arch in ($hostArch, 'x64' | Select-Object -Unique)) {
            $tool = Join-Path $version.FullName "$arch\makeappx.exe"
            if (Test-Path -LiteralPath $tool -PathType Leaf) { return $tool }
        }
    }
    throw 'Windows SDK MakeAppx.exe not found. Supply -MakeAppxPath.'
}

function Write-StoreLogo([Drawing.Image]$Mark, [int]$Size, [string]$Path) {
    $bitmap = [Drawing.Bitmap]::new($Size, $Size)
    try {
        $graphics = [Drawing.Graphics]::FromImage($bitmap)
        try {
            $graphics.InterpolationMode = [Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
            $graphics.DrawImage($Mark, 0, 0, $Size, $Size)
        } finally { $graphics.Dispose() }
        $bitmap.Save($Path, [Drawing.Imaging.ImageFormat]::Png)
    } finally { $bitmap.Dispose() }
}

# Catch a stale stage or an accidental mix of direct and Store builds.
$exe = Join-Path $stage 'BitFly.exe'
$marker = Join-Path $stage '.bitfly-store'
if (!(Test-Path -LiteralPath $marker -PathType Leaf) -or !(Test-Path -LiteralPath $exe -PathType Leaf) -or
    [IO.File]::ReadAllText($marker).Trim() -ne (Get-FileHash -LiteralPath $exe -Algorithm SHA256).Hash) {
    throw 'Missing or stale Store marker. Install a clean -DBITFLY_STORE=ON build and redeploy its dependencies.'
}
$cmake = Get-Content -LiteralPath (Join-Path $repo 'CMakeLists.txt') -Raw
if ($cmake -notmatch 'project\(BitFly VERSION (\d+\.\d+\.\d+)') { throw 'Missing BitFly version.' }
$version = [version]"$($Matches[1]).0"
if (!$version.Major -or $version.Major -gt 65535 -or $version.Minor -gt 65535 -or $version.Build -gt 65535) {
    throw "Invalid Microsoft Store version $version."
}
$info = [Diagnostics.FileVersionInfo]::GetVersionInfo($exe)
if ($info.IsDebug -or $info.ProductVersion -ne $version.ToString(3)) {
    throw "BitFly.exe must be a release build matching project version $($version.ToString(3))."
}
foreach ($required in 'LICENSE', 'THIRD_PARTY_NOTICES.md', 'licenses\Qt\README.txt', 'licenses\Qt\sbom.zip', 'licenses\Qt-LGPL-3.0.txt',
                       'licenses\Qt-GPL-3.0.txt', 'licenses\libtorrent-LICENSE.txt', 'licenses\Boost-LICENSE.txt',
                       'licenses\OpenSSL-LICENSE.txt', 'Qt6Core.dll', 'Qt6Quick.dll', 'platforms\qwindows.dll', 'sqldrivers\qsqlite.dll',
                       'qml\QtQuick\Controls\qmldir') {
    if (!(Test-Path -LiteralPath (Join-Path $stage $required) -PathType Leaf)) {
        throw "Missing $required. Run scripts/package.ps1 -StageOnly first."
    }
}

# An explicit map leaves the original Qt deployment untouched and excludes the build marker.
$machine = if ($Architecture -eq 'x64') { 'Amd64' } else { 'Arm64' }
$mapping = [Collections.Generic.List[string]]::new()
$mapping.Add('[Files]')
foreach ($file in Get-ChildItem -LiteralPath $stage -Recurse -Force) {
    if ($file.Attributes -band [IO.FileAttributes]::ReparsePoint) { throw "Linked path in stage: $file" }
    if ($file.PSIsContainer -or $file.FullName -eq $marker) { continue }
    $name = [IO.Path]::GetRelativePath($stage, $file.FullName)
    if ($name -eq 'BitFly.exe' -or $file.Extension -eq '.dll') {
        if ($file.Name -match 'velopack') { throw "Updater in Store stage: $name" }
        $reader = [Reflection.PortableExecutable.PEReader]::new($file.OpenRead())
        try {
            if ($reader.PEHeaders.CoffHeader.Machine.ToString() -ne $machine) {
                throw "Wrong PE architecture in $name. Expected $Architecture."
            }
        } finally { $reader.Dispose() }
    } elseif ($name -notin 'LICENSE', 'THIRD_PARTY_NOTICES.md', 'README.md', 'licenses\Qt\sbom.zip' -and
              $name -notmatch '^licenses\\.+\.(txt|spdx|json)$' -and
              $name -notmatch '^qml\\.+(\\qmldir|\.(qml|qmltypes|png|svg|js))$' -and
              $name -notmatch '^Microsoft\.VC\d+\.CRT\.manifest$') {
        throw "Unexpected file in Store stage: $name"
    }
    $mapping.Add(('"{0}" "{1}"' -f $file.FullName, $name))
}

$makeAppx = Find-MakeAppx
$filename = "BitFly-$version-windows-$Architecture.msix"
$package = Join-Path $output $filename
if ((Test-Path -LiteralPath $package) -or (Test-Path -LiteralPath "$package.sha256")) {
    throw "Package or checksum already exists. Use a fresh output directory: $package"
}
$work = (New-Item -ItemType Directory -Path (Join-Path $output ([guid]::NewGuid().ToString('N')))).FullName
try {
    [xml]$manifest = Get-Content -LiteralPath (Join-Path $repo 'packaging/store/AppxManifest.xml.in') -Raw
    $app = $manifest.Package
    $app.Identity.Name = $IdentityName
    $app.Identity.Publisher = $Publisher
    $app.Identity.Version = $version.ToString()
    $app.Identity.ProcessorArchitecture = $Architecture
    $app.Properties.DisplayName = $DisplayName
    $app.Properties.PublisherDisplayName = $PublisherDisplayName
    $app.Applications.Application.VisualElements.DisplayName = $DisplayName
    $app.Dependencies.TargetDeviceFamily.MinVersion = if ($Architecture -eq 'x64') { '10.0.17763.0' } else { '10.0.22000.0' }
    $manifest.Save((Join-Path $work 'AppxManifest.xml'))
    $mapping.Add(('"{0}\AppxManifest.xml" "AppxManifest.xml"' -f $work))

    Add-Type -AssemblyName System.Drawing
    $mark = [Drawing.Image]::FromFile((Join-Path $repo 'qml/assets/bitfly-mark.png'))
    try {
        $logos = [ordered]@{ StoreLogo = 50; Square44x44Logo = 44; Square150x150Logo = 150 }
        foreach ($logo in $logos.Keys) {
            $path = Join-Path $work "$logo.png"
            Write-StoreLogo $mark $logos[$logo] $path
            $mapping.Add(('"{0}" "Assets\{1}.png"' -f $path, $logo))
        }
    } finally { $mark.Dispose() }

    $map = Join-Path $work 'files.txt'
    $mapping | Set-Content -LiteralPath $map -Encoding utf8BOM
    $tempPackage = Join-Path $work $filename
    $log = & $makeAppx pack /f $map /p $tempPackage /h SHA256 /no 2>&1
    if ($LASTEXITCODE -ne 0) { throw "MakeAppx failed ($LASTEXITCODE). $($log | Select-Object -Last 16 | Out-String)" }
    $hash = (Get-FileHash -LiteralPath $tempPackage -Algorithm SHA256).Hash
    "$hash  $filename" | Set-Content -LiteralPath "$tempPackage.sha256" -Encoding ascii
    Move-Item -LiteralPath $tempPackage, "$tempPackage.sha256" -Destination $output
    Write-Host "Created unsigned Microsoft Store package $package"
} finally {
    if ([IO.Path]::GetDirectoryName($work) -eq $output) {
        Remove-Item -LiteralPath $work -Recurse -Force
    }
}
