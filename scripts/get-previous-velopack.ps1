[CmdletBinding()]
param(
    [Parameter(Mandatory)][ValidateSet('x64', 'arm64')][string]$Architecture,
    [Parameter(Mandatory)][ValidatePattern('^\d+\.\d+\.\d+$')][string]$Version,
    [Parameter(Mandatory)][string]$OutputDir,
    [Parameter(Mandatory)][object]$Release
)

$ErrorActionPreference = 'Stop'
. "$PSScriptRoot/verify-velopack.ps1"
$tag = $Release.tag_name
if ($Release.draft -or $Release.prerelease -or $tag -cnotmatch '^v(\d+\.\d+\.\d+)$' -or
    [version]$Matches[1] -ge [version]$Version) {
    throw "Expected a stable release older than $Version. GitHub returned '$tag'."
}
$previous = $Matches[1]
$channel = "win-$Architecture"
$index = "releases.$channel.json"
if ($tag -ceq 'v1.0.4' -and $Release.assets.name -ccontains "BitFly-1.0.4-windows-$Architecture-setup.exe" -and
    !($Release.assets.name -match '^releases\.|\.nupkg$')) {
    Write-Host 'The last Inno release has no Velopack base. Producing a full package only.'
    return
}

# Construct public URLs from validated components. Do not pass a GitHub token to asset downloads.
$directory = New-Item -ItemType Directory -Path $OutputDir
foreach ($name in @($index, "BitFly.Desktop-$previous-$channel-full.nupkg")) {
    $assets = @($Release.assets | Where-Object name -CEQ $name)
    $url = "https://github.com/aryan-astra/BitFly-torrent-stream/releases/download/$tag/$name"
    if ($assets.Count -ne 1 -or $assets[0].browser_download_url -cne $url -or
        $assets[0].digest -notmatch '^sha256:([a-f0-9]{64})$' -or $assets[0].size -le 0) {
        throw "Missing, duplicate or unverifiable GitHub release asset: $name"
    }
    $hash = $Matches[1]
    $path = Join-Path $directory.FullName $name
    Invoke-WebRequest -Uri $url -OutFile $path
    if ((Get-Item -LiteralPath $path).Length -ne $assets[0].size -or (Get-FileHash -LiteralPath $path).Hash -ne $hash) {
        throw "GitHub asset size or SHA-256 mismatch: $name"
    }
}
Assert-VelopackFeed -Directory $directory.FullName -Version $previous -Architecture $Architecture -Previous
$directory.FullName
