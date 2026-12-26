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
accessible names. Settings help opens on hover or keyboard focus and closes
with Escape. Tooltips fit short hints closely and wrap longer text at 248 px.

## Adding and finding streams

Home starts with a compact, pill-shaped magnet field at the bottom. Hover,
tap or focus it to reveal the full input and folder button. It keeps typed
text and validation errors visible when the pointer leaves. In Library the
same area becomes a filter.

- **Ctrl+L** opens Home and focuses the magnet field. Paste a magnet or
  v1 info hash to submit after validation. Press Enter for typed input,
  use the folder button for a torrent file or press Escape to clear the
  field. Adding a stream takes you to Library.
- **Ctrl+F** opens Library and focuses the title and filename filter.
  Escape clears the filter text. On the [Search](SEARCH.md) tab, **Ctrl+F**
  focuses the search field instead.

## Library

- The **Choose files** panel lists playable files and their sizes on the left and the chosen order on the right. Search and season filters keep the current selection. Season, episode and extra labels are inferred from filenames. Samples and extras stay individually selectable.
- Active streams show file choice, transfer progress and buffer status.
  Select Play to launch the external player. Adjacent controls pause or
  resume downloads, queue a file, change artwork, open the folder or stop
  the session.
- Filter by **On device** or **Links only** and sort by recency, title or
  size. **Play** reconnects a saved link and downloads missing pieces.
  If the link has several playable files and no saved selection, BitFly asks which to play.
- The saved shelf opens as a fan. Scroll, drag, use the arrow keys or select a
  neighboring card to move through it. The fan reuses up to seven cards.
  The grid button switches to a virtualized shelf.
- Both layouts share the artwork selector. **Posters** shows portrait covers,
  preferring a custom image to a downloaded poster. **Names** hides images.
  **Frames** shows landscape VLC captures and labels missing ones **No frame
  yet**. The image menu lets you choose a local cover or capture a frame from
  an active video. Switching views leaves [automatic poster searches](INTEGRATIONS.md#online-posters)
  running in the background.

## Queue, Search and Settings

Queue rows support reordering, removal and playback. The next file plays
when the current player closes. [Search](SEARCH.md) matches the library,
active files and queue locally. Submitting a query searches the connected
Torznab feed. Direct builds also offer a separate browser search.

| Settings tab | Controls |
| --- | --- |
| General | Default player for BitFly, download folder, video previews and reduced motion. Storage use is shown and the cache is managed automatically. |
| Network | Speed limits, peer connections, discovery, port mapping and optional Cloudflare One Client controls (off by default) |
| Advanced | Read-ahead (256 MiB by default), seeding after playback (off by default) and stream diagnostics |
| Updates | [Update controls](INTEGRATIONS.md#application-updates) for the installed edition |

**Choose player…** opens **Default player for BitFly**. Select a detected
desktop player or **Browse…** to choose a trusted local `.exe` that accepts
an HTTP URL. Windows file associations stay unchanged.

## Theme and motion

The interface uses neutral tones with a near-black or white background.
Windows uses the same color for the title bar where supported. High contrast
mode keeps the system caption colors.

On Home, upright digits flow in from the left, meet the original mark and
emerge as a single straight beam. The digits, strands and beam are blue on
the light background and white on the dark background. The pointer bends only the
incoming digits. The GPU
animation pauses when the window loses focus or Home is hidden. Software
rendering redraws the artwork only when its geometry, theme or pointer input
changes. The navigation bar and bottom field keep a matte, frosted finish.

The dark surface expands from the outline of the mark. Switching back to
light expands a glow from the beam. A second press reverses the transition.
Library navigation requests a soft directional tap when a wheel gesture starts.
Fast scrolling keeps only the latest direction pending, with at least 50 ms
between taps. Buttons, notifications and theme changes have independent voices.
Windows mixes the preloaded clips through XAudio2 on the default output. After
an idle period, returning to the window prepares the device silently. The
external player handles all movie audio. The profile’s `ui.ini`
remembers the theme, shelf layout and artwork view.

Settings uses the same short transition as the other pages. Updates shows the
installed version and only animates progress while the updater is working.
Expand **Changelog** to read the bundled notes offline. Scroll with the wheel,
touch or the Page Up and Page Down keys. Home and End jump to either end.
**Reduce motion** opens pages and switches themes immediately while keeping sound feedback.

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
