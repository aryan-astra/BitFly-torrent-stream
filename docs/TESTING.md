# Testing

Build with `BUILD_TESTING=ON` (the default). Use `ctest --test-dir build -N`
to list the registered groups. Set `-DBITFLY_TEST_INSTALLED_VLC=ON` to add
the installed-VLC preview group.

| Test | What it covers |
| --- | --- |
| `http` | Byte ranges, request validation, token routing, host/absolute-target rejection, disconnect handling |
| `torrent` | Scheduler deadlines, path handling, and deterministic streaming rules |
| `app` | Version parsing and transactional SQLite persistence, including future-schema refusal |
| `poster` | Cleaned titles, local matching, image URL checks, shared requests, image size bounds and retries against a fake network |
| `renderer` | Renderer overrides, input preservation, low memory, unavailable devices and software-only platforms |
| `integration` | Real libtorrent sessions against a local throttled seeder, with optional VLC decode |
| `recovery` | Corrupt v1/v2 resume fallback and cache-quota admission/recovery |
| `qml_smoke`, `qml_search`, `qml_large_library` | Real QML, help, player selection, Cloudflare controls, search forwarding and virtualized 1000-entry shelf |
| `qml_fan` | Artwork views, saved shelf navigation and layout switching |
| `qml_dock_theme` | Magnet field and theme controls at minimum window size |
| `qml_files` | Playback order, one-file play, filter, retry, queue and keyboard focus at minimum window size |
| `lifecycle` | Stable-ID reopen, original-root restore, safe retained purge |
| `services` | Torznab, API/redirect limits, update digests/tampering, CLI allowlist |
| `controller` | Library retention, artwork, protected keys, network defaults, player arguments and folder acknowledgement |
| `previews` (opt-in) | Installed VLC decodes AVI/MP4 through HTTP; cancellation, artwork preservation, reported playback progress and resume seeking |

```powershell
ctest --test-dir build --output-on-failure
```

The `app` suite also injects truncated JSON, non-object JSON and a missing
`value` field into stored settings. Each case must report an error, refuse
subsequent multi-key writes, and preserve the corrupt row and unrelated values.
JSON null remains valid. A conflicting SQLite schema verifies that failed
initialization does not advance `user_version`.

`http`, `torrent`, `app`, `renderer` and `qml_smoke` use local deterministic data
and need no public swarm. CI runs the registered groups with CTest.
`qml_smoke` loads the QML
with a contract-shaped mock controller, checks navigation, stable delegate
identity, selection preservation, and QML warnings, then renders a frame. It is a
smoke test, not proof of native file dialogs, keyboard traversal, or
screen-reader behavior. Set `QT_SCALE_FACTOR` to 1, 1.25, 1.5 and 2 when
reviewing DPI. The real application must also be rendered:
`BitFly.exe --screenshot path.png` captures an actual implemented window and
exits with a failure code if capture fails.

Use `qml_smoke --scenario=shelf --dark --page=InstallerUpdates --width=1200 --height=750 --scale=1.6 --output=updates.png`
to capture the installed update panel with sample data. Use `--page=Updates`
for the portable panel. These images exercise the interface without installing an update.

The integration suite generates an 8 MiB PCM WAV and v1, v2 and hybrid torrents,
starts a separate throttled loopback libtorrent seeder, and checks verified
beginning/middle/end HTTP ranges and restart/resume. The v1 magnet and v2 cases
resolve magnet metadata. Set `BITFLY_TEST_VLC` to the installed `vlc.exe` path to
additionally decode one second through the real HTTP URL and through a local-file
baseline, then require both decoded WAVs to match at 91,244 bytes. A launcher
test alone is not playback evidence. Tests need loopback TCP connections. The CI
integration run is allowed 300 seconds.

CTest runs the four original transfer rows as `integration` and the three new
fault rows as `recovery`, each with its own 300-second budget. No original row
is skipped and neither timeout is increased.

On Windows, for a targeted diagnostic run:

```powershell
$env:BITFLY_TEST_VLC = 'C:/Program Files/VideoLAN/VLC/vlc.exe'
./build/integration_tests.exe realLibtorrentStreamsRangesAndRestores:v1magnet -o build/integration-v1magnet.txt,txt
```

The local VLC-decode evidence was 6/6 in 144,725 ms across v1 torrent, v1 magnet,
v2 magnet, and hybrid torrent modes. That result is recorded in
[STATUS.md](STATUS.md); it is not reproduced by a launcher-only run.

The integration suite also has `v1-corrupt-resume`, `v2-corrupt-resume` and
`v1-quota` fault rows. The resume rows damage the saved resume bytes after a
clean stop, require fallback to stored metadata, and verify restored HTTP
content. The quota row injects a zero-byte limit directly into the engine,
raises it and explicitly selects the file before continuing. The app manages
storage automatically and has no user-facing disk quota. These are not physical
disk-full or abrupt-process-kill simulations. Run only the new rows with:

