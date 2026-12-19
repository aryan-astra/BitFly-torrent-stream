# BitFly interface design

## Window and navigation

BitFly starts centered on the pointer’s display. It targets 1060 × 700,
caps the initial width and height at 84% and 86% of the available desktop,
and keeps an 800 × 520 minimum. A very small display keeps the title bar
reachable at the top left.

Use the unmodified `qml/assets/bitfly-mark.png` in both themes and in design previews. Keep `packaging/BitFly.ico` as the Windows icon. Never redraw or recolor the logo.

The header places the original B mark on the left, four tabs in the center
and the light/dark switch on the right. Ctrl+1 through Ctrl+4 select Library,
Queue, Search and Settings. Segoe UI, rounded controls and a coral accent
carry through both themes. Icons have accessible names. Help opens on hover
or keyboard focus and closes with Escape.

## Library

- Ctrl+L focuses the floating add field. Paste a magnet or v1 info hash
  to submit after validation. Press Enter for typed input, use the folder
  button for a torrent file, or press Escape to collapse the field.
- Active streams show file choice, transfer progress and buffer status.
  Select Play to launch the external player. Adjacent controls pause or
  resume downloads, queue a file, change artwork, open the folder or stop
  the session.
- Ctrl+F finds saved titles or files. Filter by availability and sort by
  recency, title or size. **On device** indicates local data. **Link only**
  offers a fresh download. Clearing downloaded data keeps the saved entry.
- The saved shelf opens as a fan. Scroll, drag, use the arrow keys or select a
  neighboring card to move through it. The fan reuses up to seven cards.
  The grid button switches to a virtualized shelf of 2:3 images. Missing art
  shows a film icon. The artwork menu offers local images, video frames and
  cached posters when available. [Online posters](INTEGRATIONS.md#online-posters)
  require opt-in. BitFly no longer generates replacement covers.

## Queue, Search and Settings

Queue rows support reordering, removal and playback. The next file plays
when the current player closes. [Search](SEARCH.md) supports a connected
Torznab indexer and, outside the Store edition, a separate browser search.

| Settings tab | Controls |
| --- | --- |
| General | Player, download folder, cache limit, video previews, online posters, theme sound and reduced motion |
| Network | Speed limits, peer connections, discovery, port mapping and the separately installed Cloudflare client |
| Advanced | Read-ahead, seeding duration and stream diagnostics |
| Updates | [Update controls](INTEGRATIONS.md#application-updates) for the installed edition |

## Theme and motion

The pointer shifts the sun, moon and distant ridges. Qt Shader Tools compiles
the sky and glass shaders when the app is built. The GPU draws the sky into
one texture capped at 1280 × 800. The navigation bar and magnet field sample
it with curved edges, highlights and refraction. Both controls bend only
their backdrop so text remains sharp. The software path keeps a simpler
gradient, a moving sun or moon and opaque controls.
Changing theme starts a reveal from the switch and can play a synthesized
chime. Theme, shelf layout and sound preferences persist in the profile’s `ui.ini`.
**Reduce motion** disables pointer tracking and skips the animated reveal.
Sound has its own switch.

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
