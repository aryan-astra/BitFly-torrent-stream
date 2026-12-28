# <img src="qml/assets/bitfly-mark.png" width="34" height="34" alt=""> BitFly

**Press play before the download is done.**

BitFly is an open-source torrent streaming app for Windows. Paste a magnet link or open a `.torrent` file, choose a video, and watch in VLC, mpv, MPC-HC or MPC-BE while BitFly downloads the rest.

**[Download for Windows x64](https://github.com/aryan-astra/BitFly-torrent-stream/releases/latest/download/BitFly.Desktop-win-x64-Setup.exe)** · [ARM64 and portable](#get-bitfly) · [Screenshots](#screenshots) · [Watch the film](https://bitfly.pages.dev/#cinema)

**New in [1.0.5](CHANGELOG.md)** · Pick just the episodes you want, reorder playback and jump ahead without waiting for the intervening pieces. Storage Saver keeps video in a rolling memory buffer. Attach a subtitle file or look for missing subtitles by language.

[Project website](https://bitfly.pages.dev/) · [Guía en español](https://bitfly.pages.dev/es/) · [Guia em português](https://bitfly.pages.dev/pt-br/)

[![Stable release](https://img.shields.io/github/v/release/aryan-astra/BitFly-torrent-stream?label=stable&style=flat-square&color=303033)](https://github.com/aryan-astra/BitFly-torrent-stream/releases/latest) [![Windows builds](https://github.com/aryan-astra/BitFly-torrent-stream/actions/workflows/windows.yml/badge.svg)](https://github.com/aryan-astra/BitFly-torrent-stream/actions/workflows/windows.yml) [![Windows x64 and ARM64](https://img.shields.io/badge/Windows-x64%20%7C%20ARM64-38383b?style=flat-square)](https://github.com/aryan-astra/BitFly-torrent-stream/releases/latest) [![MIT license](https://img.shields.io/badge/license-MIT-303033?style=flat-square)](LICENSE)

## Get BitFly

**[BitFly 1.0.5 release notes](https://github.com/aryan-astra/BitFly-torrent-stream/releases/tag/v1.0.5)**

| Windows PC | Installer | Portable ZIP | SHA-256 |
| --- | --- | --- | --- |
| **x64** · Intel / AMD | [Download](https://github.com/aryan-astra/BitFly-torrent-stream/releases/download/v1.0.5/BitFly.Desktop-win-x64-Setup.exe) | [Download](https://github.com/aryan-astra/BitFly-torrent-stream/releases/download/v1.0.5/BitFly-1.0.5-windows-x64.zip) | [Checksum](https://github.com/aryan-astra/BitFly-torrent-stream/releases/download/v1.0.5/BitFly-1.0.5-windows-x64-SHA256SUMS.txt) |
| **ARM64** · Windows on Arm | [Download](https://github.com/aryan-astra/BitFly-torrent-stream/releases/download/v1.0.5/BitFly.Desktop-win-arm64-Setup.exe) | [Download](https://github.com/aryan-astra/BitFly-torrent-stream/releases/download/v1.0.5/BitFly-1.0.5-windows-arm64.zip) | [Checksum](https://github.com/aryan-astra/BitFly-torrent-stream/releases/download/v1.0.5/BitFly-1.0.5-windows-arm64-SHA256SUMS.txt) |

Choose the **installer** for per-user installation and future Velopack updates. BitFly checks at startup and waits for you to approve installation. For a **portable** copy, extract the matching ZIP into a fresh folder and run `BitFly.exe`. Both editions keep settings and library data in your Windows profile.

**Upgrading from 1.0.4 or earlier?** Close BitFly and uninstall the old application once. Keep your data and downloads. Run the new installer. Portable users can use a new ZIP without installing anything.

Windows may warn about an unknown publisher. The installers do not have an Authenticode signature. Check your download against the SHA-256 manifest below.

Requires **Windows 10 1809+ on x64, or Windows 11 on x64 / ARM64**, and an installed media player. VLC 3.x is recommended and is required for video-frame previews. Players are installed separately.

<details>
<summary>Verify a download's SHA-256</summary>

Download the matching checksum file and compare its value with the hash PowerShell reports.

```powershell
Get-FileHash .\BitFly-1.0.5-windows-x64.zip -Algorithm SHA256
Get-Content .\BitFly-1.0.5-windows-x64-SHA256SUMS.txt
```

</details>

## Screenshots

These BitFly 1.0.5 screenshots use demo data and original cover illustrations. Select any image to enlarge it.

| Home | Choose files |
| --- | --- |
| [![Home with the magnet input](docs/screenshots/preview/dark.png)](docs/screenshots/preview/dark.png) | [![Choose files and set their play order](docs/screenshots/preview/files.png)](docs/screenshots/preview/files.png) |
| **Library** | **Active sessions** |
| [![Browse saved streams by poster](docs/screenshots/preview/library.png)](docs/screenshots/preview/library.png) | [![Check download progress and playback buffers](docs/screenshots/preview/sessions.png)](docs/screenshots/preview/sessions.png) |
| **Subtitles** | **Settings** |
| [![Attach a subtitle file or search by language](docs/screenshots/preview/subtitles.png)](docs/screenshots/preview/subtitles.png) | [![Choose a player, download folder and storage mode](docs/screenshots/preview/general.png)](docs/screenshots/preview/general.png) |
| **Installer updates** | **Portable updates** |
| [![Check for updates in the installed app](docs/screenshots/preview/updates.png)](docs/screenshots/preview/updates.png) | [![Download a new ZIP for a portable copy](docs/screenshots/preview/portable.png)](docs/screenshots/preview/portable.png) |

## Start a stream

**BitFly automatically sends cleaned video titles to FreeAPI.pro** to find missing posters at startup and when you add videos. Matching images come from Amazon. This can reveal what you watch, even before playback. There is no off switch. See the [privacy notice](website/privacy.html).

1. Press **Ctrl+L** to focus the input on **Home**. Paste a magnet link or use the folder button to open a `.torrent` file.
2. For multiple videos, **Choose files** opens before media downloads start. Use **Ctrl+F** to find a file and the arrows to arrange your selections.
3. **Play now** starts the first selection and queues the rest. **Add to queue** saves the order for later. A single video starts buffering automatically. Press **Play** on its Library card when ready.

BitFly supports **v1, v2 and hybrid torrents**. Seeking moves download priority to the new playback position. Playback still depends on available peers. A piece that crosses a file boundary can include part of an adjacent file.

## Library and playback

Use **Ctrl+1** through **Ctrl+4** for Library, Queue, Search and Settings. The sun and moon switch changes the theme. **Settings → General → Reduce motion** skips the transition.

- **Active sessions.** Check progress and buffer status, reopen the file picker or launch your player.
- **Subtitles.** Choose **CC** beside the current video to attach an SRT, VTT, ASS or SSA file. You can also search by title and language, then select a release to download and attach it. VLC can load the file while playing. Other supported players use it at launch.
- **Saved streams.** Browse cards with the arrow keys or switch to the grid. Press **Play** on a saved link to reconnect and download missing pieces.
- **Find a stream.** In Library, press **Ctrl+F** to search by title or filename. Narrow the list to **On device** or **Links only**, or sort by date, title or size.
- **Search across BitFly.** Press **Ctrl+3** to find saved streams, active videos and queued items together. For online results, [connect Jackett or Prowlarr](docs/SEARCH.md). Direct builds also offer **Search on EXT**, which opens your browser and may expose your query publicly.
- **Resume in VLC.** Keep BitFly open while you watch. It saves your position locally and resumes the file even if its stream URL changes. Only VLC supports position tracking.
- **Artwork.** Switch between **Posters**, **Names** and **Frames** for the whole saved library. Use the image button to choose a local cover or capture a frame from an active video with VLC. Changing views leaves [automatic poster searches](docs/INTEGRATIONS.md#online-posters) running.
- **Queue.** Move a focused entry with **Alt+↑** or **Alt+↓**. The order survives a restart. A normal player exit can advance the queue, even when you closed the player manually.

## Make it yours

| In Settings | What it does |
| --- | --- |
| **General → Media player** | Click **Choose player…** and select a detected player or **Browse…** for a trusted local `.exe` that accepts an HTTP stream URL. This sets the default for BitFly only. Windows file associations stay unchanged. |
| **General → Download folder** | Choose where new sessions save files. Existing downloads stay in place. |
| **General → Storage Saver** | Keep new streams in a limited memory buffer. Older pieces drop out as you watch, so rewinding may require peers and more data. |
| **General → Find missing subtitles** | Off by default. When enabled, BitFly sends the title, language and any episode details to [TheSubtitleDB](https://github.com/thesubtitledb/subtitledb-integrations) if no track is detected. It waits 24 hours after a miss before trying again automatically. |
| **Network** | Adjust bandwidth, peer limits and discovery. New profiles start with unlimited downloads, a 256 KiB/s upload limit and 100–400 peer slots based on CPU capacity. |
| **Network → Cloudflare One Client** | Turn on controls for a separately installed client. The integration starts off. Turning it off leaves any existing connection alone. |
| **Advanced** | Adjust read-ahead (256 MiB by default), choose a seeding duration after playback (off by default) or inspect stream details. BitTorrent can still upload pieces during downloads. |
| **Updates** | The first Velopack release requires a [one-time manual installation](docs/RELEASE.md) for users on v1.0.4 or earlier. After that, the installer version checks at startup. The Store manages [Store builds](docs/STORE.md). |

<details>
<summary>Can I stream without keeping a video on disk?</summary>

Yes. Enable **Storage Saver** before adding a stream. You won’t have an offline copy. BitFly still saves session details, artwork and playback progress.

Existing downloads stay on disk. To reclaim space, stop the session and choose **Delete files only** on its saved Library entry. This keeps the link and artwork. **Delete stream and files** removes the entry too.

</details>

## For developers

**C++20 · Qt 6.8.3 / Qt Quick · libtorrent 2.0.11 · Boost · OpenSSL · SQLite · Velopack**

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

The local Windows 11 x64 suite covers 18 test groups, including VLC playback, seeking, storage limits and recovery. Windows 10, playback on a physical ARM64 PC and an upgrade between two public Velopack releases still need validation. See [validation notes](docs/STATUS.md).

No BitFly account, ads or telemetry. See the [privacy notice](website/privacy.html) for local storage and connections to peers, trackers, search, poster and update services.

## Credits and support

Made by [Aryan Shukla](https://github.com/aryan-astra) · [MIT license](LICENSE) · [Donate via Buy Me a Coffee](https://buymeacoffee.com/ryanlovescaffeine)
