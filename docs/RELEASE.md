# Windows builds and releases

## Which download to use

Choose the installer for your PC from [GitHub Releases](https://github.com/aryan-astra/BitFly-torrent-stream/releases/latest).
BitFly `v1.0.5` uses Velopack. The
installers are `BitFly.Desktop-win-x64-Setup.exe` for Intel/AMD and
`BitFly.Desktop-win-arm64-Setup.exe` for Windows on Arm.

**Moving from v1.0.4 or earlier** requires one manual installation. Close BitFly,
uninstall the previous BitFly application from Windows Settings, then run the
new installer. Keep your data and download folders. Velopack uses the app ID
`BitFly.Desktop` so its install directory is separate from `%LOCALAPPDATA%\BitFly`.
Older releases look for an Inno Setup filename and pass Inno-specific switches.
Never rename a Velopack installer to `BitFly-<version>-windows-<arch>-setup.exe`.

Portable users should extract each new ZIP into a fresh folder. That build
includes the runtime DLL but lacks the installed layout needed for in-app updates.
[Microsoft Store packages](STORE.md) omit the updater entirely and use Store servicing.

## Direct Windows packages

The [Windows workflow](../.github/workflows/windows.yml) builds x64 on
`windows-2022` and ARM64 on `windows-11-arm`, using MSVC v143, Qt 6.8.3 and
aqtinstall 3.3.0. The vcpkg baseline `84bab45d415d22042bd0b9081aea57f362da3f35`
provides libtorrent 2.0.11. CMake and the packager verify pinned SHA-256
digests for the native SDK and CLI from the
[Velopack 1.2.161 release](https://github.com/velopack/velopack/releases/tag/1.2.161).
Use PowerShell 7.4+ and a .NET 8 or newer runtime on the packaging machine.
The native app has no .NET dependency.

The direct and Store jobs both install `--modules qtshadertools`. The native
MSVC kits supply their own `qsb.exe` on each runner. CI verifies both Shader
Tools CMake packages and runs `qsb --version` before configuring BitFly.
The compiled shaders ship inside the app. The compiler stays on the build machine.

For local packaging, start with a fresh [Release build](BUILD.md) under
`build-release`. Configure it with `-DBITFLY_VELOPACK=ON -DBITFLY_STORE=OFF`.
Build and test it first. The following example assumes the workflow's x64
MSVC dependencies and a fresh staging and output directory. Set
`$msvcRedistDir` to the matching Visual Studio
`VC\Redist\MSVC\<version>\x64\Microsoft.VC143.CRT` directory.

```powershell
cmake --install build-release --config Release --prefix build-release/stage
.\scripts\package.ps1 `
  -Architecture x64 -StagePath build-release/stage `
  -QtRoot .tools\Qt\6.8.3\msvc2022_64 -VcpkgRoot .tools\vcpkg `
  -MsvcRedistDir $msvcRedistDir -OutputDir dist/direct-x64 -RequireInstaller
```

For native ARM64, select `-Architecture arm64` and matching ARM64 dependencies.
With a local MinGW build and static libtorrent, put the matching Qt and MinGW
`bin` directories on PATH, use the MinGW Qt root, and replace the vcpkg and
MSVC parameters with `-RuntimeDir .tools\openssl\ucrt64\bin`. For offline
builds pass `-DBITFLY_VELOPACK_ARCHIVE=<absolute-path-to-velopack_libc_1.2.161.zip>`
to CMake and `-VpkArchive <path-to-vpk.1.2.161.nupkg>` to the packager. Both
files must come from the pinned GitHub release. No global CLI install is required.
Without the SDK, omit `-RequireInstaller` to produce just the portable ZIP and
checksums. Use `-StageOnly` to stop after runtime deployment and architecture checks.

Always deploy to a fresh stage so previous Qt plugins cannot enter a new release.
BitFly selects the Basic Qt Quick Controls style in [main.cpp](../src/main.cpp).
The packager omits alternate styles, their private dependencies and QML tooling
metadata. It retains the Windows platform plugin and Qt Quick dialog fallbacks.
If the app changes styles or imports Qt Quick Effects or NativeStyle directly,
update [the deployment filter](../scripts/package.ps1) and test the extracted ZIP.

All packages keep license and notice texts directly readable. Open
`licenses/Qt/sbom.zip` for the original Qt kit SPDX records. Packaging checks
each archived record against the kit before staging completes. MSVC packages
also include architecture-matched release CRT files.

Review [Qt deployment](https://doc.qt.io/qt-6.8/windows-deployment.html),
[Qt licensing](https://doc.qt.io/qt-6.8/licensing.html) and the deployed licenses
before publication. Refresh the [app-local MSVC runtime](https://learn.microsoft.com/cpp/windows/choosing-a-deployment-method)
when releasing fixes. No Authenticode certificate is configured. Windows may warn
about an unknown publisher. The SHA-256 manifest checks file integrity and
does not establish an independent publisher identity.

## GitHub updates and publication

The direct build produces the following assets for each `<arch>`, either `x64` or `arm64`.

| Asset | Purpose |
|---|---|
| `BitFly.Desktop-win-<arch>-Setup.exe` | Per-user installation |
| `BitFly-<version>-windows-<arch>.zip` | Manual portable install |
| `releases.win-<arch>.json` | Velopack index for this tag and architecture |
| `BitFly.Desktop-<version>-win-<arch>-full.nupkg` | Full update |
| `BitFly.Desktop-<version>-win-<arch>-delta.nupkg` | Update from the previous stable Velopack release, when available |
| `BitFly-<version>-windows-<arch>-SHA256SUMS.txt` | SHA-256 for the other files for this architecture |

The release process follows [Velopack's deployment model](https://docs.velopack.io/distributing/overview).
The two independent channels are `win-x64` and `win-arm64`. For a stable tag,
CI verifies the most recent stable feed and full package against the names,
URLs, lengths and SHA-256 digests returned by GitHub, then checks the package
against the feed and embedded metadata. The initial transition from `v1.0.4`
is the only stable release allowed to skip the previous feed. A missing or
invalid feed on a subsequent release fails the build.

To exercise deltas locally, add `-PreviousReleaseDir <directory>` to the
packaging command and supply the previous tag's verified feed and full package.
The packager applies each delta with `vpk delta patch` and requires the result
to match the new full package's SHA-256. If the patch leaves obsolete empty
directories, the verifier removes only those extra directory entries from
the scratch copy before comparing hashes. Each published feed includes only
the packages attached to that tag. The previous full package and Velopack's
local bookkeeping files stay out of the release.

1. Update `CMakeLists.txt` and `packaging/BitFly.rc` together. Run both native
   builds and tests. Push to `main` or open a pull request to validate the
   direct packages without publishing.
2. For publication, use a **new signed version tag** matching the app version.
   A suffix such as `-preview.1` creates a prerelease with no delta. The stable
   updater ignores prereleases. A manual `direct` run on a release tag also
   enters publication. Select `store` only for the [separate MSIX workflow](STORE.md).
3. CI waits for source checks and both architecture jobs, including the
   extracted portable launch and render checks. The release job verifies both
   builds used the same stable base, rechecks the exact assets and hashes, and
   uses [gh release create](https://cli.github.com/manual/gh_release_create)
   with the existing tag. It refuses an existing release or draft.
4. Review the generated notes and published checksums. Never replace released
   binaries, move a published tag or upload locally rebuilt files. Investigate
   any partial draft before retrying.

## Website deployment

The public site is [bitfly.pages.dev](https://bitfly.pages.dev/).
Use Cloudflare Pages direct upload. Keep all launch media outside the
repository and GitHub releases. The private media directory contains the
99-second `first-frame.mp4`, its matching `hero.webp`, eight `frame-N.webp`
side images, `library.webp`, `press-play.jpg`, ten `cut-N.webp` thumbnails
and ten `skim-N.webp` contact sheets. Number the files from 1. Each preview
uses a four-by-four grid of 16 frames, read left to right. Check usage rights
before publishing any replacement media.

Keep the fallback installers, ZIPs, checksums and release notes on one
published version. The site advances them together only after GitHub returns
a complete new stable release. For a new film, change the MP4 path in the
HTML, staging script, worker and route file together. Match its first frame,
chapter times, duration, stills and direct play links to the new cut.

Run `node --test tests/website.test.mjs` with Node 22 or later. Pass the
private launch asset directory and a new output directory to
`scripts/stage-website.ps1 -MediaDirectory $media -Destination $out`. Check
the result with a static server that supports HTTP byte ranges. Test a
chapter jump, keyboard controls, muted scrolling, reduced motion and both
Windows installers. Deploy the staged directory with
`wrangler pages deploy $out --project-name bitfly --branch main`.
Verify the live video server returns HTTP 206 for a partial GET.
Only the film URL passes through the Pages function. The function streams
single byte ranges for seeking. Keep the URL in `_routes.json` aligned with
the file being deployed. All other paths use static assets.

## Preview 1 publication (2026-10-23)

`v0.1.0-preview.1` points to `9c27337` and is a GPG-signed annotated tag. Run
`39977378333` passed source quality and both architecture jobs but its publish
step failed because the release job had no repository checkout for
`gh release create --verify-tag`. Commit `9003a06` added the checkout. The six
verified assets from that run were uploaded through the GitHub API as
prerelease `422010008` and downloaded again to confirm their SHA-256 values.
That is a documented manual recovery, not the normal automated path.

The corrected automatic publish path completed for stable `v1.0.3`, including
both architecture packages. Do not move `v0.1.0-preview.1` or another published
tag to test the workflow. If a future release job fails after creating a
draft or release, inspect its state before retrying rather than deleting a
published tag.
