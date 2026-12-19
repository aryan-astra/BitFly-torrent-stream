# Shared by local packaging, the native build jobs and the final release gate.
function Assert-VelopackFeed {
    param(
        [Parameter(Mandatory)][string]$Directory,
        [Parameter(Mandatory)][string]$Version,
        [Parameter(Mandatory)][ValidateSet('x64', 'arm64')][string]$Architecture,
        [switch]$Previous,
        [switch]$RequireDelta
    )
    $channel = "win-$Architecture"
    $feed = Get-Content -LiteralPath (Join-Path $Directory "releases.$channel.json") -Raw | ConvertFrom-Json
    $full = @( $feed.Assets | Where-Object Type -CEQ Full )
    $delta = @( $feed.Assets | Where-Object Type -CEQ Delta )
    if ($full.Count -ne 1 -or $delta.Count -gt 1 -or $feed.Assets.Count -ne (1 + $delta.Count) -or
        ($RequireDelta -and !$delta.Count)) {
        throw "Expected one full package and at most one delta for $channel (delta required: $RequireDelta)."
    }
    foreach ($asset in $feed.Assets) {
        $name = "BitFly.Desktop-$Version-$channel-$($asset.Type.ToLowerInvariant()).nupkg"
        if ($asset.PackageId -cne 'BitFly.Desktop' -or $asset.Version -cne $Version -or $asset.FileName -cne $name -or
            $asset.SHA256 -notmatch '^[a-f0-9]{64}$' -or $asset.Size -le 0) {
            throw "Invalid $channel feed entry for $name."
        }
        # Only the full package is needed to create the next delta.
        if ($Previous -and $asset.Type -ceq 'Delta') { continue }
        $file = Get-Item -LiteralPath (Join-Path $Directory $name)
        if ($file.Length -ne $asset.Size -or (Get-FileHash -LiteralPath $file.FullName).Hash -ne $asset.SHA256) {
            throw "Package does not match its feed entry: $name"
        }
    }
}

function Assert-BitFlyRelease {
    param(
        [Parameter(Mandatory)][string]$Directory,
        [Parameter(Mandatory)][string]$Version,
        [Parameter(Mandatory)][ValidateSet('x64', 'arm64')][string]$Architecture,
        [switch]$RequireDelta
    )
    Assert-VelopackFeed -Directory $Directory -Version $Version -Architecture $Architecture -RequireDelta:$RequireDelta
    $base = "BitFly-$Version-windows-$Architecture"
    $channel = "win-$Architecture"
    $names = @("$base.zip", "BitFly.Desktop-$channel-Setup.exe", "releases.$channel.json",
        "BitFly.Desktop-$Version-$channel-full.nupkg")
    if ($RequireDelta) { $names += "BitFly.Desktop-$Version-$channel-delta.nupkg" }
    $files = @(Get-ChildItem -LiteralPath $Directory -Force)
    $manifest = @(Get-Content -LiteralPath (Join-Path $Directory "$base-SHA256SUMS.txt"))
    if ($manifest.Count -ne $names.Count -or $files.Count -ne ($names.Count + 1) -or
        $files.Name -cnotcontains "$base-SHA256SUMS.txt") {
        throw "Unexpected $Architecture release contents or checksum count."
    }
    foreach ($name in $names) {
        $file = Get-Item -LiteralPath (Join-Path $Directory $name)
        $hash = (Get-FileHash -LiteralPath $file.FullName).Hash
        if ($files.Name -cnotcontains $name -or !$file.Length -or $manifest -cnotcontains "$hash  $name") {
            throw "Invalid release asset or checksum: $name"
        }
    }
}
