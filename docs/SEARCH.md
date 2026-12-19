# Search in BitFly

## Find a title in your browser

In a direct download of BitFly, open **Search**, enter a title and select
**Search on EXT**. This opens [EXT.to](https://ext.to/browse/)
in your default browser. To add a result, copy its magnet link and paste it
in **Library**. Only use content you have permission to access.

**EXT.to may show your query publicly in its recent searches.** Your browser
may also retain the URL. Typing does not send anything. Submitting a browser
search puts only your search terms in the link. Results stay in the browser.
The Microsoft Store edition omits browser search.

## See results inside BitFly

1. Open **Search → Options**. On first use in the Store edition, choose
   **Connect indexer**.
2. Paste the Torznab feed URL from Jackett or Prowlarr and the API key for
   that server. Use HTTPS for a remote server. A server on this PC can use
   HTTP with a loopback address such as `127.0.0.1`.
3. Choose **Save connection**. Enter a title and press **Enter**. Select
   **Add stream** on a result to open it in Library.

With a saved connection, **Enter** in the search field uses your own indexers. On direct
downloads, **Options** also exposes the separate **Search on EXT** action.
Without a saved connection, **Enter** in the search field submits the browser
search. **Ctrl+F** focuses the search field and **Escape** closes options,
cancels a running search or clears the field.

BitFly saves the feed locally and protects its API key with your Windows
account. Leaving the key blank keeps the saved key for the same server.
**Options → Forget connection** removes BitFly’s saved feed and key and clears
the current query and results. It cannot clear browser history or records kept
by a search provider.
