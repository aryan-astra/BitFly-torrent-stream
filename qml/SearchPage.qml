pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: root
    required property var controller
    property bool shortcutsEnabled: true
    readonly property bool store: controller.updateMode === "store"
    readonly property bool connected: controller.searchFeed.length > 0
    readonly property string term: query.text.trim()
    readonly property string needle: term.length <= 300 ? term.toLowerCase() : ""
    readonly property bool canSearch: !controller.searchBusy && needle.length > 0
    property string submittedTerm: ""
    property bool showLibraryWhenReady: false
    readonly property bool currentSearch: connected && term.length > 0 && term === submittedTerm
    readonly property string webHint: "EXT.to opens in your browser and may display your search publicly."
    readonly property string localStatus: results.localCount === 0 ? "No local matches"
        : results.localCount === 1 ? "1 local match" : results.localCount + " local matches"
    readonly property string status: term.length > 300 ? "Use 300 characters or fewer."
        : browserFailed && !store ? "Couldn’t open your browser. Check your default browser settings."
        : configuring && connectionError ? connectionError
        : !needle ? ""
        : localStatus + (currentSearch && controller.searchMessage ? "   ·   Indexers · " + controller.searchMessage : "")
    property string connectionError: ""
    property bool configuring: false
    property bool browserFailed: false
    signal streamChosen()

    function matches(name, file) {
        return (name || "").toLowerCase().includes(needle) || (file || "").toLowerCase().includes(needle)
    }

    // Keep the original queue position and torrent file index when filtering.
    property var liveMatches: []
    function refreshLiveMatches() {
        if (!visible || !needle) return
        const rows = []
        const seen = new Set()
        const queue = controller.queue
        for (let i = 0; i < queue.length; ++i) {
            const entry = queue[i]
            const title = entry.name || entry.title || entry.fileName
            const file = entry.fileName || entry.media || title
            const selection = entry.id + ":" + entry.fileIndex
            if (!entry.id || entry.fileIndex === undefined || entry.fileIndex < 0
                    || seen.has(selection) || !matches(title, file))
                continue
            seen.add(selection)
            rows.push({ id: entry.id, fileIndex: entry.fileIndex, queueIndex: i,
                        title, file, source: "Queue · " + (i + 1) })
        }
        for (const session of controller.sessions) {
            for (const file of session.files || []) {
                const selection = session.id + ":" + file.index
                if (!session.id || !file.playable || file.index === undefined || file.index < 0
                        || seen.has(selection) || !matches(session.name, file.name))
                    continue
                seen.add(selection)
                rows.push({ id: session.id, fileIndex: file.index, title: file.name,
                            file: session.name, source: "Active" })
            }
        }
        // Transfer progress changes frequently. Only re-filter the library when matches change.
        if (rows.length !== liveMatches.length || rows.some((row, i) =>
                row.id !== liveMatches[i].id || row.fileIndex !== liveMatches[i].fileIndex
                || row.queueIndex !== liveMatches[i].queueIndex || row.title !== liveMatches[i].title
                || row.file !== liveMatches[i].file))
            liveMatches = rows
    }
    onNeedleChanged: refreshLiveMatches()
    onVisibleChanged: {
        if (!visible) showLibraryWhenReady = false
        refreshLiveMatches()
    }
    Connections {
        target: root.controller
        enabled: root.visible && root.needle.length > 0
        function onChanged() { root.refreshLiveMatches() }
        function onSearchResultReady() {
            if (!root.showLibraryWhenReady) return
            root.showLibraryWhenReady = false
            Theme.playSound("confirm")
            root.streamChosen()
        }
    }

    readonly property var localMatches: {
        if (!needle) return []
        const rows = liveMatches.slice()
        const queuedFiles = new Set()
        for (const row of liveMatches)
            if (row.queueIndex !== undefined) queuedFiles.add(row.id + ":" + row.file)
        for (const entry of controller.savedStreams) {
            const file = entry.fileName || entry.media
            const title = entry.name || entry.title || file
            if (entry.id && matches(title, file) && !queuedFiles.has(entry.id + ":" + file))
                rows.push({ id: entry.id, title, file, source: "Library" })
        }
        return rows
    }

    function playMatch(row) {
        if (row.queueIndex !== undefined) {
            const queued = controller.queue[row.queueIndex]
            if (!queued || queued.id !== row.id || queued.fileIndex !== row.fileIndex) return
            controller.playQueued(row.queueIndex)
        } else if (row.fileIndex !== undefined) {
            controller.play(row.id, row.fileIndex)
        } else {
            controller.relaunch(row.id)
        }
        Theme.playSound("press")
        streamChosen()
    }

    function focusSearch() {
        query.forceActiveFocus()
        query.selectAll()
    }

    function toggleOptions() {
        browserFailed = false
        connectionError = ""
        configuring = !configuring
        if (configuring) feed.forceActiveFocus()
        else focusSearch()
    }

    Shortcut {
        sequence: "Ctrl+F"
        enabled: root.visible && root.shortcutsEnabled
        onActivated: root.focusSearch()
    }
    Keys.onEscapePressed: {
        if (root.configuring) root.toggleOptions()
        else if (root.controller.searchBusy) root.controller.cancelSearch()
        else query.clear()
    }

    component SearchField: TextField {
        id: field
        implicitHeight: 38
        selectByMouse: true
        font.family: Theme.fontFamily
        font.pixelSize: 14
        color: Theme.ink
        placeholderTextColor: Theme.faint
        leftPadding: 12
        rightPadding: 12
        background: Rectangle {
            radius: Theme.radiusSmall
            color: Theme.surface
            border.width: field.activeFocus ? 2 : 1
            border.color: field.activeFocus ? Theme.accent : Theme.line
        }
    }

    ColumnLayout {
        anchors.horizontalCenter: parent.horizontalCenter
        width: Math.min(root.width - 60, root.connected ? root.width : 740)
        y: 8
        height: root.height - 28
        spacing: 12

        Rectangle {
            Layout.fillWidth: true
            implicitHeight: 58
            radius: Theme.radiusLarge
            color: Theme.panel
            border.color: query.activeFocus ? Theme.accent : Theme.edge
            border.width: query.activeFocus ? 2 : 1
            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 17
                anchors.rightMargin: 10
                spacing: 8
                NavIcon {
                    name: "search"
                    color: query.activeFocus ? Theme.accent : Theme.faint
                }
                SearchField {
                    id: query
                    objectName: "torrentSearchInput"
                    Layout.fillWidth: true
                    Layout.minimumWidth: 95
                    placeholderText: "Search library, active files and queue…"
                    focus: true
                    font.pixelSize: 16
                    leftPadding: 3
                    rightPadding: 3
                    background: null
                    Accessible.name: "Search by title or filename"
                    Accessible.description: root.connected ? "Press Enter to search your indexers."
                                            : root.store ? placeholderText : root.webHint
                    onTextChanged: {
                        root.showLibraryWhenReady = false
                        root.browserFailed = false
                        results.positionViewAtBeginning()
                    }
                    onAccepted: {
                        if (search.enabled) search.click()
                        else if (webSearch.enabled) webSearch.forceActiveFocus(Qt.TabFocusReason)
                    }
                }
                Label {
                    visible: !query.activeFocus && !query.text.length && parent.width > 560
                    text: "Ctrl+F"
                    color: Theme.faint
                    font.pixelSize: 12
                    Layout.rightMargin: 8
                }
                IconButton {
                    visible: query.text.length > 0
                    iconName: "close"
                    hint: "Clear search"
                    onClicked: { query.clear(); query.forceActiveFocus() }
                }
                QuietButton {
                    id: webSearch
                    objectName: "extSearchButton"
                    visible: !root.store
                    highlighted: !root.connected
                    text: "Search on EXT"
                    iconName: "external"
                    Accessible.description: root.webHint
                    enabled: visible && root.canSearch
                    Keys.onReturnPressed: event => { if (!event.isAutoRepeat) click() }
                    Keys.onEnterPressed: event => { if (!event.isAutoRepeat) click() }
                    onClicked: {
                        if (enabled)
                            root.browserFailed = !Qt.openUrlExternally("https://ext.to/browse/?q=" + encodeURIComponent(root.term))
                    }
                }
                QuietButton {
                    id: search
                    objectName: "torrentSearchButton"
                    visible: root.connected && !root.controller.searchBusy
                    highlighted: true
                    text: "Search indexers"
                    enabled: visible && root.canSearch
                    onClicked: {
                        root.browserFailed = false
                        root.submittedTerm = root.term
                        results.positionViewAtBeginning()
                        root.controller.search(root.term)
                    }
                }
                QuietButton {
                    visible: root.controller.searchBusy
                    text: "Cancel"
                    soundCue: "back"
                    onClicked: root.controller.cancelSearch()
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 9
            Label {
                Layout.fillWidth: true
                textFormat: Text.PlainText
                text: !root.store ? root.webHint : root.connected ? "Press Enter to search your indexers."
                      : "Search your library, active files and queue as you type."
                color: Theme.secondary
                font.pixelSize: 13
                wrapMode: Text.Wrap
            }
            HelpDot {
                hint: "Typing searches BitFly locally. Connect Jackett or Prowlarr to search your indexers with Enter."
            }
            QuietButton {
                id: options
                objectName: "searchOptionsButton"
                text: root.configuring ? "Hide options" : root.store && !root.connected ? "Connect indexer" : "Options"
                iconName: root.configuring ? "up" : "settings"
                Accessible.description: "Configure a Jackett or Prowlarr connection"
                onClicked: root.toggleOptions()
            }
        }

        Rectangle {
            visible: root.configuring
            Layout.fillWidth: true
            implicitHeight: connectionBody.implicitHeight + 32
            color: Theme.panel
            radius: Theme.radiusLarge
            border.color: Theme.edge
            ColumnLayout {
                id: connectionBody
                anchors.fill: parent
                anchors.margins: 16
                spacing: 9
                Label {
                    text: "Connect an indexer"
                    color: Theme.ink
                    font.pixelSize: 16
                    font.weight: Font.DemiBold
                }
                Label {
                    Layout.fillWidth: true
                    text: "Use a Torznab feed from Jackett or Prowlarr. Remote feeds require HTTPS."
                    color: Theme.secondary
                    font.pixelSize: 13
                    wrapMode: Text.Wrap
                }
                GridLayout {
                    Layout.fillWidth: true
                    columns: 2
                    columnSpacing: 14
                    rowSpacing: 8
                    Label { text: "Feed URL"; color: Theme.ink; font.pixelSize: 14 }
                    SearchField {
                        id: feed
                        objectName: "searchFeedInput"
                        Layout.fillWidth: true
                        Layout.minimumWidth: 0
                        placeholderText: "Paste your Torznab feed URL"
                        Accessible.name: "Torznab feed URL"
                        onVisibleChanged: {
                            // A pasted feed can include a key. Only restore the saved, sanitized URL.
                            if (!visible) clear()
                            else if (root.configuring) text = root.controller.searchFeed
                        }
                        onAccepted: key.forceActiveFocus()
                    }
                    Label { text: "API key"; color: Theme.ink; font.pixelSize: 14 }
                    SearchField {
                        id: key
                        objectName: "searchKeyInput"
                        Layout.fillWidth: true
                        Layout.minimumWidth: 0
                        echoMode: TextInput.Password
                        placeholderText: root.controller.searchKeySaved ? "Leave blank to keep the key for the same server" : "Paste your indexer’s API key"
                        Accessible.name: "Indexer API key"
                        onVisibleChanged: if (!visible) clear()
                        onAccepted: if (save.enabled) save.click()
                    }
                }
                RowLayout {
                    Layout.fillWidth: true
                    LinkButton {
                        visible: !root.store
                        enabled: visible
                        text: "Jackett setup"
                        onClicked: Qt.openUrlExternally("https://github.com/Jackett/Jackett#installation-on-windows")
                    }
                    LinkButton {
                        visible: !root.store
                        enabled: visible
                        text: "Prowlarr setup"
                        onClicked: Qt.openUrlExternally("https://wiki.servarr.com/prowlarr/installation/windows")
                    }
                    Item { Layout.fillWidth: true }
                    QuietButton {
                        objectName: "forgetSearchConnection"
                        visible: root.connected
                        text: "Forget connection"
                        destructive: true
                        Accessible.description: "Remove the saved feed, its API key and current search results"
                        onClicked: {
                            query.clear()
                            root.submittedTerm = ""
                            root.controller.forgetSearch()
                            root.toggleOptions()
                        }
                    }
                    QuietButton {
                        id: save
                        objectName: "saveSearchConnection"
                        text: "Save connection"
                        highlighted: true
                        enabled: feed.text.trim().length > 0 && !root.controller.searchBusy
                        onClicked: {
                            const saved = root.controller.configureSearch(feed.text.trim(), key.text)
                            key.clear()
                            if (saved) {
                                root.submittedTerm = ""
                                root.toggleOptions()
                            } else root.connectionError = root.controller.searchMessage
                        }
                    }
                }
            }
        }
        Label {
            objectName: "torrentSearchStatus"
            Layout.fillWidth: true
            visible: text.length > 0
            textFormat: Text.PlainText
            text: root.status
            color: Theme.secondary
            font.pixelSize: 14
            wrapMode: Text.Wrap
            Accessible.role: Accessible.StaticText
        }

        ListView {
            id: results
            WheelGlide { view: results }
            objectName: "torrentSearchResults"
            readonly property int localCount: root.localMatches.length
            readonly property var online: root.currentSearch ? root.controller.searchResults : []
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            spacing: 6
            // Keep delegates and scroll position stable across controller refreshes.
            model: online.length + localCount
            reuseItems: true
            populate: Transition {
                NumberAnimation { property: "opacity"; from: 0; to: 1; duration: Theme.motion }
            }
            ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
            delegate: Rectangle {
                id: result
                required property int index
                readonly property int localIndex: index - results.online.length
                readonly property bool local: localIndex >= 0
                readonly property var entry: (local ? root.localMatches[localIndex] : results.online[index]) || ({})
                width: results.width - (results.contentHeight > results.height ? 14 : 0)
                implicitHeight: local ? 68 : 80
                radius: Theme.radius
                color: Theme.panel
                border.color: resultHover.hovered ? Theme.accent : Theme.edge
                Behavior on border.color { ColorAnimation { duration: Theme.fastMotion } }
                HoverHandler { id: resultHover }
                RowLayout {
                    anchors.fill: parent
                    anchors.margins: 12
                    spacing: 12
                    ColumnLayout {
                        Layout.fillWidth: true
                        Layout.minimumWidth: 0
                        spacing: 5
                        Label {
                            Layout.fillWidth: true
                            textFormat: Text.PlainText
                            text: result.entry.title || "Untitled result"
                            color: Theme.ink
                            font.pixelSize: 14
                            font.weight: Font.DemiBold
                            wrapMode: Text.Wrap
                            maximumLineCount: result.local ? 1 : 2
                            elide: Text.ElideRight
                        }
                        Label {
                            Layout.fillWidth: true
                            textFormat: Text.PlainText
                            text: result.local ? result.entry.source + (result.entry.file && result.entry.file !== result.entry.title
                                  ? " · " + result.entry.file : "")
                                : "Indexer · " + Theme.humanSize(result.entry.size, "Size unknown") + " · " + (result.entry.seeders || 0)
                                  + (result.entry.seeders === 1 ? " seeder" : " seeders")
                                  + (result.entry.provider ? " · " + result.entry.provider : "")
                            color: Theme.secondary
                            font.pixelSize: 12
                            elide: Text.ElideRight
                        }
                    }
                    QuietButton {
                        readonly property bool queued: result.local && result.entry.queueIndex !== undefined
                        property var pressedEntry: null
                        objectName: result.local ? "localSearchPlay_" + result.localIndex : "indexerAdd_" + result.index
                        text: queued ? "Play queued" : result.local ? "Play" : "Add stream"
                        iconName: result.local ? "play" : "add"
                        soundCue: ""
                        Accessible.name: text + " " + result.entry.title
                        Accessible.description: queued ? "Playing this file removes it from the queue." : ""
                        enabled: result.local || !root.controller.searchBusy
                        onPressed: pressedEntry = result.entry
                        onCanceled: pressedEntry = null
                        onClicked: {
                            const row = pressedEntry || result.entry
                            pressedEntry = null
                            if (result.local) {
                                if (row.id && row.id === result.entry.id && row.fileIndex === result.entry.fileIndex
                                        && row.queueIndex === result.entry.queueIndex)
                                    root.playMatch(row)
                            } else if (root.currentSearch && !row.id && row.title === result.entry.title
                                       && row.magnet === result.entry.magnet
                                       && String(row.downloadUrl) === String(result.entry.downloadUrl)) {
                                root.browserFailed = false
                                root.connectionError = ""
                                root.showLibraryWhenReady = true
                                root.controller.openSearchResult(result.index)
                            }
                        }
                    }
                }
            }
        }
    }
}
