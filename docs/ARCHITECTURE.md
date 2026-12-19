# ADR 001: native streaming architecture

Accepted 2026-10-23. C++20, dynamically linked Qt 6.8.3 and Qt Quick, libtorrent
2.0.11, Qt Network, SQLite through Qt SQL, CMake/Ninja. Qt 6.8 supports Windows
10 1809+ x64 and Windows 11 ARM64; x64 uses its matching MinGW 13.1 runtime
locally, CI uses MSVC 2022. Neither Electron nor embedded VLC is needed.

The GUI thread owns QML, the controller, SQLite settings/queue/history and
asynchronous owned VLC processes. A worker QThread owns the torrent engine,
verified-piece cache and loopback HTTP server. libtorrent wakes the worker when
its alert queue becomes nonempty. A one-second timer drains any missed alerts.
Queued invocations carry commands. Copied QVariant snapshots carry UI state. libtorrent owns its
internal network/disk threads. HTTP never blocks waiting for pieces. Small
settings transactions run on the UI thread; large media I/O belongs to libtorrent.

Qt Quick uses Direct3D 11 on Windows when the default adapter supports feature
level 11.0 or higher. Qt owns the device. BitFly checks the actual DXGI adapter
on the render thread because Qt can fall back to a software Direct3D device.
If that happens or the hardware scene graph fails to initialize, BitFly
releases the controller and opens the same interface once in a fresh process
using Qt's software renderer. The new process receives the original input.

Automatic selection skips the GPU probe on systems with at most 4 GiB of
usable physical RAM or less than 768 MiB available at launch. These thresholds
only affect startup selection. Offscreen tests and explicit software requests
also skip the probe. The software path sets the
`reducedEffects` QML property independently of the user's reduced-motion
setting. Both renderers use the same virtualized cover and search views and
bounded image decoding. See [renderer checks](TESTING.md#renderer-checks).

ByteSource is the module boundary: opaque file IDs, length/MIME description,
range demand, and nonblocking verified reads. HTTP has no filesystem interface.
Unpredictable tokens and a loopback-only random port limit local exposure.
HTTP buffering and verified piece retention are bounded independently of file
length. Content has native libtorrent disk storage: no unsafe partial-piece
eviction or fictitious zero-storage promise. Disk limits use admission/pausing,
not deletion of active media. Stream scheduling assigns deadlines only inside a
bounded window ahead of the playhead. Sliding the window updates the pieces
entering and leaving it. A seek also reprioritizes the new head of the window.
Each session resolves its `save_path` against the storage root that was
current when it started; changing the root affects new sessions only, and the
engine scans every known root for quota and cache accounting.

Library artwork starts as deterministic local fallback art. Optional installed
VLC scene capture reads the existing tokenized HTTP stream asynchronously, one
owned decoder at a time. A seek gets eight seconds before a fallback from the
beginning, which gets twenty seconds. The token is never persisted.
Local custom artwork is bounded before decoding. The cover and the frame have
separate hashed PNG paths and a per-entry display preference. Deleting only
downloaded media preserves these files, the queue and the saved stream.

VLC, mpv and MPC-HC/BE are launched by absolute executable path and argument
list, never a shell. Dedicated-instance options make process exit attributable
to a session, not proof that its content was watched completely. Downloads pause
on player exit; additional seeding requires an explicit time-bounded choice.
Queue entries can reopen retained media through stable library identities.

SQLite uses WAL and transactional JSON values under a versioned schema. Torrent
resume files are atomically replaced by the engine. Optional Torznab search and
Cloudflare installed-client controls use bounded Qt network/process services on
the GUI event loop; the torrent/HTTP worker owns all libtorrent access. Search
keys are protected with Windows account DPAPI. Users install Cloudflare
separately. BitFly leaves the connection and configuration alone at startup.

Direct Velopack installations check for updates on startup and on request.
Users start downloads explicitly. Checks and downloads run on a worker
thread. Applying a verified package requires an explicit **Install and restart**
action. Microsoft Store installations rely on Store updates. ZIP users replace
the extracted application folder manually. See [application updates](INTEGRATIONS.md#application-updates)
for the trust model and package checks.

## References

[Qt supported Windows targets](https://doc.qt.io/qt-6.8/windows.html),
[Qt Quick graphics on Windows](https://doc.qt.io/qt-6.8/windows-graphics.html),
[Qt Quick scene graph errors](https://doc.qt.io/qt-6.8/qquickwindow.html#sceneGraphError),
[D3D11 feature levels](https://learn.microsoft.com/en-us/windows/win32/api/d3d11/nf-d3d11-d3d11createdevice),
[libtorrent streaming](https://www.libtorrent.org/streaming.html),
[QProcess](https://doc.qt.io/qt-6.8/qprocess.html),
[GitHub runners](https://docs.github.com/en/actions/reference/runners/github-hosted-runners).
