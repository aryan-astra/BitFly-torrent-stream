pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: root
    required property var controller
    readonly property bool store: controller.updateMode === "store"
    readonly property bool connected: controller.searchFeed.length > 0
    readonly property string term: query.text.trim()
    readonly property bool canSearch: !controller.searchBusy && term.length > 0 && term.length <= 300
    readonly property string webHint: "EXT.to opens in your browser and may display your search publicly."
    readonly property string status: term.length > 300 ? "Use 300 characters or fewer."
        : browserFailed && !store ? "Couldn’t open your browser. Check your default browser settings."
        : controller.searchMessage
    property bool configuring: false
    property bool browserFailed: false
    signal streamChosen()

    function focusSearch() {
        if (query.visible) {
            query.forceActiveFocus()
            query.selectAll()
        } else {
            options.forceActiveFocus()
        }
    }

    function toggleOptions() {
        browserFailed = false
        configuring = !configuring
        if (configuring) feed.forceActiveFocus()
        else focusSearch()
    }

    Shortcut {
        sequence: "Ctrl+F"
        enabled: root.visible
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
        y: root.connected ? 8 : Math.max(8, (root.height - implicitHeight) * 0.38)
        height: root.connected ? root.height - 28 : implicitHeight
        spacing: 12

        Rectangle {
            visible: root.connected || !root.store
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
                    placeholderText: root.connected ? "Search by title…" : "Search EXT.to by title…"
                    focus: true
                    font.pixelSize: 16
                    leftPadding: 3
                    rightPadding: 3
                    background: null
                    Accessible.name: "Torrent search query"
                    Accessible.description: root.connected ? "Press Enter to search your indexers." : root.webHint
                    onTextChanged: root.browserFailed = false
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
                    opacity: enabled ? 1 : 0.75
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
                    text: root.store ? "Search" : "Search indexers"
                    enabled: visible && root.canSearch
                    onClicked: {
                        root.browserFailed = false
                        root.controller.search(root.term)
                    }
                }
                QuietButton {
                    visible: root.controller.searchBusy
                    text: "Cancel"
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
                text: !root.store ? root.webHint
                      : root.connected ? (root.configuring ? "Your indexers" : root.status || "Search your connected indexers")
                      : "Connect an indexer to search inside BitFly."
                color: Theme.secondary
                font.pixelSize: 13
                wrapMode: Text.Wrap
            }
            HelpDot {
                hint: root.store ? "Use a Jackett or Prowlarr feed to see results here. Ctrl+F focuses search."
                                 : "Choose Search on EXT to open browser results. Paste a magnet link on Home (Ctrl+L). Connect a separate indexer in Options for results inside BitFly."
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
                    text: "Search inside BitFly"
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
                            if (saved) root.toggleOptions()
                        }
                    }
                }
            }
        }
        Label {
            Layout.fillWidth: true
            visible: text.length > 0 && (!root.store || root.configuring || !root.connected)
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
            visible: root.connected
            objectName: "torrentSearchResults"
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            spacing: 6
            model: root.controller.searchResults
            reuseItems: true
            populate: Transition {
                NumberAnimation { property: "opacity"; from: 0; to: 1; duration: Theme.motion }
            }
            ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
            delegate: Rectangle {
                id: result
                required property int index
                required property var modelData
                width: results.width - (results.contentHeight > results.height ? 14 : 0)
                implicitHeight: 80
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
                            text: result.modelData.title || "Untitled result"
                            color: Theme.ink
                            font.pixelSize: 14
                            font.weight: Font.DemiBold
                            wrapMode: Text.Wrap
                            maximumLineCount: 2
                            elide: Text.ElideRight
                        }
                        Label {
                            Layout.fillWidth: true
                            textFormat: Text.PlainText
                            text: Theme.humanSize(result.modelData.size, "Size unknown") + " · " + (result.modelData.seeders || 0)
                                  + (result.modelData.seeders === 1 ? " seeder" : " seeders")
                                  + (result.modelData.provider ? " · " + result.modelData.provider : "")
                            color: Theme.secondary
                            font.pixelSize: 12
                            elide: Text.ElideRight
                        }
                    }
                    QuietButton {
                        text: "Add stream"
                        iconName: "add"
                        Accessible.name: "Add stream " + result.modelData.title
                        enabled: !root.controller.searchBusy
                        onClicked: { root.controller.openSearchResult(result.index); root.streamChosen() }
                    }
                }
            }
        }
    }
}
