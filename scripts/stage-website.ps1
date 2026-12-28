# Assemble the public Cloudflare directory without ever putting the film in Git.
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$MediaDirectory,
    [Parameter(Mandatory)][string]$Destination
)
$ErrorActionPreference = 'Stop'
$repo = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..')).Path
$dest = [IO.Path]::GetFullPath($Destination)
$media = (Resolve-Path -LiteralPath $MediaDirectory).Path
if ($dest.Equals($repo, [StringComparison]::OrdinalIgnoreCase) -or
    $dest.StartsWith($repo + [IO.Path]::DirectorySeparatorChar, [StringComparison]::OrdinalIgnoreCase)) {
    throw 'Choose an output directory outside the repository.'
}
if ((Test-Path -LiteralPath $dest) -and (Get-ChildItem -LiteralPath $dest -Force)) {
    throw 'Choose a new or empty output directory.'
}
$inputs = [ordered]@{
    'assets/bitfly-mark.png' = Join-Path $repo 'qml/assets/bitfly-mark.png'
    'assets/bitfly-social.jpg' = Join-Path $repo 'docs/branding/bitfly-social.jpg'
}
foreach ($file in @('index.html','404.html','privacy.html','es/index.html','pt-br/index.html',
                    'fonts/dm-sans.woff2','fonts/OFL.txt','player.js','releases.js',
                    'fonts/anton.woff2','fonts/ANTON-OFL.txt','perf.svg','stock.js','reel.js',
                    'style.css','_headers','_worker.js','_routes.json')) {
    $inputs[$file] = Join-Path $repo "website/$file"
}
$launch = @('first-frame.mp4','hero.webp','library.webp')
$launch += @(1..8 | ForEach-Object { "frame-$_.webp" })
$launch += @(1..10 | ForEach-Object { "cut-$_.webp"; "skim-$_.webp" })
foreach ($file in $launch) {
    $inputs["launch/$file"] = Join-Path $media $file
}
foreach ($source in $inputs.Values) {
    $item = Get-Item -LiteralPath $source
    if ($item.PSIsContainer -or $item.LinkType -or $item.Length -le 0 -or $item.Length -gt 25MB) {
        throw "Invalid Pages input: $source"
    }
}
foreach ($entry in $inputs.GetEnumerator()) {
    $path = Join-Path $dest $entry.Key
    $null = New-Item -ItemType Directory -Force -Path (Split-Path $path -Parent)
    Copy-Item -LiteralPath $entry.Value -Destination $path
}
$workerPath = Join-Path $dest '_worker.js'
$worker = [IO.File]::ReadAllText($workerPath)
$movieBytes = (Get-Item -LiteralPath (Join-Path $dest "launch/$($launch[0])")).Length
$placeholder = 'const deployedBytes = 0;'
if (!$worker.Contains($placeholder)) { throw 'Missing film size placeholder.' }
[IO.File]::WriteAllText($workerPath, $worker.Replace($placeholder, "const deployedBytes = $movieBytes;"))
"Staged $($inputs.Count) files in $dest."
