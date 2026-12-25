#requires -Version 7.4
[CmdletBinding()]
param(
    [Parameter(Mandatory)][ValidateSet('x64', 'arm64')][string]$Architecture,
    [Parameter(Mandatory)][string]$StagePath,
    [Parameter(Mandatory)][string]$OutputDir,
    [Parameter(Mandatory)][ValidatePattern('^\d+\.\d+\.\d+(-[0-9A-Za-z.-]+)?$')][string]$Version,
    [string]$VpkArchive,
    [string]$PreviousReleaseDir
)

$ErrorActionPreference = 'Stop'
. "$PSScriptRoot/verify-velopack.ps1"
$stage = (Resolve-Path -LiteralPath $StagePath).Path
$exe = Get-Item -LiteralPath (Join-Path $stage 'BitFly.exe')
if ($exe.VersionInfo.ProductVersion -ne $Version.Split('-')[0] -or
    !(Test-Path -LiteralPath (Join-Path $stage 'velopack_libc.dll') -PathType Leaf) -or
    (Test-Path -LiteralPath (Join-Path $stage '.bitfly-store'))) {
    throw 'Expected a matching direct Windows build installed with BITFLY_VELOPACK=ON.'
}
$channel = "win-$Architecture"
$output = [IO.Directory]::CreateDirectory([IO.Path]::GetFullPath($OutputDir, $PWD.Path)).FullName
$work = [IO.Directory]::CreateTempSubdirectory('bitfly-vpk-').FullName
try {
    # Never execute a global tool or reuse a writable extraction. Pin the official release asset.
    $toolVersion = '1.2.161'
    $toolHash = '2b56ce117f803fc70c103cb423bd040e395e40370f6ff6e10818e9ff9c26a323'
    if (!$VpkArchive) {
        $VpkArchive = Join-Path $work "vpk.$toolVersion.nupkg"
        Invoke-WebRequest -Uri "https://github.com/velopack/velopack/releases/download/$toolVersion/vpk.$toolVersion.nupkg" -OutFile $VpkArchive
    }
    $tool = (Resolve-Path -LiteralPath $VpkArchive).Path
    if ((Get-FileHash -LiteralPath $tool).Hash -ne $toolHash) { throw "Unexpected vpk $toolVersion SHA-256." }
    [IO.Compression.ZipFile]::ExtractToDirectory($tool, (Join-Path $work 'cli'))
    $cli = Join-Path $work 'cli/tools/net8.0/any/vpk.dll'
    $packages = [IO.Directory]::CreateDirectory((Join-Path $work 'packages')).FullName
    $feedName = "releases.$channel.json"
    if ($PreviousReleaseDir) {
        $prior = Get-Content -LiteralPath (Join-Path $PreviousReleaseDir $feedName) -Raw | ConvertFrom-Json
        $previous = ($prior.Assets | Where-Object Type -CEQ Full).Version
        if ($previous -notmatch '^\d+\.\d+\.\d+$' -or $Version.Contains('-') -or [version]$previous -ge [version]$Version) {
            throw 'Delta generation needs an older stable release and a new stable version.'
        }
        Assert-VelopackFeed -Directory $PreviousReleaseDir -Version $previous -Architecture $Architecture -Previous
        $baseName = "BitFly.Desktop-$previous-$channel-full.nupkg"
        $basePackage = Join-Path $packages $baseName
        Copy-Item -LiteralPath (Join-Path $PreviousReleaseDir $baseName) -Destination $basePackage
    }

    # vpk's managed entry-point check cannot inspect the native C++ startup hook.
    $vpk = @('exec', '--roll-forward', 'Major', $cli, '--skip-updates', '--legacyConsole')
    & dotnet @vpk pack --packId BitFly.Desktop --packTitle BitFly --packAuthors 'BitFly contributors' --mainExe BitFly.exe `
        --packVersion $Version --packDir $stage --outputDir $packages --channel $channel --runtime $channel `
        --icon (Join-Path $PSScriptRoot '../packaging/BitFly.ico') --skipVeloAppCheck --noPortable | Out-Host
    if ($LASTEXITCODE -ne 0) { throw "vpk pack failed with exit code $LASTEXITCODE." }

    # GitHub serves one index per tag. Never point this release at the previous tag's files.
    $feedPath = Join-Path $packages $feedName
    $feed = Get-Content -LiteralPath $feedPath -Raw | ConvertFrom-Json
    $feed.Assets = @($feed.Assets | Where-Object Version -CEQ $Version)
    $feed | ConvertTo-Json -Depth 5 -Compress | Set-Content -LiteralPath $feedPath -Encoding utf8NoBOM
    Assert-VelopackFeed -Directory $packages -Version $Version -Architecture $Architecture -RequireDelta:([bool]$PreviousReleaseDir)
    if ($PreviousReleaseDir) {
        $delta = Join-Path $packages "BitFly.Desktop-$Version-$channel-delta.nupkg"
        $patched = Join-Path $work 'restored.nupkg'
        & dotnet @vpk delta patch --base $basePackage --patch $delta --output $patched | Out-Host
        if ($LASTEXITCODE -ne 0) { throw "vpk delta patch failed with exit code $LASTEXITCODE." }
        $full = $feed.Assets | Where-Object Type -CEQ Full
        if ((Get-FileHash -LiteralPath $patched).Hash -ne $full.SHA256) {
            # vpk 1.2.161 leaves empty directories behind after removing a Qt
            # module. Normalize only the scratch reconstruction, never a release.
            $target = [IO.Compression.ZipFile]::OpenRead((Join-Path $packages $full.FileName))
            try {
                $restored = [IO.Compression.ZipFile]::Open($patched, [IO.Compression.ZipArchiveMode]::Update)
                try {
                    foreach ($entry in @($restored.Entries)) {
                        if ($entry.FullName -clike 'lib/app/*/' -and !$entry.Length -and !$target.GetEntry($entry.FullName)) {
                            $entry.Delete()
                        }
                    }
                } finally { $restored.Dispose() }
            } finally { $target.Dispose() }
        }
        if ((Get-FileHash -LiteralPath $patched).Hash -ne $full.SHA256) {
            throw 'The generated delta did not reproduce the new full package.'
        }
    }
    foreach ($name in @($feedName, "BitFly.Desktop-$channel-Setup.exe") + $feed.Assets.FileName) {
        [IO.File]::Copy((Join-Path $packages $name), (Join-Path $output $name))
        $name
    }
} finally {
    # Only this invocation's private extraction and patch workspace may be removed.
    $resolved = (Resolve-Path -LiteralPath $work).Path
    if ($resolved -eq $work -and (Split-Path $resolved -Parent) -eq [IO.Path]::TrimEndingDirectorySeparator([IO.Path]::GetTempPath())) {
        Remove-Item -LiteralPath $resolved -Recurse -Force
    }
}
