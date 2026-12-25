# BitFly in two minutes

[Watch the film](https://aryan-astra.github.io/BitFly-torrent-stream/watch.html) · [1080p MP4](../../website/assets/BitFly.mp4) · [Windows downloads](https://github.com/aryan-astra/BitFly-torrent-stream/releases/latest)

This is a tour of the development build. The native Qt screens use demo data, including the library, progress, settings and search results. The magnet field, queue movements and playback diagrams are animated illustrations. The single-film magnet and the multi-film collection are separate examples. No live swarm, actual download speeds or active user library appear in the film.

## Transcript

An original instrumental score plays throughout. Short sounds from BitFly mark confirmations, changes of selection and the two theme transitions. There is no spoken narration.

| Time | On screen |
| --- | --- |
| 0:00 | “Why wait for 100%?” A progress bar folds into the BitFly introduction. Stream torrents on Windows. |
| 0:10 | On Home, paste a magnet link or open a torrent file. The example is *Big Buck Bunny*. |
| 0:18 | In a collection, select one video or set a play order. **Play now** starts the first selection and queues the others. |
| 0:26 | The film starts before the whole download finishes. Install VLC, mpv, MPC-HC or MPC-BE separately. |
| 0:32 | The playhead jumps. BitFly requests the pieces around the new position first. Playback depends on peers. |
| 0:41 | Home switches from dark to light and back with the native theme animation. |
| 0:49 | Illustrated posters fan out into Library. VLC can resume where you stopped when BitFly stays open during playback. |
| 0:57 | In Queue, use **Alt + ↑** or **Alt + ↓** to move a title. |
| 1:04 | Search local titles or connect your own Jackett or Prowlarr indexers. |
| 1:10 | Use **CC** to attach a subtitle file or search online by title and language. |
| 1:17 | In General, choose a preferred language. You can opt in to online lookup when no track is detected. |
| 1:23 | Short on disk space? Enable **Storage Saver** before adding a new stream. |
| 1:27 | The moving buffer keeps recent pieces in memory. Older pieces drop out. Rewinding may require another download. This mode does not keep an offline video. |
| 1:35 | General sets the player and folder. Network controls speeds and discovery. Advanced manages read-ahead, seeding and diagnostics. |
| 1:43 | Velopack installations check at launch. Choose when to download and restart. Smaller updates are used when available. Portable ZIPs require manual replacement. The first upgrade from 1.0.4 to Velopack requires a new installer. |
| 1:50 | *Big Buck Bunny* returns for the film credit. |
| 1:54 | [Download the stable build for Windows](https://aryan-astra.github.io/BitFly-torrent-stream/). Choose an installer or ZIP for x64 or ARM64. The **Donate** button leads to [Buy Me a Coffee](https://buymeacoffee.com/ryanlovescaffeine). |

## Render locally

Use Node.js with npm and FFmpeg on PATH. Run these commands in `video/walkthrough`.

```sh
npm ci
npm run check
npm run poster
npm run render
```

For Studio, run `npm run dev -- --no-open` and open its local URL. The media preparation step copies the mark, UI sounds and preview screenshots from the repository and pre-decodes the short 30 fps inserts into ignored frames. Remotion renders 3,600 frames at 1920 × 1080, with stereo AAC, into `out/BitFly.mp4`. The web copy uses H.264 with the MP4 index at the front for streaming.

## Sources and credits

- [Big Buck Bunny](https://peach.blender.org/about/) — (c) copyright 2008, Blender Foundation / www.bigbuckbunny.org. [CC BY 3.0](https://creativecommons.org/licenses/by/3.0/). The [source video](https://ftp.itec.aau.at/datasets/DASHDataset2014/BigBuckBunny/4sec/BigBuckBunny_4s_simple_2014_05_09.mpd) was excerpted, muted and converted to 30 fps. The walkthrough overlays titles and transitions. The excerpts retain their original license. [Example torrent](https://webtorrent.io/torrents/big-buck-bunny.torrent).
- [BitFly interface](../../docs/screenshots/preview), original poster illustrations, the app's mark and [native interaction sounds](../../sounds). The Home sequence was captured from Qt Quick.
- Original instrumental generated for this walkthrough with OpenAI Sound. No audio from the example movie is included.
- DM Sans and Newsreader are supplied by Fontsource under the SIL Open Font License.
