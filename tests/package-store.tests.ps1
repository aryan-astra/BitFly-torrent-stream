#requires -Version 7.2
[CmdletBinding()]
param(
    [Parameter(Mandatory)][ValidateSet('x64', 'arm64')][string]$Architecture,
    [Parameter(Mandatory)][string]$StagePath,
    [string]$MakeAppxPath
)

$ErrorActionPreference = 'Stop'
$repo = Split-Path $PSScriptRoot -Parent
$pack = Join-Path $repo 'scripts/package-store.ps1'
$stage = (Get-Item -LiteralPath $StagePath).FullName
$testRoot = Join-Path $repo '.tools'
$work = (New-Item -ItemType Directory -Path (Join-Path $testRoot "store smoke $([guid]::NewGuid())")).FullName
$params = @{
    Architecture = $Architecture
    StagePath = $stage
    OutputDir = Join-Path $work 'output'
    IdentityName = 'Local.BitFly.SmokeTest'
    Publisher = 'CN=BitFly Local Test'
    PublisherDisplayName = 'Local & Test'
    DisplayName = 'BitFly "Local" & Test'
    MakeAppxPath = $MakeAppxPath
}

function Assert-Rejected([hashtable]$Overrides, [string]$Reason) {
    $invalid = $params.Clone()
    foreach ($key in $Overrides.Keys) { $invalid[$key] = $Overrides[$key] }
    try { & $pack @invalid } catch {
        if ($_.Exception.Message -notmatch $Reason) { throw }
        return
    }
    throw "Expected rejection matching $Reason."
}

function Read-ManifestXml([string]$Entry) {
    $reader = [IO.StreamReader]::new($archive.GetEntry($Entry).Open())
    try { return [xml]$reader.ReadToEnd() } finally { $reader.Dispose() }
}

try {
    Assert-Rejected @{ IdentityName = 'invalid name' } 'IdentityName'
    Assert-Rejected @{ Publisher = 'invalid' } 'Publisher'
    Assert-Rejected @{ StagePath = "$stage\"; OutputDir = Join-Path $stage 'dist' } 'outside the staging directory'
    $invalidStage = (New-Item -ItemType Directory -Path (Join-Path $work 'bad-stage')).FullName
    Assert-Rejected @{ StagePath = $invalidStage } 'Missing or stale Store marker'
    'changed' | Set-Content -LiteralPath (Join-Path $invalidStage 'BitFly.exe')
    'stale' | Set-Content -LiteralPath (Join-Path $invalidStage '.bitfly-store')
    Assert-Rejected @{ StagePath = $invalidStage } 'Missing or stale Store marker'
    $otherArch = if ($Architecture -eq 'x64') { 'arm64' } else { 'x64' }
    Assert-Rejected @{ Architecture = $otherArch } 'Wrong PE architecture'

    & $pack @params
    $version = [Diagnostics.FileVersionInfo]::GetVersionInfo((Join-Path $stage 'BitFly.exe')).ProductVersion + '.0'
    $filename = "BitFly-$version-windows-$Architecture.msix"
    $package = Join-Path $params.OutputDir $filename
    $hash = (Get-FileHash -LiteralPath $package -Algorithm SHA256).Hash
    if ((Get-Content -LiteralPath "$package.sha256") -ne "$hash  $filename") { throw 'Invalid MSIX checksum.' }
    $archive = [IO.Compression.ZipFile]::OpenRead($package)
    try {
        $app = (Read-ManifestXml 'AppxManifest.xml').Package
        $entry = $app.Applications.Application
        $minimum = if ($Architecture -eq 'x64') { '10.0.17763.0' } else { '10.0.22000.0' }
        if ($app.Identity.Name -cne $params.IdentityName -or $app.Identity.Publisher -cne $params.Publisher -or
            $app.Identity.ProcessorArchitecture -ne $Architecture -or $app.Identity.Version -ne $version -or
            $app.Properties.PublisherDisplayName -cne $params.PublisherDisplayName -or
            $app.Properties.DisplayName -cne $params.DisplayName -or $entry.VisualElements.DisplayName -cne $params.DisplayName -or
            $entry.EntryPoint -ne 'Windows.FullTrustApplication' -or $entry.Executable -ne 'BitFly.exe' -or
            $app.Dependencies.TargetDeviceFamily.Name -ne 'Windows.Desktop' -or
            $app.Dependencies.TargetDeviceFamily.MinVersion -ne $minimum -or
            $app.Capabilities.ChildNodes.Count -ne 1 -or $app.Capabilities.Capability.Name -ne 'runFullTrust') {
            throw 'Incorrect Store identity, capabilities, or desktop entry point.'
        }
        if ((Read-ManifestXml 'AppxBlockMap.xml').BlockMap.HashMethod -notmatch '#sha256$') {
            throw 'The Store block map must use SHA-256.'
        }
        foreach ($size in 44, 50, 150) {
            $logo = if ($size -eq 50) { $app.Properties.Logo } else { $entry.VisualElements."Square$($size)x$($size)Logo" }
            $stream = $archive.GetEntry($logo.Replace('\', '/')).Open()
            try {
                $png = [Drawing.Image]::FromStream($stream)
                try {
                    if ($png.Width -ne $size -or $png.Height -ne $size -or $png.RawFormat.Guid -ne [Drawing.Imaging.ImageFormat]::Png.Guid) {
                        throw "Invalid Store logo: $logo"
                    }
                } finally { $png.Dispose() }
            } finally { $stream.Dispose() }
        }
        $files = @(Get-ChildItem -LiteralPath $stage -Recurse -File -Force | Where-Object Name -NE '.bitfly-store')
        # Only the three logos, manifest, block map and OPC content types are added.
        if ($archive.Entries.Count -ne ($files.Count + 6) -or !$archive.GetEntry('[Content_Types].xml')) {
            throw 'Unexpected MSIX payload.'
        }
        # MakeAppx percent-encodes names such as Qt's @2x artwork inside the ZIP.
        $entries = @{}
        foreach ($item in $archive.Entries) { $entries[[uri]::UnescapeDataString($item.FullName)] = $item }
        foreach ($file in $files) {
            $relative = [IO.Path]::GetRelativePath($stage, $file.FullName).Replace('\', '/')
            if (!$entries.ContainsKey($relative)) { throw "Missing MSIX payload: $relative" }
            $stream = $entries[$relative].Open()
            try {
                if ((Get-FileHash -InputStream $stream).Hash -ne (Get-FileHash -LiteralPath $file.FullName).Hash) {
                    throw "MSIX content mismatch: $relative"
                }
            } finally { $stream.Dispose() }
        }
        Write-Host "Verified Store metadata, logos, checksum and all $($files.Count) staged files for $Architecture."
    } finally { $archive.Dispose() }
} finally {
    if ([IO.Path]::GetDirectoryName($work) -eq $testRoot) {
        Remove-Item -LiteralPath $work -Recurse -Force
    }
}
