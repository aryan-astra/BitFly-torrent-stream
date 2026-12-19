# Search in BitFly

## Find something you already have

Press **Ctrl+3** and enter part of a title or filename. Local matches appear
as you type, including saved streams, playable files in active torrents and
queued videos. No indexer is needed and typing sends no query online.
Use **Play** to start a match. **Play queued** takes that item out of the
queue when BitFly accepts it for playback.

If a file is both active and queued, its queue match takes priority. Unrelated
files in the same torrent remain available. With a connected indexer, pressing
**Enter** also searches online. Editing the query hides the previous online
results until the matching query is restored or submitted again.

## Find a title in your browser

In a direct download of BitFly, press **Ctrl+3** to open **Search**, enter a
title and select **Search on EXT**. This button stays beside the search field
even when you have a saved indexer. Results open on
[EXT.to](https://ext.to/browse/) in your default browser. To add a result,
copy its magnet link, return to BitFly and press **Ctrl+L**. Paste the link
in the field at the bottom of **Home**. Only use content you have permission
to access.

**EXT.to may show your query publicly in its recent searches.** Your browser
may also retain the URL. Typing does not send anything. Submitting a browser
search puts only your search terms in the link. Results stay in the browser.
The Microsoft Store edition omits browser search.

## Search an online indexer inside BitFly

1. Open **Search → Options**. On first use in the Store edition, choose
   **Connect indexer**.
2. Paste the Torznab feed URL from Jackett or Prowlarr and the API key for
   that server. Use HTTPS for a remote server. A server on this PC can use
   HTTP with a loopback address such as `127.0.0.1`.
3. Choose **Save connection**. Enter a title and press **Enter**. Select
   **Add stream** on a result to open it in Library.

With a saved connection, **Enter** in the search field uses your own
indexers. A failed search never redirects your query to EXT. Without a
saved connection in a direct build, **Enter** in the search field focuses **Search on EXT**.
Press **Enter** on that button to open the browser.

On Search, **Ctrl+F** focuses the search field and **Escape** closes options,
cancels a running search or clears the field. Elsewhere, **Ctrl+F** opens
the Library filter for saved streams.

BitFly saves the feed locally and protects its API key with your Windows
account. Leaving the key blank keeps the saved key for the same server.
**Options → Forget connection** removes BitFly’s saved feed and key and clears
the current query and results. It cannot clear browser history or records kept
by a search provider.
