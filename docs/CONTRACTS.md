# Integration contracts

C++20, Qt 6.8.3, libtorrent 2.0.11. The GUI thread owns QML, controller, SQLite,
external-player processes and optional Qt network/process integrations. A worker
QThread owns all torrent handles, libtorrent alert consumption and loopback HTTP.
Commands cross threads through queued invocations; snapshots are copied values.

## Engine and storage

`TorrentEngine` implements `ByteSource`. Slots: add(input), reopen(id,input,originalPath),
select(id,index), pause(id,bool), remove(id,deleteData), purge(id), restore(),
save(), stop(), setCacheLimitBytes(bytes), setNetworkLimits(peers,uploadKiB,
downloadKiB=0), setDiscovery(dht,lsd,portMapping), setStreamAheadBytes(bytes),
setStorageRoot(base), adoptStorageRoots(bases). `storageRoot()` returns the
canonical managed `<base>/torrents` root and must be read on the worker thread.

Snapshots include id/name/state/progress/rate/uploadRate/uploaded/peers,
downloaded/total/buffer/error/files, selected/input/magnet/savePath,
selectedName/selectedSize, needsSelection and the configured network limits. File entries expose
index/name/size/playable. IDs are UUIDs; stream IDs are opaque `id/index` values.
The canonical magnet includes trackers and is cached after validated metadata.

New torrents start in upload mode for metadata discovery. With more than one
playable file, payload priorities stay at zero until a selection is made.
The UI receives `fileSelectionRequested(id)` after publication. A restored
pending session waits on its Library card. `submitFiles(id, indices, playNow)`
validates the entire order by original file index. Queue-only saves up to
200 entries. Play starts the first file and places the rest before prior
unrelated entries. Only the current file is requested. A boundary piece can
span two files.

`streamReady(id,streamId)` follows a snapshot exposing the selected file.
`sessionAdded(id,input)` supports matching a queued saved selection. `reopen`
retains the saved UUID, uses owned retained metadata/data when present and can
recreate purged media under that same identity. Duplicate/in-flight removal is
rejected. Active sessions restore their original storage roots.

`removalFinished(id,deleteData,success)` acknowledges remove/purge completion.
The controller deletes library/artwork only after a successful purge. Owned
markers, direct-child paths, and link/reparse-point checks protect other files.
Known roots are retained without an arbitrary count cap. New folder settings
are persisted only after worker acceptance; live sessions are not moved.

Network settings allow 20–1000 peers and 0–102400 KiB/s per direction.
A rate of 0 means unlimited. New profiles use 32 peers per logical CPU
thread, clamped to 100–400 peers, with 256 KiB/s upload and unlimited download.
DHT and local discovery start on. UPnP and NAT-PMP start off. The controller
loads saved limits and discovery settings before starting the session.

Read-ahead defaults to 256 MiB and ranges from 8 MiB to 8 GiB with an
additional cap of 256 foreground deadlines. The window targets about eight
seconds at the observed transfer rate, bounded by the configured limit and
the file's end. A jump replaces old deadlines. Up to two background heads
can progress without moving the playhead. Verified disk
reads follow HTTP/startup demand (up to 2 MiB per scheduling request).
The verified RAM cache remains 64 MiB. Pending reads from concurrent HTTP clients
are coalesced in a bounded set; completed verified replies survive priority-window
changes. MP4/MOV startup also prioritizes the final 1 MiB (piece-aligned), because
container metadata may be at EOF.

The app no longer applies the former 20 GiB disk quota. The engine checks
free space against remaining downloads plus a 1 GiB reserve. It can reject
a selection or pause downloads while preserving active pieces. Tests can
still set a quota directly through `setCacheLimitBytes`.

Dedicated VLC instances report actual playback seconds over a password-protected
loopback HTTP interface on a random port. BitFly saves changed positions per
magnet identity and file. It polls once a second during playback and every
two seconds when paused. Relaunch uses
`--start-time`. The final 5% of a video, capped at 15 seconds, clears the
saved position. The first two unexpectedly low position reports are ignored
while VLC applies a resume. Subsequent backward seeks are saved. Tracking requires BitFly and VLC's HTTP
interface to remain running; other players retain their existing launch behavior.

Resume state and magnet fallback are atomic. Original .torrent metadata is
retained when available. v2 sparse-Merkle state is not serialized through the
unsafe torrent-writer path. Session teardown is deferred beyond the current
session-owned alert batch. `stopped()` completes owned teardown.

## HTTP

