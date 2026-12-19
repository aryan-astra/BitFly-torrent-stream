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
    if ($feed.Assets -isnot [array] -or $full.Count -ne 1 -or $delta.Count -gt 1 -or $feed.Assets.Count -ne (1 + $delta.Count) -or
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
        # Renaming an ARM64 package and recomputing a manifest must not make it an x64 release.
        $zip = [IO.Compression.ZipFile]::OpenRead($file.FullName)
        try {
            $reader = [IO.StreamReader]::new($zip.GetEntry('BitFly.Desktop.nuspec').Open())
            try { $metadata = ([xml]$reader.ReadToEnd()).package.metadata } finally { $reader.Dispose() }
            if ($metadata.id -cne 'BitFly.Desktop' -or $metadata.version -cne $Version -or
                $metadata.channel -cne $channel -or $metadata.rid -cne $channel -or $metadata.mainExe -cne 'BitFly.exe') {
                throw "Unexpected package identity, runtime or version in $name."
            }
            if ($asset.Type -ceq 'Full') {
                foreach ($entry in 'BitFly.exe', 'velopack_libc.dll', 'Squirrel.exe', 'sq.version') {
                    if (!$zip.GetEntry("lib/app/$entry").Length) { throw "Missing $entry in $name." }
                }
            }
        } finally { $zip.Dispose() }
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
    $setup = Get-Item -LiteralPath (Join-Path $Directory "BitFly.Desktop-$channel-Setup.exe")
    $machine = if ($Architecture -eq 'x64') { 'Amd64' } else { 'Arm64' }
    $pe = [Reflection.PortableExecutable.PEReader]::new($setup.OpenRead())
    try {
        if ($pe.PEHeaders.CoffHeader.Machine.ToString() -ne $machine) { throw "Expected $Architecture installer." }
    } finally { $pe.Dispose() }
}
