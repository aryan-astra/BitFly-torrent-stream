# BitFly interface design

## Window and navigation

BitFly starts centered on the pointer’s display. It targets 1060 × 700,
caps the initial width and height at 84% and 86% of the available desktop,
and keeps an 800 × 520 minimum. A very small display keeps the title bar
reachable at the top left.

Use the unmodified `qml/assets/bitfly-mark.png` in both themes and in design previews. Keep `packaging/BitFly.ico` as the Windows icon. Never redraw or recolor the logo.

BitFly opens on **Home**. The header puts the original B mark on the left,
five tabs in the center and a light/dark switch on the right. **Ctrl+1**
through **Ctrl+4** select Library, Queue, Search and Settings. Icons have
accessible names. Help opens on hover or keyboard focus and closes with Escape.

## Adding and finding streams

Home and Library share a frosted field at the bottom. It changes width
and slides the controls into place as you switch tabs.

- **Ctrl+L** opens Home and focuses the magnet field. Paste a magnet or
  v1 info hash to submit after validation. Press Enter for typed input,
  use the folder button for a torrent file or press Escape to clear the
  field. Adding a stream takes you to Library.
- **Ctrl+F** opens Library and focuses the title and filename filter.
  Escape clears the filter text. On the [Search](SEARCH.md) tab, **Ctrl+F**
  focuses the search field instead.

## Library

- Active streams show file choice, transfer progress and buffer status.
  Select Play to launch the external player. Adjacent controls pause or
  resume downloads, queue a file, change artwork, open the folder or stop
  the session.
- Filter by **On device** or **Links only** and sort by recency, title or
  size. **Play** reconnects a saved link and downloads missing pieces.
  If no file was selected, BitFly looks for a playable video and prefers
  the main feature over a sample.
- The saved shelf opens as a fan. Scroll, drag, use the arrow keys or select a
  neighboring card to move through it. The fan reuses up to seven cards.
  The grid button switches to a virtualized shelf of 2:3 images. Missing art
  leaves the title visible. Choose local images or video frames from the
  artwork menu. **Find posters** enables [online matching](INTEGRATIONS.md#online-posters).
  **Retry posters** checks for missing images again.

## Queue, Search and Settings

Queue rows support reordering, removal and playback. The next file plays
when the current player closes. [Search](SEARCH.md) supports a connected
Torznab indexer and, outside the Store edition, a separate browser search.

| Settings tab | Controls |
| --- | --- |
| General | Player, download folder, cache limit, video previews, online posters, library and theme sounds, reduced motion |
| Network | Speed limits, peer connections, discovery, port mapping and the separately installed Cloudflare client |
| Advanced | Read-ahead, seeding duration and stream diagnostics |
| Updates | [Update controls](INTEGRATIONS.md#application-updates) for the installed edition |

## Theme and motion

The light and dark themes use the original mark’s graphite and pearl tones.
Leaf green marks controls and selections. A stream of gold and green dots
responds to the pointer. BitFly draws it procedurally.
The navigation bar and bottom field have a matte, frosted finish. Text
and icons stay sharp over the softened background.

The theme switch sends a wave of flipping zeros and ones across the window.
Rose, gold and green dots form each digit. **Reduce motion** changes the
theme immediately.
Turn off **Settings → General → Library & theme sounds** to mute the theme
chime and the tick when moving between cards. Theme, shelf layout and sound
preferences persist in the profile’s `ui.ini`.

See [renderer checks](TESTING.md#renderer-checks) for native launch tests.
The offscreen QML harness checks navigation, magnet validation, theme
switching, scrolling and selection with synthetic fixtures.

## Historical releases

The original v1 design had a sidebar, illustrated navigation, cloud wallpaper
and an expanding cover. The archived 940 × 640 and 150% scale checks in
[STATUS.md](STATUS.md) and [validation/v1](validation/v1) describe that design.

Version 1.0.1 darkened text on cool off-white panels, kept metadata at least
12 px, used 14–15 px body controls and put links on opaque surfaces. The
original B mark and cloud artwork were retained in that release. See the
[archived artwork studies](design-options/README.md).