`HttpServer(ByteSource*)` exposes start(), stop(), url(streamId) and previewUrl(streamId).
Separate tokens give playback precedence over preview requests. A verified
piece wakes waiting readers directly. The newest playback range leads even
while an old connection is still open. The server uses a loopback-only random
port, unpredictable token, bounded range buffering and nonblocking verified
reads. It exposes no filesystem endpoint. Tests exercise full/range/seek,
authentication, malformed requests, slow/pending reads and torrent integration.

## Controller and library

QML context `app` is `ApplicationController`. Header properties/invokables are
the authoritative contract; qml_smoke's MockApp must stay synchronized.

`sessions` contains active engine rows. `savedStreams` excludes active IDs,
orders entries by last open time and emits `savedStreamsChanged` on changes.
`available` means the selected file exists with nonzero bytes under its saved
root. Complete verification and offline playback remain separate checks.
The shelf labels each entry **On device** or **Link only**. History retains
magnet/input, UUID, selected index, title/file path and artwork until explicit
entry deletion; there is no silent 100/300-entry pruning.

Relaunch and queued replay preserve the saved file index. If the managed
metadata is gone, the worker checks the original `.torrent` against the
saved magnet. Matching metadata can restore a file list without waiting
for peers. A changed or missing file leaves the magnet as the fallback.
Pending reconnects are deduplicated and expire after 90 seconds with a request
generation guard. Active playback is explicit; adding input does not open a
player. The selected local `.exe` is BitFly's default only. The picker leaves
Windows file associations untouched. VLC, mpv and MPC-HC/BE use dedicated
argument lists. Other players receive only the loopback HTTP URL. Exiting
the launched process pauses the torrent and can advance the queue. Further
seeding requires the Seed action and is time-bounded. Quitting ends timed
seeding so a normal restart cannot turn it into an indefinite transfer.
Default duration is 0.

Controller settings persist in transactional SQLite JSON. Corrupt stored
values block subsequent writes. Reduced motion defaults to the Windows
animation preference. Feed keys use Windows-account DPAPI. Blank input can
retain a key only on the same origin. See [key scope](INTEGRATIONS.md#torrent-search).

The QML context also supplies `reducedEffects`, `themeChime` and the
`preferencesLocation` URL for `ui.ini` beside the profile database.
`--diagnostic-data-dir` isolates the profile and disables startup update and
Cloudflare checks. Standalone probe, screenshot and timed runs use temporary
profiles when no explicit directory is given. BitFly opens on Home by default.
Use `--library` to start directly in Library.

## Artwork

`thumbnailKind` is `none`, `poster`, `frame` or `custom`. The active session's
`artworkMode` selects `frame` or `cover`. The saved library persists its own
`artworkView` in `ui.ini`. `poster` reads `coverUrl` (custom image first, then
cached poster), `frame` reads `frameUrl` and `title` shows names without images.
Separate files use a hashed entry ID and suffixes `.frame.png`, `.png` and
`.poster.jpg`. Writes use `QSaveFile`.
Custom input is limited to 20 MiB and 4096 × 4096, scaled to fit 512 × 512.

Normal profiles automatically request [online posters](INTEGRATIONS.md#online-posters)
for eligible saved videos at startup and as new videos appear. An existing
custom image or poster skips the request. A frame or title-only view does
not suppress it. Isolated diagnostics skip these requests by default.
Cached posters fit 720 × 1080.

VLC captures one preview at a time through the tokenized loopback stream
with at most 16 waiting jobs. An initial capture seeks to three seconds.
Refresh samples 30–90 seconds in. A failed eight-second seek gets a
twenty-second attempt from the opening. Further downloaded bytes can trigger
retries with a delay starting at five seconds and capped at five minutes.
Deleting an entry cancels pending work. Clearing media alone retains artwork.

## Optional integrations and QML

See [search](SEARCH.md) for browser-based EXT and in-app Torznab behavior.
`updateMode` selects `velopack`, `portable` or `store`. Only installed
Velopack copies check on launch. Download and **Install and restart** are
separate explicit actions. Store and ZIP instructions are in
[application updates](INTEGRATIONS.md#application-updates). The persisted
`cloudflareEnabled` flag defaults to false. BitFly checks client status
at startup only when enabled. Disabling it leaves the connection intact.

Navigation uses `navLibrary`, `navQueue`, `navSearch` and `navSettings`.
Smoke tests address `magnetInput`, `themeButton`, `libraryRepeater`,
`sessionCard_<id>`, `fileChoice_<id>` and `libraryCard_<id>`.

## Verification and ownership

CTest covers HTTP, torrent rules, renderer policy, app storage/art, local swarm integration,
recovery, lifecycle, services, controller and QML. The optional installed-VLC
preview target exercises real decoding through HTTP. Native x64/ARM64 packages
remain architecture-specific; old preview artifacts must not be relabeled v1.
