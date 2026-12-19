# Search, posters, Cloudflare, and updates

Search and Cloudflare use Qt's network and process APIs. Direct installations
use Velopack's native update library. See [validation notes](STATUS.md).

## Torrent search

See [Search in BitFly](SEARCH.md) for setup and keyboard controls. Direct
downloads offer **Search on EXT**. Submitting sends the query in a browser
URL. EXT.to may display it publicly and the browser may retain it. Results
stay in the browser. The Store edition omits this option.

In-app search uses a configured Torznab feed. The aggregator chooses which
indexers to query. BitFly strips `apikey` parameters from the saved URL and
protects the key with Windows account DPAPI. A blank key preserves the saved
key only for the same scheme, host and effective port. Changing origins or
forgetting the connection disables fallback to `BITFLY_SEARCH_API_KEY`.

- Jackett: copy a Torznab feed URL from its dashboard. Its aggregate feed can
  search configured indexers; individual feeds also work.
- Prowlarr: use an indexer's Torznab feed URL, not the REST `/api/v1/search`
  endpoint. The service implements Torznab, not Prowlarr's JSON API.
- Local HTTP is accepted only for `localhost` or a loopback IP. Remote feeds
  require HTTPS. Credentials in URL user-info are rejected. API keys are sent
  only to the configured origin and are never logged by the service.
- Results are capped at 100 and 2 MiB. Queries time out after 30 seconds. DTDs,
  invalid feeds, and external download redirects are rejected.
- Valid magnets go directly to the existing torrent engine. Torrent metadata
  may be downloaded from the configured origin, capped at 8 MiB, and saved in an
  owned temporary directory. The engine still validates the torrent itself.
- No executable third-party search plugins are loaded into BitFly. Search is
  optional: magnet and `.torrent` input remain available without an aggregator.

