# What to build next in BitFly

**Start with offline readiness, subtitle matching and an episode queue.** These three improvements help people finish a video, work with files they already have and fit a small Windows client. None needs a new account or a hosted media catalog.

## Search inside BitFly

The Search field checks local matches as you type. To get online results inside the app, connect an existing [Jackett](https://github.com/Jackett/Jackett#aggregate-indexers) or [Prowlarr](https://github.com/Servarr/Wiki/blob/master/prowlarr/search.md#api-endpoints) Torznab feed in [Search options](SEARCH.md). Submit the query to send it to the connected service. The direct build also offers **Search on EXT** in the browser. I could not verify a supported public EXT search API. The [EXT feedback board](https://ext.to/suggestions/?filter=planned&sort=most-upvoted) lists a request for search feeds.

For people without an indexer, prototype an optional open-film collection using the [Internet Archive search interface](https://archive.org/advancedsearch.php) and [item metadata](https://archive.org/developers/md-read.html). Only show playable options when the item permits distribution and actually provides a compatible torrent. Check download redirects and test playback before offering it by default. This is a proposal.

## Ranked feature ideas

The examples below are product references. The proposed BitFly behavior is future work.

| Priority | Idea | What a user would see | First test |
| --- | --- | --- | --- |
| 1 | **Ready offline** | Separate incomplete local files from verified videos. Offer **Finish for offline** for the chosen file and show remaining space needed. [Stremio offline library](https://blog.stremio.com/stremio-tech-update-94-stremio-desktop-and-stremio-web-update/) | Disconnect the network. A complete video plays and seeks. A partial one lists missing data. |
| 2 | **Automatic subtitles** | Pair .srt and .vtt files with the right episode. Remember language locally. [WebTorrent subtitles](https://github.com/webtorrent/webtorrent-desktop/blob/master/CHANGELOG.md) and [Stremio language preferences](https://blog.stremio.com/stremio-tech-update-85-stremio-desktop-and-stremio-web-update/) | Play episode 2 in a folder with similarly named episodes and two languages. Never load episode 20's track. |
| 3 | **Play the rest of this season** | Queue the next numbered episodes, skip samples and extras, and offer a cancellable countdown after playback ends. [Stremio Play Next](https://blog.stremio.com/stremio-desktop-adds-play-next-button/) and [Plex post-play](https://support.plex.tv/articles/202605013-play-queue-post-play-screen/) | Put episode 2 before 10. Closing the player early must stop automatic advancement. Where end detection is unavailable, ask before advancing. |
| 4 | **Playback health** | Show whether the next stretch of video is buffered, downloading or waiting for pieces. Give a time estimate only when playback position and bitrate are known. [BiglyBT availability](https://github.com/BiglySoftware/BiglyBT/wiki/Vocabulary#availability) | A gap near the playhead must override an optimistic overall download percentage. |
| 5 | **Multiple search sources** | Save several feeds. Show the first responses immediately, group duplicate hashes, and keep the source on each result. [qBittorrent search](https://www.qbittorrent.org/index.html) and [Jackett feed guidance](https://github.com/Jackett/Jackett#aggregate-indexers) | One slow or unavailable provider must not block the others. Never pass a key to another origin. |
| 6 | **Saved result filters** | Save preferences such as 1080p, under 4 GB, exclude HDR. Mark unknown values explicitly. [Stremio stream filters](https://blog.stremio.com/black-friday-deal-and-new-free-features/) | Reapply a filter to existing results without a second network request. |
| 7 | **Continue watching across players** | Extend VLC resume to mpv using its [local IPC interface](https://mpv.io/manual/stable/#json-ipc). Show remaining time in the Library. | Switch players and resume the same video after its stream address changes. |
| 8 | **Travel queue** | Offer to keep just the next two selected episodes ready offline, with an estimated space cost. [Plex desktop download rules](https://support.plex.tv/articles/downloads-on-desktop/) | A low disk condition must pause new downloads and preserve all existing files. |
| 9 | **Hotspot mode** | Set a daily transfer budget, including uploads. Show remaining data and offer an explicit override. [BiglyBT network limits](https://github.com/BiglySoftware/BiglyBT/wiki/Speed-Limit-Scheduler#network-limits) | Include background transfers and persist usage across restarts. |
| 10 | **Drag to play** | Drop a .torrent file onto Home and see the same validation and file picker as opening it from the folder button. [WebTorrent Desktop](https://webtorrent.io/desktop/) | Reject unrelated file types without creating a download folder. |
| 11 | **Follow a series** | Save a feed rule that lists matching new episodes for review. Keep automatic downloads off by default. [qBittorrent RSS filters](https://www.qbittorrent.org/index.html) | Repeated feed refreshes must not duplicate the same release. |
| 12 | **Cast to a TV** | Pair one device and stop sharing as soon as the session ends. [WebTorrent casting](https://webtorrent.io/desktop/) | Keep the current playback server on loopback. Test an isolated, time-limited receiver session before enabling network access. |

## A small first release

Start with **Ready offline**. BitFly already distinguishes saved links from local data, but a partially filled file can exist on disk. Track completion for the selected file, recheck it after restart and show a clear recovery action when verification fails. Keep the existing Library filters and add **Ready offline** beside them. Test complete, interrupted and externally removed files before adding the travel queue.
