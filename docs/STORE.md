# Microsoft Store release

BitFly uses separate **unsigned MSIX packages** for Windows desktop. The Store
handles signing, installation and updates. The Store build omits Velopack and
uses the existing native Qt desktop application. No player is bundled.

| Package | Minimum version | Architecture |
|---|---|---|
| Windows 10 1809 or later | 10.0.17763.0 | x64 |
| Windows 11 or later | 10.0.22000.0 | arm64 |

Submit both architectures together as individual packages. Their minimum OS
versions differ, while [bundle manifests must match apart from architecture](https://learn.microsoft.com/windows/apps/publish/publish-your-app/msix/app-package-requirements).
Set the same three-part release version in `CMakeLists.txt` and
`packaging/BitFly.rc`. The packager adds the Store-reserved fourth part, zero.
Increase the release version before replacing a published build.

## Prepare a build

In the [Windows workflow](../.github/workflows/windows.yml), choose **Run
workflow** and set **distribution** to **store**. Both native jobs build and
test a release, stage the runtime and exercise MSIX creation with disposable
metadata. With no Store identity configured, the test packages are deleted.
The workflow never submits to Partner Center or publishes a GitHub release
in this mode.

For submission artifacts, reserve the name and copy the values from **Partner
Center → Product identity** to these GitHub Actions repository variables.
These fields appear in the manifest. Keep private credentials out of them.

| Variable | Value |
|---|---|
| `BITFLY_STORE_IDENTITY_NAME` | Package/Identity/Name |
| `BITFLY_STORE_PUBLISHER` | Package/Identity/Publisher, including `CN=` |
| `BITFLY_STORE_PUBLISHER_DISPLAY_NAME` | Package/Properties/PublisherDisplayName |
| `BITFLY_STORE_DISPLAY_NAME` | Reserved app name, defaults to `BitFly` |

Run the Store workflow again. Download **BitFly-Store-x64** and
**BitFly-Store-arm64** from the same successful run. Compare each MSIX with
its `.msix.sha256` file using `Get-FileHash -Algorithm SHA256`. Upload only the
two MSIX files after the checks below. [Microsoft's readiness checklist](https://learn.microsoft.com/windows/apps/publish/store-readiness-checklist)
covers identity, signing, testing and listing requirements.

### Local reproduction

Use PowerShell 7.2+ on Windows, [the matching release toolchain](BUILD.md)
with Qt 6.8.3 Shader Tools (`qtshadertools`), and Windows SDK MakeAppx.
To select a specific SDK, supply `-MakeAppxPath` to
both Store scripts. The following example assumes the workflow's x64 Qt and
vcpkg dependencies are already installed, a Visual Studio 2022 developer
shell, and a fresh build and stage. Set `$msvcRedistDir` to the matching
`x64\Microsoft.VC143.CRT` redistributable directory. Stop on any failed step.

```powershell
$qtRoot = (Resolve-Path .tools/Qt/6.8.3/msvc2022_64).Path
$vcpkg = (Resolve-Path .tools/vcpkg).Path
cmake -S . -B build/store -G 'Visual Studio 17 2022' -A x64 -T v143 `
    -DBITFLY_STORE=ON -DBITFLY_VELOPACK=OFF -DCMAKE_PREFIX_PATH="$qtRoot" `
    -DCMAKE_TOOLCHAIN_FILE="$vcpkg/scripts/buildsystems/vcpkg.cmake" `
    -DVCPKG_TARGET_TRIPLET=x64-windows -DVCPKG_OVERLAY_TRIPLETS="$PWD/scripts/vcpkg-triplets" `
    -DVCPKG_INSTALLED_DIR="$vcpkg/installed"
cmake --build build/store --config Release --parallel 2
$env:PATH = "$qtRoot\bin;$vcpkg\installed\x64-windows\bin;$env:PATH"
ctest --test-dir build/store --build-config Release --output-on-failure
cmake --install build/store --config Release --prefix build/stage-store
./scripts/package.ps1 -Architecture x64 -StagePath build/stage-store -StageOnly `
    -QtRoot $qtRoot -VcpkgRoot $vcpkg -MsvcRedistDir $msvcRedistDir
./tests/package-store.tests.ps1 -Architecture x64 -StagePath build/stage-store
```

The test validates the SHA-256 block map algorithm, checksum, identity, OS,
capability, icon dimensions and each payload file against the stage. It also
checks rejection of incompatible binaries and stale staging directories.
The install step writes a SHA-256 marker for `BitFly.exe`. If it is missing or
stale, recreate the stage from a clean Store build.

To run a modified Qt build, start from the matching BitFly source revision and
a clean build tree. Set `$qtRoot` to the installation of your modified, ABI-
compatible shared Qt kit. Follow the steps through `-StageOnly`, then run
`./build/stage-store/BitFly.exe`. Keep this copy separate from the protected
Store installation. You can replace its Qt DLLs and matching plugins while
the app is closed.

To create an unsigned package with your actual identity, set the environment
variables from the table. Use a fresh output location for each rebuild.

```powershell
$display = if ($env:BITFLY_STORE_DISPLAY_NAME) { $env:BITFLY_STORE_DISPLAY_NAME } else { 'BitFly' }
./scripts/package-store.ps1 -Architecture x64 -StagePath build/stage-store -OutputDir dist/store `
    -IdentityName $env:BITFLY_STORE_IDENTITY_NAME -Publisher $env:BITFLY_STORE_PUBLISHER `
    -PublisherDisplayName $env:BITFLY_STORE_PUBLISHER_DISPLAY_NAME -DisplayName $display
```

## Before submission

- [ ] Confirm the developer account, name reservation, identity fields and
      version in Partner Center. Select the publication date, price and markets.
      Complete the IARC age rating questionnaire for the actual product.
- [ ] Publish and verify a public HTTPS [privacy policy](../website/privacy.html)
      before entering its URL in Partner Center. Cover peer IP visibility,
      uploads, trackers and discovery, automatic title searches at startup
      and when adding videos, poster downloads, optional search providers, player
      and network integrations, local data protection, retention and deletion.
      Review consent and withdrawal controls, including first launch.
- [ ] Review [Store policies](https://learn.microsoft.com/windows/apps/publish/store-policies)
      on external dependencies (10.2.4), privacy (10.5), content rights,
      age ratings and user-generated content. Check rights for the review
      media and sample artwork. Provide a working support contact.
- [ ] Check [financial transactions (§10.8)](https://learn.microsoft.com/windows/apps/publish/store-policies#108-financial-transactions).
      Identify Buy Me a Coffee in Partner Center for builds that include Donate.
      The button opens the system browser. Support is voluntary and unlocks
      no content. Verify the checkout and confirmation flow before submission.
- [ ] Confirm TheSubtitleDB's terms and update the privacy declaration for
      optional title, episode and language lookups. Test both local attachment
      and the default state with automatic subtitle search disabled.
- [ ] Verify [third-party notices](../THIRD_PARTY_NOTICES.md), actual deployed
      DLLs, compatible distribution terms and the corresponding source offer.
      For [Qt LGPL](https://www.qt.io/development/open-source-lgpl-obligations),
      provide the matching source and instructions for building and running
      with modified Qt libraries outside the protected installation folder.
- [ ] Use a [development-signed copy](https://learn.microsoft.com/windows/msix/package/sign-app-package-using-signtool)
      for sideload testing in an isolated environment. Preserve the unsigned
      originals. Run the Windows App Certification Kit and investigate failures.
      Test the minimum supported x64 OS, current Windows 11 and native ARM64.
- [ ] With a standard user account and no development SDK, check Start launch,
      keyboard and screen-reader access, missing-player guidance, playback,
      seek, stop, restart, upgrade and uninstall. Confirm that the read-only
      install folder stays unchanged, saved state and custom download folders
      behave as expected, and the app never checks the direct update feed.
- [ ] Add a current [desktop screenshot](https://learn.microsoft.com/windows/apps/publish/publish-your-app/msix/screenshots-and-images)
      in PNG format at 1366 × 768 or larger, up to 50 MB. Use only cleared
      sample data. The Store can use the package icon or an optional 300 × 300
      PNG tile. Review the English listing and certification notes below.

## Suggested English listing

> Playback requires a separately installed media player such as VLC, mpv,
> MPC-HC or MPC-BE. Use VLC 3.x for playback resume and video-frame previews.
>
> Open a magnet link or a torrent file, choose the media you want and start
> watching while it downloads. Organize saved streams, manage your queue and
> choose your download folder and bandwidth limits. BitFly includes no media catalog.
>
> BitFly automatically sends cleaned video titles to FreeAPI.pro to find missing
> posters at startup and as you add videos. Matching images come from Amazon.
>
> Use content you have permission to share. BitTorrent can upload pieces and
> expose your IP address to other peers. Playback depends on peer availability,
> your network and enough space for the selected file.

## Notes for certification

Supply a stable, authorized test torrent with a live seed and the expected
file name. Verify the link from a clean machine immediately before submission.

> BitFly is a native Qt Win32 application. It uses the restricted runFullTrust
> capability to access user-selected folders, run the BitTorrent engine, serve
> media on loopback and launch a separately installed player. It runs as the
> current user. Updates come through Microsoft Store.
>
> No account or search setup is required. Install VLC 3.x, open BitFly,
> choose Open .torrent and select the supplied sample. Select the video and
> press Play. After buffering, verify playback in VLC, seek forward and stop
> the session. Optional torrent search uses a user-configured Torznab provider.
> Poster searches run automatically even when Library displays names or frames.
> The Cloudflare controls are off by default and require a separate client.
