![BitFly — a little less waiting. Paper clouds, film frames and a coral magnet in a blue sky.](docs/branding/bitfly-banner.png)

# <img src="qml/assets/bitfly-mark.png" width="34" height="34" alt=""> BitFly

**Press play before the download is done.**

BitFly is an open-source torrent streaming app for Windows. Paste a magnet link or open a `.torrent` file, choose the video, and watch in VLC, mpv, or MPC-HC/BE while BitFly downloads the rest.

[Project website](https://aryan-astra.github.io/BitFly-torrent-stream/) · [Guía en español](https://aryan-astra.github.io/BitFly-torrent-stream/es/) · [Guia em português](https://aryan-astra.github.io/BitFly-torrent-stream/pt-br/)

[![Stable release](https://img.shields.io/github/v/release/aryan-astra/BitFly-torrent-stream?label=stable&style=flat-square&color=ad4739)](https://github.com/aryan-astra/BitFly-torrent-stream/releases/latest) [![Windows builds](https://github.com/aryan-astra/BitFly-torrent-stream/actions/workflows/windows.yml/badge.svg)](https://github.com/aryan-astra/BitFly-torrent-stream/actions/workflows/windows.yml) [![Windows x64 and ARM64](https://img.shields.io/badge/Windows-x64%20%7C%20ARM64-779bb1?style=flat-square)](https://github.com/aryan-astra/BitFly-torrent-stream/releases/latest) [![MIT license](https://img.shields.io/badge/license-MIT-303744?style=flat-square)](LICENSE)

## Get BitFly

**[Download the latest stable release →](https://github.com/aryan-astra/BitFly-torrent-stream/releases/latest)**

| Windows PC | Installer | Portable ZIP | SHA-256 |
| --- | --- | --- | --- |
| **x64** · Intel / AMD | [Download](https://github.com/aryan-astra/BitFly-torrent-stream/releases/download/v1.0.4/BitFly-1.0.4-windows-x64-setup.exe) | [Download](https://github.com/aryan-astra/BitFly-torrent-stream/releases/download/v1.0.4/BitFly-1.0.4-windows-x64.zip) | [Checksum](https://github.com/aryan-astra/BitFly-torrent-stream/releases/download/v1.0.4/BitFly-1.0.4-windows-x64-SHA256SUMS.txt) |
| **ARM64** · Windows on Arm | [Download](https://github.com/aryan-astra/BitFly-torrent-stream/releases/download/v1.0.4/BitFly-1.0.4-windows-arm64-setup.exe) | [Download](https://github.com/aryan-astra/BitFly-torrent-stream/releases/download/v1.0.4/BitFly-1.0.4-windows-arm64.zip) | [Checksum](https://github.com/aryan-astra/BitFly-torrent-stream/releases/download/v1.0.4/BitFly-1.0.4-windows-arm64-SHA256SUMS.txt) |

The installer works per user; the portable ZIP runs without installation. Both keep settings and library data in your Windows user profile. The ZIP needs to be replaced manually to stay portable when updating.

Requires **Windows 10 1809+ on x64, or Windows 11 on x64 / ARM64**, and an installed media player. VLC 3.x is recommended and is required for video-frame previews. Players are installed separately.

<details>
<summary>Verify a download's SHA-256</summary>

Download the matching checksum file, then compare its value in PowerShell:

```powershell
Get-FileHash .\BitFly-1.0.4-windows-x64.zip -Algorithm SHA256
Get-Content .\BitFly-1.0.4-windows-x64-SHA256SUMS.txt
```

</details>

## Try the new interface

The downloads above are the published 1.0.4 release. These instructions describe the **development build**. Windows users moving to the first Velopack release will need a [one-time installer migration](docs/RELEASE.md).

**The development build automatically sends cleaned video titles to FreeAPI.pro** to find missing posters. It checks saved videos at startup and new videos as you add them. Matching images come from Amazon. This can reveal what you watch. There is no off switch. See the [privacy notice](website/privacy.html).

1. BitFly opens on **Home**. Hover over or tap the small magnet field at the bottom to expand it. Paste a magnet or use the folder button to open a `.torrent` file. **Ctrl+L** returns here and focuses the field.
2. With multiple playable files, **Choose files** opens before media downloads start. Play a single file directly, or select several and use the arrows to set the order. **Ctrl+F** finds a filename in the picker. You can reopen it from Library.
3. **Play now** starts the first selection and queues the rest. **Add to queue** saves the order for later. A torrent with one playable file starts buffering automatically. Press **Play** on its Library card when ready.

BitFly gives your current file priority. Seeking in the player moves that priority to the new position. A piece crossing a file boundary can contain a small part of an adjacent file.

BitFly supports **v1, v2 and hybrid torrents**. Playback depends on the swarm: healthy peers help; a quiet or unavailable swarm can leave you waiting.

## Library and playback

Use **Ctrl+1** through **Ctrl+4** for Library, Queue, Search and Settings. The sun and moon switch changes the theme. **Settings → General → Reduce motion** skips the transition.

- **Active sessions.** File selection, progress, buffer state and player controls in one place.
- **Subtitles.** Choose **CC** beside the current video to attach an SRT, VTT, ASS or SSA file. You can also search by title and language, then select a release to download and attach it. VLC can load the file while playing. Other supported players use it at launch.
- **Saved streams.** Scroll, drag or use the arrow keys to browse cards, or switch to the grid. Choose **Play** even on a saved link. BitFly reconnects and downloads any missing pieces.
- **Find a stream.** Use the bottom field in Library to filter by title or filename. Narrow the list to **On device** or **Links only**, and sort by date, title or size. **Ctrl+F** opens this filter unless you’re on Search, where it focuses the search field.
- **Search across BitFly.** Press **Ctrl+3** and type a title or filename to find saved streams, active videos and queued items together. To include online results, [connect an indexer](docs/SEARCH.md) and submit the query.
- **Resume in VLC.** Keep BitFly open while you watch. It saves the video's position locally and resumes it the next time you play that file, even if the stream URL changes. Only VLC supports position tracking.
- **Artwork.** Switch between **Posters**, **Names** and **Frames** for the whole saved library. Use the image button to choose a local cover or capture a frame from an active video with VLC. Changing views leaves [automatic poster searches](docs/INTEGRATIONS.md#online-posters) running.
- **Free up space.** Stop an active session to keep its link. On a saved stream with downloaded media, choose the trash icon and **Delete files only** to keep the link and artwork. **Delete stream and files** removes the library entry too.
- **Queue.** Move a focused entry with **Alt+↑** or **Alt+↓**. The order survives a restart. A normal player exit can advance the queue, even when you closed the player manually.

## Make it yours

| In Settings | What it does |
| --- | --- |
| **General → Media player** | Click **Choose player…** and select a detected player or **Browse…** for a trusted local `.exe` that accepts an HTTP stream URL. This sets the default for BitFly only. Windows file associations stay unchanged. |
| **General → Download folder** | Choose where new sessions save files. BitFly manages the cache automatically. Existing files stay in place. |
| **General → Storage Saver** | Enable this before adding a stream to hold video pieces in a limited memory buffer. Old pieces expire as you watch. Rewinding may use extra data and require peers. Existing downloads stay on disk. |
| **General → Find missing subtitles** | Off by default. If BitFly finds no existing track, it can look up the title and preferred language on [TheSubtitleDB](https://github.com/thesubtitledb/subtitledb-integrations). It remembers your choice per file. After a miss, automatic lookup waits 24 hours. Manual search is always available. |
| **Network** | Adjust bandwidth, peer limits and discovery. New profiles start with unlimited downloads, a 256 KiB/s upload limit and 100–400 peer slots based on CPU capacity. |
| **Network → Cloudflare One Client** | Turn on controls for a separately installed client. The integration starts off. Turning it off leaves any existing connection alone. |
| **Advanced** | Adjust read-ahead (256 MiB by default), choose a seeding duration after playback (off by default) or inspect stream details. BitTorrent can still upload pieces during downloads. |
| **Updates** | A Velopack installation checks at startup. Choose when to download and restart. The Store manages [Store builds](docs/STORE.md). Replace portable copies manually. |

[Search](docs/SEARCH.md) can show results from your Jackett or Prowlarr feed. Direct builds also offer an explicit **Search on EXT** browser action. EXT may show your query publicly.

<details>
<summary>Can BitFly delete played pieces to save disk space?</summary>

No. Read-ahead controls which pieces receive priority. BitFly checks that the selected media fits on the drive with 1 GiB to spare. It keeps downloaded pieces until you remove them. Use **Delete files only** on a saved stream to reclaim space and keep its link.

</details>

## For developers

**C++20 · Qt 6.8.3 / Qt Quick · libtorrent 2.0.11 · Boost 1.86 · OpenSSL · SQLite**

Local development uses MinGW 13.1. GitHub Actions builds and tests native MSVC packages for x64 and ARM64. Use a compiler that matches your Qt kit.

<details>
<summary>Build locally with the MinGW Qt kit</summary>

Install the matching Qt kit with [Qt Shader Tools](docs/BUILD.md) and other dependencies first, then adjust these paths.

```powershell
git clone https://github.com/aryan-astra/BitFly-torrent-stream.git
cd BitFly-torrent-stream
$env:PATH="C:\Qt\Tools\mingw1310_64\bin;C:\Qt\6.8.3\mingw_64\bin;$env:PATH"
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release `
  -DCMAKE_PREFIX_PATH=C:/Qt/6.8.3/mingw_64 `
  -DBITFLY_LIBTORRENT_SOURCE=C:/deps/libtorrent `
  -DBITFLY_BOOST_ROOT=C:/deps/boost_1_86_0 `
  -DOPENSSL_ROOT_DIR=C:/deps/openssl
cmake --build build --parallel 1
ctest --test-dir build --output-on-failure
.\build\BitFly.exe
```

The [build guide](docs/BUILD.md) covers dependency setup and other toolchains.

</details>

[Integrations](docs/INTEGRATIONS.md) · [Architecture](docs/ARCHITECTURE.md) · [Testing](docs/TESTING.md) · [Contributing](CONTRIBUTING.md) · [Release process](docs/RELEASE.md) · [Third-party notices](THIRD_PARTY_NOTICES.md)

The stable x64 and ARM64 release passed hosted build, test and package checks. Local streaming tests have shown intermittent range timeouts; Windows 10, ARM64 playback and a real installer upgrade still need hardware validation. See [validation notes](docs/STATUS.md).

No BitFly account, ads or telemetry. See the [privacy notice](website/privacy.html) for local storage and connections to peers, trackers, search, poster and update services.

Made by [Aryan Shukla](https://github.com/aryan-astra), with C++ and Qt Quick. [MIT licensed](LICENSE); dependency licenses and redistribution notes are in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