Sources: [Jackett API](https://github.com/Jackett/Jackett/wiki/Jackett-API),
[Jackett project and query syntax](https://github.com/Jackett/Jackett),
[Prowlarr search documentation](https://wiki.servarr.com/en/prowlarr/search).

## Online posters

The development build automatically looks for missing posters when it loads
saved videos at startup and as new videos appear. BitFly skips entries with
a local cover or cached poster. It can send a title before playback starts.
There is no opt-in prompt or off switch. Switching the Library
to names or frames changes only the display. Version 1.0.4 predates this service.

`PosterService` sends a cleaned title to [FreeAPI.pro](https://freeapi.pro/movies)
over HTTPS at `/api/msearch`. The only query parameter is `q`. For example,
`Night.Train.2023.1080p.mkv` becomes `Night Train`. The parser rejects recognized
paths, magnets and identifiers. A title can still contain private information.
See the [privacy notice](../website/privacy.html).

BitFly checks the normalized title, year when known and series hints locally.
For a match it requests the image from Amazon. BitFly accepts only HTTPS
JPEGs under `m.media-amazon.com/images/M/`, ignores
playback links and rejects redirects. Requests time out after 15 seconds.
BitFly can retry a temporary failure once, waiting a minute if rate limited.
Metadata is limited to 256 KiB and images to 8 MiB. A worker scales portrait
images to fit 720 × 1080. Cached posters remain available offline. Removing a
library entry cancels its pending work and deletes its cached artwork.

## Cloudflare client

The integration is off by default. Enable **Settings → Network → Cloudflare One
Client** to check status and use the controls. Turning it off leaves any
existing device connection alone.

`NetworkAssistant` bridges an independently installed official Windows client.
It locates `warp-cli.exe` in the standard Cloudflare Program Files directory,
reads status asynchronously, and exposes explicit connect/disconnect and mode
actions. It never registers a device, accepts terms, changes mode, or connects
merely because BitFly starts. These commands affect the device's networking,
not only BitFly; organization policies can prohibit them.

The local installed client's `--help` and `mode --help` were inspected on
2026-10-26. Its accepted modes are `doh`, `dot`, `warp`, `warp+doh`, `warp+dot`,
`tunnel_only`, and `proxy`. Invalid strings never reach the process. Processes
have a 10-second timeout and bounded output; no shell is invoked. The only live
command used during development was read-only `status`, which reported an
existing healthy connection. No connect/disconnect/mode change was tested on
the developer's active connection.

DNS-only mode encrypts DNS requests; it does not tunnel torrent traffic. Traffic
modes route traffic according to the client's configuration and policies. They
do not guarantee higher torrent speeds. A proxy mode also requires the torrent
client to use that proxy; selecting it alone does not route BitFly's traffic.

The Cloudflare binary is not bundled. Its published application terms grant a
personal, non-transferable use license and reserve rights outside that grant;
they do not establish permission for BitFly to redistribute the client. The app instead
opens Cloudflare's official download/setup page, or its installed GUI for
registration and policy settings. A separate installed service also has its own
RAM/disk usage, which must not be excluded from claims about a bundled product.

Sources: [official client architecture and CLI](https://developers.cloudflare.com/cloudflare-one/team-and-resources/devices/cloudflare-one-client/),
[official Windows setup](https://developers.cloudflare.com/warp-client/get-started/windows/),
[mode descriptions](https://developers.cloudflare.com/warp-client/warp-modes/),
[official releases](https://developers.cloudflare.com/cloudflare-one/team-and-resources/devices/cloudflare-one-client/download/),
[application terms, sections 2–3](https://www.cloudflare.com/application/terms/).

## Application updates

| Installation | How to update |
| --- | --- |
| Direct Velopack install | BitFly checks for a stable release on startup. Download it, then choose **Install and restart**. |
| Microsoft Store | Use the Store's update controls. BitFly disables its direct updater for packaged copies. |
| Portable ZIP | Close BitFly and replace the extracted application folder with the new version. |

Direct builds enable `BITFLY_VELOPACK`. Startup initializes the native SDK
before Qt processes arguments and disables [automatic application of pending updates](https://docs.velopack.io/integrating/overview).
The update service recognizes the installed layout and checks its package ID,
installed version and portable status. A diagnostic data directory disables
update checks. Reopening BitFly leaves a downloaded update pending.

### Checks and downloads

On startup and on request, a worker thread checks the project's [GitHub releases](https://github.com/aryan-astra/BitFly-torrent-stream/releases)
through Velopack's [GitHub source](https://docs.velopack.io/integrating/update-sources).
The service runs one operation at a time. Before downloading, it requires the
`BitFly.Desktop` package ID, a newer stable version, the matching `win-x64` or
`win-arm64` channel, an exact full or delta filename, a positive advertised
size up to 256 MiB per package and a SHA-256 digest. A delta chain must increase
in version and reach the target in at most ten steps.

The user starts the download explicitly. The [native updater](https://docs.velopack.io/reference/cpp/UpdateManager)
can use [deltas](https://docs.velopack.io/packaging/deltas) or download the full
package. This step can also refresh `Update.exe`.

For full downloads, BitFly checks the package size and SHA-256 against the
release metadata. When Velopack prepares a delta chain, its native patcher
can recompress the rebuilt archive, changing the archive's digest. After a
fresh reconstruction, BitFly checks the pending package's identity and size
and records its local SHA-256 in memory. A later process can only reuse a
package matching the published full digest. Otherwise a new download request
replaces the stale archive with a full package.

Before **Install and restart**, BitFly checks the package again
and compares the updater's current SHA-256 digest with the one recorded when
the package became ready. A change blocks installation. When the checks pass,
BitFly asks the updater to wait for process exit, quits normally to persist
sessions, and lets Velopack apply the package and relaunch the application.

These checks depend on the release feed and its package metadata. They detect
local changes after download. They cannot independently authenticate the
publisher if the release account or feed is compromised.

## Validation

`services_tests` covers offline update modes, channel and version checks,
package filenames, invalid digests and local tampering. With
`BITFLY_VELOPACK=ON`, it also exercises the native SDK against an isolated
file feed. These tests leave the installed application and host network
settings untouched. A real upgrade still needs a separate installation test.

Search tests cover feed limits, DTD rejection, parsing, a local HTTP search,
encoded queries, magnet activation, redirects and cancellation. Network tests
cover the CLI mode allowlist. The earlier Windows 11 validation exercised
read-only Cloudflare help and status commands. Connection changes remain
untested on that network.