```powershell
./build/integration_tests.exe `
  realLibtorrentStreamsRangesAndRestores:v1-corrupt-resume `
  realLibtorrentStreamsRangesAndRestores:v2-corrupt-resume `
  realLibtorrentStreamsRangesAndRestores:v1-quota
```

## Library and settings checks

Run the focused tests from a configured build.

```powershell
ctest --test-dir build -R '^(poster|controller|qml_.*)$' --output-on-failure
```

Use synthetic titles and a fake network for poster tests. A normal launch can
send saved titles to FreeAPI.pro immediately. A fresh `--diagnostic-data-dir`
skips automatic poster traffic by default. For the desktop checks below,
use an isolated profile and media you have permission to share.

- Start on Home. Hover over the magnet field and move away. Confirm that
  **Ctrl+L** opens the field without a mouse and that typed text stays visible.
- Check Home in both themes and renderers. Follow the digits into the logo
  from the left and check for one straight beam on the right, blue in light mode
  and white in dark mode. Move the pointer and check
  that the logo stays sharp and the input remains readable. Verify the native
  Windows caption matches the background on startup and after switching
  themes. A QML content capture omits the native title bar.
- Switch among **Posters**, **Names** and **Frames** in both shelf layouts.
  Check the same entry with a custom cover and a frame. Also check one with
  neither. Restart with the same profile and verify the chosen view.
- In Settings, check compact help and the installed version at 800 × 520.
  Verify complete icons on a scaled display with the software renderer. Repeat
  with **Reduce motion**. On Windows, scroll quickly in both library views,
  reverse direction, then click a button while scrolling. Listen for separate
  taps and button feedback. A single notch should sound as the grid starts
  moving. A fast flick should leave no train of delayed taps. Leave the window
  for 15 seconds, return and try another step. Repeat on speakers and, when
  available, Bluetooth headphones. Check a theme switch and its reversal.
  Offscreen tests check cue timing and mixed samples. Verify sound quality
  separately on the playback device.
- Confirm Cloudflare starts off. Check that showing and hiding its controls
  leaves the actual connection alone. Avoid network changes on a live device.
- Browse to a trusted local player. Verify that it opens the stream, plays
  and seeks. Check that the next launch keeps the player selection and that
  Windows file associations are unchanged.

## Renderer checks

Run the following from a staged or installed application folder in PowerShell.
The temporary directory isolates each mode from normal sessions. The probe is
written only after Qt swaps a frame.

```powershell
foreach ($mode in 'auto', 'software', 'd3d11') {
    $data = Join-Path $env:TEMP "bitfly-$mode-$(New-Guid)"
    New-Item -ItemType Directory -Path $data | Out-Null
    $probe = Join-Path $data 'frame.json'
    & ./BitFly.exe --renderer $mode --diagnostic-data-dir $data `
        --startup-probe $probe --quit-after 3000 | Out-Null
    if ($LASTEXITCODE -ne 0) { throw "$mode failed with exit code $LASTEXITCODE" }
    Get-Content -LiteralPath $probe -Raw -ErrorAction Stop | ConvertFrom-Json
}
```

Expect exit code 0 and a nonnegative `firstFrameMs`. Check the observed
`renderer`, `rendererReason` and `reducedEffects` fields in each result.
`software` always uses reduced effects. The default `auto` checks memory
and hardware. `d3d11` bypasses the memory threshold, but unsupported hardware,
offscreen windows and Qt software requests still select software. On a
capable Windows desktop, look for `d3d11` and `reducedEffects: false`.

If Qt fails during hardware initialization, the software retry reports
`requested-software` and measures time from the start of the retry process.
Measure elapsed wall time separately for end-to-end launch comparisons.
The `renderer` unit tests exercise policy with simulated device results.
Only a real Windows launch can establish that graphics drivers and the staged
application work together. The packaging smoke check covers the first frame
on x64 and ARM64. Streaming, VLC decoding and installation need separate checks.

ARM64 requires native compilation, PE header validation, execution and a
packaged launch. CI performs these on `windows-11-arm`; physical ARM64 VLC
playback remains outstanding. See STATUS.md for checks that have actually run
and their results.

Before a stable release: run prolonged concurrent playback/cancellation,
restart/resume, disk-full and corrupted metadata scenarios; inspect error,
dense-content, loading and empty QML states; verify keyboard and screen-reader
behavior on Windows. Run clang-tidy/ASan where the selected toolchain supports
them, audit dependency licenses and validate installer/uninstall user-data
preservation. The lack of any of these checks must remain visible in status.
