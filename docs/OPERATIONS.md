# Privacy and troubleshooting

BitFly has no usage telemetry or account requirement. In the development
build, [automatic poster searches](INTEGRATIONS.md#online-posters) send
cleaned video titles to FreeAPI.pro at startup and as you add videos.
Amazon serves matching images. These requests can reveal what you watch,
even if you display names or frames. See the [privacy notice](../website/privacy.html).

SQLite stores local settings, queue and recent playback titles. libtorrent
resume state can contain torrent names, tracker URLs (possibly private passkeys), peer information and
paths. Treat the entire application data directory as private. Do not attach
raw databases/resume files to public issues. There is no log exporter yet.

The default per-user data directory is `%LOCALAPPDATA%\BitFly\BitFly`. It holds
`sessions.sqlite` and managed media/resume data under `cache\torrents`. Portable
builds use the same per-user location. Changing the download folder in
Settings affects new sessions. Existing sessions keep their original paths.

BitTorrent exposes your IP address to peers and trackers. Downloading can also
upload verified pieces. Pause/remove sessions to stop their network activity.
The app does not promise anonymity. Public discovery is handled by libtorrent;
private torrent restrictions are preserved.

Choose a trusted desktop player in **Settings → General**. A custom player
must accept an HTTP stream URL. If the player opens but cannot play, inspect
its messages and check swarm health. For playback resume and preview
capture, install VLC 3.x from VideoLAN and select it in BitFly.
BitFly cannot supply unavailable pieces or guarantee that all containers start
equally quickly. HTTP requests time out instead of filling gaps with bad data.

If playback stops or the queue advances immediately, check whether the chosen
executable hands off the URL to another process and exits. BitFly tracks the
process it started. Choose the player executable itself and try a fresh
instance with no other windows of that player open.

After an interruption, choose **Play** on the saved video. If BitFly recorded
a position from VLC, it can resume the same file. Other players manage their
own history. For a disk-space pause, free space on the affected drive. Keep
room for the rest of the download plus 1 GiB. Use **Delete files only** on a
saved stream to keep its link and artwork. Leave active session files intact.

Velopack installations check GitHub for stable releases. You choose when to
download and install. Replace portable copies manually and use Microsoft Store
for Store updates. See [update instructions](INTEGRATIONS.md#application-updates)
and the [migration guide](RELEASE.md) for older installations.

Back up your data before downgrading. An invalid stored JSON setting produces an
error and blocks further database writes. This preserves the damaged row and
other saved settings instead of overwriting them with defaults. Close BitFly and
back up `sessions.sqlite` and any remaining `-wal`/`-shm` sidecars before repairing
the database. No automatic reset or deletion is performed. The published
`v0.1.0-preview.1` binaries do not yet contain this safeguard.
