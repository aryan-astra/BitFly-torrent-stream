.pragma library

// Keep the full tag for display and capture season (S01 or 1x) and episode for sorting.
function episodeTag(title) {
    return /(?:s(?:eason)?[ ._-]*(\d{1,3})[ ._-]*e(?:p(?:isode)?)?[ ._-]*|\b(\d{1,2})x)(\d{1,4})(?!\d)/i.exec(title)
}
