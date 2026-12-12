// qmllint disable unqualified
// The app object is supplied by the C++ context property contract.
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import QtQuick.Window

ApplicationWindow {
    id: window
    width: 1240
    height: 800
    minimumWidth: 940
    minimumHeight: 640
    visible: true
    title: Qt.application.version.length ? "BitFly " + Qt.application.version : "BitFly"
    color: Theme.window
    font.family: Theme.fontFamily
    palette.window: Theme.window
    palette.windowText: Theme.ink
    palette.text: Theme.ink
    palette.buttonText: Theme.ink
    palette.button: Theme.raised
    palette.highlight: Theme.accent
    palette.highlightedText: Theme.accentInk
    palette.base: Theme.surface

    property string page: "Library"
    property string pendingRemovalId: ""
    property bool pendingRemovalIsLibrary: false
    property bool pendingHasFiles: false
    property string pendingRemovalName: ""
    property string endedSessionId: ""
    property string pendingArtworkId: ""

    function displayName(item) {
        return item.name || item.title || item.fileName || item.id || "Torrent"
    }
    function displayFile(item) {
        return item.fileName || item.media || ""
    }
    function syncRows(model, incoming) {
        const ids = new Set()
        for (let i = 0; i < incoming.length; ++i)
            ids.add(String(incoming[i].id || ""))
        for (let i = model.count - 1; i >= 0; --i)
            if (!ids.has(String(model.get(i).rowId)))
                model.remove(i)
        for (let target = 0; target < incoming.length; ++target) {
            const item = incoming[target]
            const key = String(item.id || "")
            let existing = -1
            for (let i = target; i < model.count; ++i) {
                if (String(model.get(i).rowId) === key) { existing = i; break }
            }
            if (existing < 0)
                model.insert(target, { rowId: key, payload: item })
            else {
                if (existing !== target) model.move(existing, target, 1)
                model.setProperty(target, "payload", item)
            }
        }
    }
    function syncAll() {
        window.syncRows(activeSessions, app.sessions)
    }

    ListModel {
        id: activeSessions
        objectName: "activeSessions"
        dynamicRoles: true
    }
    readonly property var savedRows: app.savedStreams
    function savedMatches(toolbar) {
        if (!toolbar) return []
        const query = toolbar.query
        const filter = toolbar.availability
        const order = toolbar.order
        const result = []
        for (const row of window.savedRows) {
            if (filter === 1 && !row.available || filter === 2 && row.available)
                continue
            if (query && !window.displayName(row).toLowerCase().includes(query)
                      && !window.displayFile(row).toLowerCase().includes(query))
                continue
            result.push(row)
        }
        if (order === 1)
            result.sort((a, b) => window.displayName(a).localeCompare(window.displayName(b)))
        else if (order === 2)
            result.sort((a, b) => (b.total || 0) - (a.total || 0))
        return result
    }

    Shortcut {
        sequence: "Ctrl+F"
        enabled: window.page === "Library" && window.savedRows.length > 0 && !removeDialog.visible && !endedDialog.visible
        onActivated: {
            libraryScroll.headerItem.toolbar.focusSearch()
            libraryScroll.revealToolbar()
        }
    }
    Shortcut {
        sequence: "Ctrl+L"
        enabled: window.page === "Library" && !removeDialog.visible && !endedDialog.visible
        onActivated: { magnetInput.forceActiveFocus(); magnetInput.selectAll() }
    }
    Component.onCompleted: window.syncAll()
    Connections {
        target: app
        function onChanged() { window.syncAll() }
    }

    Binding { target: Theme; property: "reducedMotion"; value: app.reducedMotion }
    Image {
        anchors.fill: parent
        source: "assets/sky-clouds.png"
        sourceSize.width: 1280
        fillMode: Image.PreserveAspectCrop
        asynchronous: true
        opacity: 1
    }

    RowLayout {
        anchors.fill: parent
        spacing: 0

        // Left rail ------------------------------------------------------------
        Rectangle {
            Layout.preferredWidth: 190
            Layout.fillHeight: true
            color: Theme.rail
            Rectangle { anchors.right: parent.right; height: parent.height; width: 1; color: Theme.line }

            ColumnLayout {
                anchors.fill: parent
                anchors.leftMargin: 14
                anchors.rightMargin: 14
                anchors.topMargin: 22
                anchors.bottomMargin: 18
                spacing: 0

                RowLayout {
                    Layout.fillWidth: true
                    Layout.leftMargin: 6
                    Layout.bottomMargin: 26
                    spacing: 10
                    Image {
                        Layout.preferredWidth: 42
                        Layout.preferredHeight: 42
                        source: "assets/bitfly-mark.png"
                        sourceSize.width: 84
                        sourceSize.height: 84
                        fillMode: Image.PreserveAspectFit
                    }
                    Label {
                        text: "BitFly"
                        color: Theme.ink
                        font.family: Theme.displayFamily
                        font.pixelSize: 23
                    }
                }

                NavItem {
                    objectName: "navLibrary"
                    label: "Library"
                    iconName: "library"
                    count: activeSessions.count + window.savedRows.length
                    selected: window.page === "Library"
                    Layout.fillWidth: true
                    onClicked: window.page = "Library"
                }
                NavItem {
                    objectName: "navQueue"
                    label: "Queue"
                    iconName: "queue"
                    count: app.queue.length
                    selected: window.page === "Queue"
                    Layout.fillWidth: true
                    Layout.topMargin: 3
                    onClicked: window.page = "Queue"
                }
                NavItem {
                    objectName: "navSearch"
                    label: "Search"
                    iconName: "search"
                    selected: window.page === "Search"
                    Layout.fillWidth: true
                    Layout.topMargin: 3
                    onClicked: window.page = "Search"
                }
                NavItem {
                    objectName: "navSettings"
                    label: "Settings"
                    iconName: "settings"
                    selected: window.page === "Settings"
                    Layout.fillWidth: true
                    Layout.topMargin: 3
                    onClicked: window.page = "Settings"
                }

                Item { Layout.fillHeight: true }

                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 96
                    radius: Theme.radius
                    color: Theme.surface
                    border.color: Theme.line
                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 12
                        spacing: 6
                        RowLayout {
                            Layout.fillWidth: true
                            Label {
                                text: "CACHE"
                                color: Theme.faint
                                font.pixelSize: 12
                                font.weight: Font.DemiBold
                                font.letterSpacing: 1.2
                            }
                            Item { Layout.fillWidth: true }
                            Label {
                                text: Math.round(Number(app.cacheLimitGiB) > 0
                                                ? (Number(app.cacheBytes) / (Number(app.cacheLimitGiB) * 1073741824)) * 100
                                                : 0) + "%"
                                color: Theme.secondary
                                font.pixelSize: 12
                            }
                        }
                        Label {
                            text: Theme.humanSize(app.cacheBytes) + " of " + app.cacheLimitGiB + " GiB"
                            color: Theme.ink
                            font.pixelSize: 12
                            font.weight: Font.DemiBold
                        }
                        Item {
                            Layout.fillWidth: true
                            implicitHeight: 4
                            Rectangle { anchors.fill: parent; radius: 2; color: Theme.line }
                            Rectangle {
                                width: parent.width * Math.max(0, Math.min(1,
                                    Number(app.cacheBytes) / Math.max(1, Number(app.cacheLimitGiB) * 1073741824)))
                                height: parent.height
                                radius: 2
                                color: Theme.accent
                                Behavior on width { NumberAnimation { duration: Theme.motion; easing.type: Easing.OutCubic } }
                            }
                        }
                        RowLayout {
                            Layout.fillWidth: true
                            Rectangle {
                                implicitWidth: 6; implicitHeight: 6; radius: 3
                                Layout.alignment: Qt.AlignVCenter
                                color: app.playerPath.length > 0 ? Theme.success : Theme.warning
                            }
                            Label {
                                text: app.playerPath.length > 0 ? app.playerName + " ready" : "Choose a player"
                                color: Theme.secondary
                                font.pixelSize: 12
                                Layout.fillWidth: true
                                elide: Text.ElideRight
                            }
                            LinkButton {
                                text: "Folder"
                                onClicked: app.openStorageFolder()
                            }
                        }
                    }
                }
            }
        }

        // Main column ---------------------------------------------------------
        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0

            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 64
                color: "#e8f6faff"
                Label {
                    anchors.left: parent.left
                    anchors.leftMargin: 30
                    anchors.verticalCenter: parent.verticalCenter
                    text: window.page
                    color: Theme.ink
                    font.family: Theme.displayFamily
                    font.pixelSize: 30
                }
                Label {
                    visible: diagnostics.visible && app.advanced
                    anchors.right: diagnostics.left
                    anchors.rightMargin: 14
                    anchors.verticalCenter: parent.verticalCenter
                    text: app.connectionLimit + " peer slots · " + app.uploadLimitKiB + " KiB/s up · " + app.streamAheadMiB + " MiB read-ahead"
                    color: Theme.secondary
                    font.pixelSize: 12
                }
                LinkButton {
                    id: diagnostics
                    visible: window.page === "Library"
                    anchors.right: parent.right
                    anchors.rightMargin: 30
                    anchors.verticalCenter: parent.verticalCenter
                    text: app.advanced ? "Hide diagnostics" : "Diagnostics"
                    onClicked: app.advanced = !app.advanced
                }
                ComboBox {
                    id: settingsJump
                    visible: window.page === "Settings"
                    anchors.right: parent.right
                    anchors.rightMargin: 30
                    anchors.verticalCenter: parent.verticalCenter
                    width: 198
                    height: 34
                    currentIndex: -1
                    displayText: "Jump to section…"
                    Accessible.name: "Jump to settings section"
                    model: settingsPage.item?.sections.map(section => section.title) ?? []
                    onActivated: index => settingsPage.item.jumpTo(index)
                    background: Rectangle {
                        radius: Theme.radiusSmall
                        color: Theme.surface
                        border.color: settingsJump.activeFocus ? Theme.accent : Theme.line
                    }
                }
            }

            Rectangle {
                id: banner
                readonly property bool isError: app.error.length > 0
                visible: isError || app.notice.length > 0
                Layout.fillWidth: true
                Layout.leftMargin: 30
                Layout.rightMargin: 30
                Layout.bottomMargin: 8
                implicitHeight: bannerRow.implicitHeight + 18
                radius: Theme.radius
                color: isError ? Theme.dangerWash : Theme.accentWash
                border.color: Theme.line
                RowLayout {
                    id: bannerRow
                    anchors.fill: parent
                    anchors.leftMargin: 13
                    anchors.rightMargin: 9
                    spacing: 10
                    Label {
                        Layout.fillWidth: true
                        textFormat: Text.PlainText
                        text: banner.isError ? app.error : app.notice
                        color: banner.isError ? Theme.danger : Theme.accent
                        font.pixelSize: 12
                        wrapMode: Text.Wrap
                    }
                    QuietButton {
                        text: "Dismiss"
                        onClicked: banner.isError ? app.clearError() : app.clearNotice()
                    }
                }
            }

            // Instantiate secondary pages on first visit, then retain their input and scroll state.
            component DeferredPage: Loader {
                active: false
                StackLayout.onIsCurrentItemChanged: if (StackLayout.isCurrentItem) active = true
            }

            StackLayout {
                id: pages
                onCurrentIndexChanged: if (!Theme.reducedMotion) pageArrival.restart()
                transform: Translate { id: pageOffset }
                ParallelAnimation {
                    id: pageArrival
                    NumberAnimation {
                        target: pages; property: "opacity"
                        from: 0.45; to: 1; duration: Theme.fastMotion
                    }
                    NumberAnimation {
                        target: pageOffset; property: "y"
                        from: 8; to: 0; duration: Theme.motion; easing.type: Easing.OutCubic
                    }
                }
                currentIndex: window.page === "Queue" ? 1 : window.page === "Settings" ? 2 : window.page === "Search" ? 3 : 0
                Layout.fillWidth: true
                Layout.fillHeight: true

                // Library -----------------------------------------------------
                Item {
                    ColumnLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 30
                        anchors.rightMargin: 30
                        anchors.topMargin: 8
                        anchors.bottomMargin: 16
                        spacing: 12

                        Rectangle {
                            Layout.fillWidth: true
                            Layout.preferredHeight: 58
                            radius: Theme.radiusLarge
                            color: Theme.surface
                            border.color: magnetInput.activeFocus ? Theme.accent : Theme.line

                            RowLayout {
                                anchors.fill: parent
                                anchors.leftMargin: 8
                                anchors.rightMargin: 8
                                spacing: 8
                                Rectangle {
                                    Layout.leftMargin: 4
                                    implicitWidth: 74
                                    implicitHeight: 30
                                    radius: Theme.radiusSmall
                                    color: Theme.accentWash
                                    Label {
                                        anchors.centerIn: parent
                                        text: "MAGNET"
                                        color: Theme.accent
                                        font.pixelSize: 12
                                        font.weight: Font.DemiBold
                                        font.letterSpacing: 1
                                    }
                                }
                                TextField {
                                    id: magnetInput
                                    Layout.fillWidth: true
                                    Layout.minimumWidth: 120
                                    implicitHeight: 40
                                    placeholderText: "Paste a magnet link or info hash…"
                                    Accessible.name: "Magnet link or info hash"
                                    placeholderTextColor: Theme.faint
                                    color: Theme.ink
                                    selectByMouse: true
                                    font.family: Theme.fontFamily
                                    font.pixelSize: 14
                                    background: Rectangle { color: "transparent" }
                                    onAccepted: if (addButton.enabled) addButton.clicked()
                                }
                                QuietButton {
                                    text: "Open .torrent"
                                    onClicked: torrentDialog.open()
                                }
                                QuietButton {
                                    id: addButton
                                    text: "Add stream"
                                    highlighted: true
                                    enabled: magnetInput.text.trim().length > 0
                                    onClicked: {
                                        app.openInput(magnetInput.text.trim())
                                        magnetInput.clear()
                                    }
                                }
                            }
                        }

                        GridView {
                            id: libraryScroll
                            objectName: "libraryRepeater"
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            clip: true
                            model: window.savedMatches(headerItem?.toolbar)
                            function revealToolbar() {
                                if (!headerItem || !headerItem.toolbar.visible) return
                                userHasScrolled = activeSessions.count > 0
                                contentY = headerItem.y + headerItem.toolbar.y
                                returnToBounds()
                            }
                            boundsBehavior: Flickable.StopAtBounds
                            populate: Transition {
                                NumberAnimation { property: "opacity"; from: 0; to: 1; duration: Theme.fastMotion }
                            }
                            readonly property int columns: Math.max(2, Math.min(5, Math.floor(width / 218)))
                            cellWidth: width / columns
                            cellHeight: Math.ceil((cellWidth - 34) * 9 / 16) + 142
                            cacheBuffer: cellHeight
                            reuseItems: true
                            property bool userHasScrolled: false
                            onMovementStarted: userHasScrolled = true
                            ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
                            header: ColumnLayout {
                                property alias toolbar: savedTools
                                width: libraryScroll.width
                                spacing: 14
                                onHeightChanged: {
                                    if (!libraryScroll.userHasScrolled)
                                        Qt.callLater(function () { libraryScroll.positionViewAtBeginning() })
                                }
                                Label {
                                    visible: activeSessions.count > 0
                                    Layout.topMargin: 6
                                    text: "Active sessions (" + activeSessions.count + ")"
                                    color: Theme.ink
                                    font.family: Theme.displayFamily
                                    font.pixelSize: 21
                                }

                                Item {
                                    Layout.fillWidth: true
                                    visible: activeSessions.count > 0
                                    implicitHeight: activeFlow.childrenRect.height
                                    Flow {
                                        id: activeFlow
                                        width: parent.width
                                        spacing: 14
                                        readonly property int columns: Math.max(2, Math.min(3, Math.floor(width / 400)))
                                        Repeater {
                                            objectName: "sessionRepeater"
                                            model: activeSessions
                                            delegate: SessionCard {
                                                required property string rowId
                                                required property var payload
                                                objectName: "sessionCard_" + rowId
                                                width: (activeFlow.width - (activeFlow.columns - 1) * activeFlow.spacing) / activeFlow.columns
                                                session: payload
                                                autoCapture: app.generatePreviews
                                                onPlayRequested: (id, fileIndex) => app.play(id, fileIndex)
                                                onQueueRequested: (id, fileIndex) => app.enqueue(id, fileIndex)
                                                onPauseRequested: (id, paused) => app.pause(id, paused)
                                                onArtworkRequested: id => { window.pendingArtworkId = id; artworkDialog.open() }
                                                onArtworkModeRequested: (id, mode) => app.setArtworkMode(id, mode)
                                                onResetCoverRequested: id => app.resetLibraryArtwork(id)
                                                onRefreshRequested: id => app.refreshPreview(id)
                                                onRevealRequested: id => app.revealSession(id)
                                                onRemoveRequested: id => {
                                                    window.pendingRemovalId = id
                                                    window.pendingRemovalName = window.displayName(payload)
                                                    window.pendingRemovalIsLibrary = false
                                                    removeDialog.open()
                                                }
                                            }
                                        }
                                    }
                                }

                                Item {
                                    visible: activeSessions.count === 0 && window.savedRows.length === 0
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: Math.max(284, libraryScroll.height * 0.78)
                                    ColumnLayout {
                                        anchors.centerIn: parent
                                        spacing: 10
                                        NavIcon {
                                            name: "library"
                                            Layout.alignment: Qt.AlignHCenter
                                            Layout.preferredHeight: 88
                                            Layout.preferredWidth: 88
                                            sourceSize.width: 176
                                            sourceSize.height: 176
                                        }
                                        Label {
                                            Layout.alignment: Qt.AlignHCenter
                                            text: "Your first stream"
                                            color: Theme.ink
                                            font.family: Theme.displayFamily
                                            font.pixelSize: 30
                                        }
                                        Label {
                                            Layout.alignment: Qt.AlignHCenter
                                            text: "Add a magnet link or a .torrent file, then choose a video to play."
                                            color: Theme.secondary
                                            font.pixelSize: 15
                                        }
                                        RowLayout {
                                            Layout.topMargin: 8
                                            Layout.alignment: Qt.AlignHCenter
                                            spacing: 8
                                            QuietButton {
                                                text: "Add a magnet link"
                                                highlighted: true
                                                onClicked: magnetInput.forceActiveFocus()
                                            }
                                            QuietButton { text: "Open .torrent"; onClicked: torrentDialog.open() }
                                        }
                                    }
                                }

                                LibraryToolbar {
                                    id: savedTools
                                    visible: total > 0
                                    Layout.fillWidth: true
                                    total: window.savedRows.length
                                    matches: libraryScroll.count
                                    onCriteriaChanged: Qt.callLater(libraryScroll.revealToolbar)
                                }
                                Rectangle {
                                    visible: window.savedRows.length > 0 && libraryScroll.count === 0
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: 106
                                    radius: Theme.radiusLarge
                                    color: Theme.surface
                                    border.color: Theme.line
                                    ColumnLayout {
                                        anchors.centerIn: parent
                                        spacing: 8
                                        Label {
                                            text: "No saved streams match your filters."
                                            color: Theme.secondary
                                            font.pixelSize: 15
                                        }
                                        QuietButton {
                                            objectName: "clearLibraryFilters"
                                            Layout.alignment: Qt.AlignHCenter
                                            text: "Clear filters"
                                            onClicked: savedTools.resetFilters()
                                        }
                                    }
                                }
                            }
                            delegate: Item {
                                id: shelfCell
                                required property var modelData
                                width: libraryScroll.cellWidth
                                height: libraryScroll.cellHeight
                                PosterCard {
                                    objectName: "libraryCard_" + shelfCell.modelData.id
                                    anchors.top: parent.top
                                    anchors.left: parent.left
                                    anchors.right: parent.right
                                    anchors.margins: 7
                                    entry: shelfCell.modelData
                                    onArtworkModeRequested: (id, mode) => app.setArtworkMode(id, mode)
                                    onResetCoverRequested: id => app.resetLibraryArtwork(id)
                                    onPlayRequested: id => app.relaunch(id)
                                    onArtworkRequested: id => { window.pendingArtworkId = id; artworkDialog.open() }
                                    onRevealRequested: id => app.revealSession(id)
                                    onRemoveRequested: id => {
                                        window.pendingRemovalId = id
                                        window.pendingRemovalName = window.displayName(shelfCell.modelData)
                                        window.pendingRemovalIsLibrary = true
                                        window.pendingHasFiles = shelfCell.modelData.available === true
                                        removeDialog.open()
                                    }
                                }
                            }
                        }
                    }
                }

                // Queue -------------------------------------------------------
                DeferredPage {
                    sourceComponent: ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 30
                        anchors.topMargin: 8
                        spacing: 12

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 12
                            Label {
                                text: "Up next"
                                color: Theme.ink
                                font.family: Theme.displayFamily
                                font.pixelSize: 21
                            }
                            Label {
                                text: "Your next file opens when the current player closes."
                                color: Theme.faint
                                font.pixelSize: 12
                            }
                            Item { Layout.fillWidth: true }
                            Label {
                                text: (app.queue ? app.queue.length : 0) + " queued"
                                color: Theme.faint
                                font.pixelSize: 12
                            }
                        }

                        ScrollView {
                            id: queueScroll
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            clip: true
                            ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
                            ScrollBar.vertical: ScrollBar {
                                policy: ScrollBar.AsNeeded
                                background: Rectangle { color: "transparent" }
                                contentItem: Rectangle { implicitWidth: 6; radius: 3; color: Theme.line }
                            }
                            ColumnLayout {
                                width: queueScroll.availableWidth
                                spacing: 8
                                Repeater {
                                    model: app.queue
                                    delegate: Rectangle {
                                        id: queueRow
                                        required property int index
                                        required property var modelData
                                        Layout.fillWidth: true
                                        implicitHeight: 64
                                        radius: Theme.radius
                                        color: Theme.surface
                                        border.color: queueHover.hovered ? Theme.accent : Theme.line
                                        Behavior on border.color { ColorAnimation { duration: Theme.fastMotion } }
                                        RowLayout {
                                            anchors.fill: parent
                                            anchors.leftMargin: 10
                                            anchors.rightMargin: 8
                                            spacing: 10
                                            Rectangle {
                                                implicitWidth: 38
                                                implicitHeight: 38
                                                radius: Theme.radiusSmall
                                                color: queueRow.index === 0 ? Theme.accentWash : Theme.raised
                                                Label {
                                                    anchors.centerIn: parent
                                                    text: (queueRow.index + 1).toString().padStart(2, "0")
                                                    color: Theme.accent
                                                    font.pixelSize: 12
                                                    font.weight: Font.DemiBold
                                                }
                                            }
                                            ColumnLayout {
                                                Layout.fillWidth: true
                                                Layout.minimumWidth: 0
                                                spacing: 2
                                                Label {
                                                    Layout.fillWidth: true
                                                    text: window.displayName(queueRow.modelData)
                                                    textFormat: Text.PlainText
                                                    color: Theme.ink
                                                    font.pixelSize: 14
                                                    font.weight: Font.DemiBold
                                                    elide: Text.ElideMiddle
                                                }
                                                Label {
                                                    visible: window.displayFile(queueRow.modelData).length > 0
                                                    Layout.fillWidth: true
                                                    text: window.displayFile(queueRow.modelData)
                                                    textFormat: Text.PlainText
                                                    color: Theme.secondary
                                                    font.pixelSize: 12
                                                    elide: Text.ElideMiddle
                                                }
                                            }
                                            IconButton {
                                                glyph: "↑"
                                                hint: "Move up"
                                                enabled: queueRow.index > 0
                                                onClicked: app.moveQueue(queueRow.index, queueRow.index - 1)
                                            }
                                            IconButton {
                                                glyph: "↓"
                                                hint: "Move down"
                                                enabled: queueRow.index < app.queue.length - 1
                                                onClicked: app.moveQueue(queueRow.index, queueRow.index + 1)
                                            }
                                            IconButton {
                                                glyph: "✕"
                                                hint: "Remove from queue"
                                                destructive: true
                                                onClicked: app.removeQueue(queueRow.index)
                                            }
                                            QuietButton {
                                                text: "Play"
                                                highlighted: true
                                                implicitHeight: 30
                                                enabled: queueRow.modelData.id !== undefined && queueRow.modelData.fileIndex !== undefined
                                                onClicked: app.playQueued(queueRow.index)
                                            }
                                        }
                                        HoverHandler { id: queueHover }
                                    }
                                }
                                Rectangle {
                                    visible: !app.queue || app.queue.length === 0
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: 160
                                    radius: Theme.radiusLarge
                                    color: Theme.surface
                                    border.color: Theme.line
                                    ColumnLayout {
                                        anchors.centerIn: parent
                                        spacing: 5
                                        Label {
                                            Layout.alignment: Qt.AlignHCenter
                                            text: "Nothing queued"
                                            color: Theme.ink
                                            font.pixelSize: 14
                                            font.weight: Font.DemiBold
                                        }
                                        Label {
                                            text: "Use Queue on an active session to line up its next file."
                                            color: Theme.secondary
                                            font.pixelSize: 12
                                        }
                                    }
                                }
                            }
                        }
                    }
                }

                // Settings ----------------------------------------------------
                DeferredPage {
                    id: settingsPage
                    sourceComponent: ScrollView {
                        id: settingsScroll
                        readonly property var sections: [storage, streaming, network, discovery,
                                                         playback, appearance, cloudflare, updates]
                        function jumpTo(index) {
                            const viewport = contentItem
                            viewport.contentY = Math.min(sections[index].y,
                                Math.max(0, viewport.contentHeight - viewport.height))
                        }
                        anchors.fill: parent
                        anchors.leftMargin: 30
                        anchors.rightMargin: 30
                        anchors.topMargin: 8
                        anchors.bottomMargin: 16
                        clip: true
                        ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
                        ScrollBar.vertical: ScrollBar {
                            policy: ScrollBar.AsNeeded
                            background: Rectangle { color: "transparent" }
                            contentItem: Rectangle { implicitWidth: 6; radius: 3; color: Theme.line }
                        }
                        ColumnLayout {
                            width: Math.min(settingsScroll.availableWidth, 860)
                            spacing: 10

                            SettingsCard {
                                id: storage
                                title: "Storage"
                                SettingRow {
                                    title: "Download folder"
                                    hint: "BitFly writes each session into a managed “torrents” subfolder here. Changing it applies to new sessions immediately; active sessions keep their original folder so playback and cleanup stay consistent."
                                    detail: app.cachePath
                                    QuietButton { text: "Choose folder…"; onClicked: cacheDialog.open() }
                                    IconButton { glyph: "↗"; hint: "Open download folder"; onClicked: app.openStorageFolder() }
                                }
                                Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: Theme.line }
                                SettingRow {
                                    title: "Cache limit"
                                    hint: "Hard cap on managed data across every download folder. At the cap, background sessions pause and new downloads are refused until space is freed."
                                    detail: "In use: " + Theme.humanSize(app.cacheBytes)
                                    SettingSpinBox {
                                        Accessible.name: "Cache limit in GiB"
                                        from: 1; to: 1024; stepSize: 1
                                        value: app.cacheLimitGiB
                                        editable: true
                                        onValueModified: app.cacheLimitGiB = value
                                        textFromValue: value => value + " GiB"
                                        valueFromText: text => parseInt(text)
                                    }
                                }
                            }

                            SettingsCard {
                                id: streaming
                                title: "Streaming"
                                SettingRow {
                                    title: "Read-ahead buffer"
                                    hint: "How much data to prioritise ahead of the current read position. This is not a limit on total downloaded storage."
                                    SettingSpinBox {
                                        Accessible.name: "Read-ahead buffer in MiB"
                                        from: 8; to: 8192; stepSize: 8
                                        value: app.streamAheadMiB
                                        editable: true
                                        onValueModified: app.streamAheadMiB = value
                                        textFromValue: value => value + " MiB"
                                        valueFromText: text => parseInt(text)
                                    }
                                }
                                Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: Theme.line }
                                SettingRow {
                                    title: "Optional seed duration"
                                    hint: "If you choose Seed after playback, upload for this many minutes before pausing. Zero disables that option. Uploads while downloading are controlled separately by the upload cap."
                                    SettingSpinBox {
                                        Accessible.name: "Seed duration in minutes"
                                        from: 0; to: 1440; stepSize: 5
                                        value: app.seedMinutes
                                        editable: true
                                        onValueModified: app.seedMinutes = value
                                        textFromValue: value => value === 0 ? "Off" : value + " min"
                                        valueFromText: text => text === "Off" ? 0 : parseInt(text)
                                    }
                                }
                            }

                            SettingsCard {
                                id: network
                                title: "Network"
                                SettingRow {
                                    title: "Peer connections"
                                    hint: "Maximum simultaneous peer connections across all sessions. More peers can raise throughput, but every connection costs memory and sockets."
                                    SettingSpinBox {
                                        Accessible.name: "Maximum peer connections"
                                        from: 20; to: 1000; stepSize: 10
                                        value: app.connectionLimit
                                        editable: true
                                        onValueModified: app.connectionLimit = value
                                        textFromValue: value => value.toString()
                                        valueFromText: text => parseInt(text)
                                    }
                                }
                                Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: Theme.line }
                                SettingRow {
                                    title: "Download cap"
                                    hint: "Limit download bandwidth when you need to leave room for other apps. Zero means unlimited; actual speed depends on peers and your connection."
                                    SettingSpinBox {
                                        Accessible.name: "Download cap in KiB per second"
                                        from: 0; to: 102400; stepSize: 256
                                        value: app.downloadLimitKiB
                                        editable: true
                                        onValueModified: app.downloadLimitKiB = value
                                        textFromValue: value => value === 0 ? "Unlimited" : value + " KiB/s"
                                        valueFromText: text => text === "Unlimited" ? 0 : parseInt(text)
                                    }
                                }
                                SettingRow {
                                    title: "Upload cap"
                                    hint: "Limits upload bandwidth while downloading. A small cap keeps downstream traffic prioritised; some upload keeps peers reciprocating. 0 removes the cap."
                                    SettingSpinBox {
                                        Accessible.name: "Upload cap in KiB per second"
                                        from: 0; to: 102400; stepSize: 16
                                        value: app.uploadLimitKiB
                                        editable: true
                                        onValueModified: app.uploadLimitKiB = value
                                        textFromValue: value => value === 0 ? "Unlimited" : value + " KiB/s"
                                        valueFromText: text => text === "Unlimited" ? 0 : parseInt(text)
                                    }
                                }
                            }

                            SettingsCard {
                                id: discovery
                                title: "Discovery"
                                SettingRow {
                                    title: "Find peers with DHT"
                                    hint: "Find peers through the distributed hash table. Private torrents keep their own tracker rules."
                                    Switch { checked: app.dhtEnabled; onToggled: app.dhtEnabled = checked; Accessible.name: "DHT peer discovery" }
                                }
                                SettingRow {
                                    title: "Local peer discovery"
                                    hint: "Look for peers on your local network. Disable this on networks where you do not want to announce torrent activity."
                                    Switch { checked: app.localDiscoveryEnabled; onToggled: app.localDiscoveryEnabled = checked; Accessible.name: "Local peer discovery" }
                                }
                                SettingRow {
                                    title: "Automatic port mapping"
                                    hint: "Ask your router to open an incoming peer port using UPnP or NAT-PMP. This is off by default and depends on your router."
                                    Switch { checked: app.portMappingEnabled; onToggled: app.portMappingEnabled = checked; Accessible.name: "Automatic port mapping" }
                                }
                            }

                            SettingsCard {
                                id: playback
                                title: "Playback"
                                SettingRow {
                                    title: "External player"
                                    hint: "Choose a media player that supports HTTP streams, such as VLC. BitFly opens it only when you press Play."
                                    detail: app.playerPath.length ? app.playerPath : "Not selected"
                                    QuietButton { text: "Choose player…"; onClicked: vlcDialog.open() }
                                    LinkButton {
                                        Layout.leftMargin: 4
                                        text: "Get VLC"
                                        onClicked: Qt.openUrlExternally("https://www.videolan.org/vlc/")
                                    }
                                }
                                Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: Theme.line }
                                SettingRow {
                                    title: "Diagnostics"
                                    hint: "Shows cache, read-ahead, peer, and update details on the Library page. Useful when tuning speed or reporting a problem."
                                    detail: app.advanced ? "Visible on the Library page" : "Hidden"
                                    QuietButton {
                                        text: app.advanced ? "Hide" : "Show"
                                        onClicked: app.advanced = !app.advanced
                                    }
                                }
                            }

                            SettingsCard {
                                id: appearance
                                title: "Look & feel"
                                SettingRow {
                                    title: "Reduce motion"
                                    hint: "Replaces cover unfolding, hover movement, and button springs with immediate state changes."
                                    Switch { checked: app.reducedMotion; onToggled: app.reducedMotion = checked; Accessible.name: "Reduce motion" }
                                }
                                SettingRow {
                                    title: "Automatic video previews"
                                    hint: "Use VLC to capture a video frame while streaming. Open the Cover or Frame menu on a stream to switch artwork or capture a new frame. Existing artwork stays saved when this is off."
                                    Switch { checked: app.generatePreviews; onToggled: app.generatePreviews = checked; Accessible.name: "Generate video previews" }
                                }
                            }

                            SettingsCard {
                                id: cloudflare
                                title: "Cloudflare connection"
                                SettingRow {
                                    title: "Cloudflare One Client"
                                    hint: "This separate client changes your device's network connection, including other apps. BitFly does not bundle it or enable it automatically."
                                    detail: app.cloudflareStatus
                                    QuietButton {
                                        objectName: "refreshCloudflare"
                                        text: app.cloudflareBusy ? "Checking…" : "Refresh"
                                        enabled: !app.cloudflareBusy
                                        onClicked: app.refreshCloudflare()
                                    }
                                    QuietButton { text: app.cloudflareInstalled ? "Open client" : "Get client"; onClicked: app.cloudflareInstalled ? app.openCloudflareClient() : app.openCloudflareDownload() }
                                }
                                SettingRow {
                                    visible: app.cloudflareInstalled
                                    title: "Connection"
                                    hint: "Connect or disconnect the installed Cloudflare client. You may need to accept its terms or sign in in its own window first."
                                    QuietButton { text: "Connect"; enabled: !app.cloudflareBusy; onClicked: app.connectCloudflare() }
                                    QuietButton { text: "Disconnect"; enabled: !app.cloudflareBusy; onClicked: app.disconnectCloudflare() }
                                }
                                SettingRow {
                                    visible: app.cloudflareInstalled
                                    title: "Change mode"
                                    hint: "DNS only encrypts DNS lookups; it does not tunnel torrent traffic. Traffic + DNS routes supported device traffic through Cloudflare. Organisation policies can restrict changes."
                                    ComboBox {
                                        id: cloudflareMode
                                        implicitWidth: 210
                                        model: ["DNS · HTTPS", "DNS · TLS", "Traffic + DNS · HTTPS", "Traffic + DNS · TLS", "Traffic only"]
                                        currentIndex: -1
                                        displayText: currentIndex < 0 ? "Choose a mode…" : currentText
                                        enabled: !app.cloudflareBusy
                                        onActivated: index => {
                                            app.setCloudflareMode(["doh", "dot", "warp+doh", "warp+dot", "tunnel_only"][index])
                                            cloudflareMode.currentIndex = -1
                                        }
                                        Accessible.name: "Cloudflare connection mode"
                                    }
                                }
                            }

                            SettingsCard {
                                id: updates
                                title: "Updates"
                                SettingRow {
                                    title: "Stable releases"
                                    hint: "BitFly checks at each app launch and downloads available updates in the background. Installers are verified first. Installing saves sessions, closes BitFly and its players, and updates this app folder. Windows may request permission."
                                    detail: app.updateMessage.length ? app.updateMessage : "Checks at each app launch"
                                    QuietButton { text: "Check now"; enabled: !app.updateBusy; onClicked: app.checkUpdates() }
                                    QuietButton { visible: app.availableVersion.length > 0 && !app.updateReady; text: "Download update"; enabled: !app.updateBusy; highlighted: true; onClicked: app.downloadUpdate() }
                                    QuietButton { visible: app.updateReady; text: "Install update"; enabled: !app.updateBusy; highlighted: true; onClicked: app.installUpdate() }
                                }
                                ProgressBar {
                                    Layout.fillWidth: true
                                    visible: app.updateBusy && app.availableVersion.length > 0
                                    value: app.updateProgress
                                    Accessible.name: "Update download progress"
                                }
                            }
                            Item { Layout.preferredHeight: 6 }
                        }
                    }
                }
                DeferredPage {
                    sourceComponent: SearchPage {
                        controller: app
                        onStreamChosen: window.page = "Library"
                    }
                }
            }
        }
    }

    FileDialog {
        id: torrentDialog
        title: "Open torrent file"
        nameFilters: ["Torrent files (*.torrent)"]
        fileMode: FileDialog.OpenFile
        onAccepted: app.openTorrent(selectedFile)
    }
    FileDialog {
        id: artworkDialog
        title: "Choose library artwork"
        nameFilters: ["Images (*.png *.jpg *.jpeg *.webp)"]
        fileMode: FileDialog.OpenFile
        onAccepted: app.setLibraryArtwork(window.pendingArtworkId, selectedFile)
    }
    FileDialog {
        id: vlcDialog
        title: "Select media player executable"
        nameFilters: ["Applications (*.exe)"]
        fileMode: FileDialog.OpenFile
        onAccepted: app.setPlayerPath(selectedFile)
    }
    FolderDialog {
        id: cacheDialog
        title: "Choose download folder"
        onAccepted: app.setCachePath(selectedFolder)
    }

    Dialog {
        id: removeDialog
        objectName: "removalDialog"
        title: window.pendingRemovalIsLibrary ? "Remove saved stream?" : "Stop this session?"
        modal: true
        anchors.centerIn: parent
        width: 500
        padding: 20
        background: Rectangle {
            color: Theme.raised
            radius: Theme.radiusLarge
            border.color: Theme.line
        }
        contentItem: ColumnLayout {
            spacing: 12
            Label {
                Layout.fillWidth: true
                text: window.pendingRemovalName
                textFormat: Text.PlainText
                color: Theme.ink
                font.pixelSize: 16
                font.weight: Font.DemiBold
                wrapMode: Text.Wrap
                maximumLineCount: 3
                elide: Text.ElideMiddle
            }
            Label {
                Layout.fillWidth: true
                text: window.pendingRemovalIsLibrary
                      ? (window.pendingHasFiles
                         ? "Delete files only to keep the link and artwork. Delete stream and files also removes the saved entry and its queued files."
                         : "This deletes the saved link, artwork, queue entries and any partial downloads for this stream.")
                      : "This stops the torrent and removes its queued files. The link stays in your library so you can stream it again."
                color: Theme.secondary
                font.pixelSize: 12
                wrapMode: Text.Wrap
            }
            CheckBox {
                id: deleteData
                objectName: "deleteData"
                visible: !window.pendingRemovalIsLibrary
                text: "Also delete downloaded data"
                font.family: Theme.fontFamily
                font.pixelSize: 12
                contentItem: Text {
                    leftPadding: deleteData.indicator.width + 8
                    text: deleteData.text
                    color: Theme.secondary
                    font.family: Theme.fontFamily
                    font.pixelSize: 12
                    verticalAlignment: Text.AlignVCenter
                }
                indicator: Rectangle {
                    implicitWidth: 18; implicitHeight: 18
                    radius: 5
                    color: deleteData.checked ? Theme.accent : Theme.raised
                    border.color: deleteData.checked ? Theme.accent : Theme.line
                    Text {
                        anchors.centerIn: parent
                        visible: deleteData.checked
                        text: "✓"
                        color: Theme.accentInk
                        font.pixelSize: 12
                        font.weight: Font.Bold
                    }
                }
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                Item { Layout.fillWidth: true }
                QuietButton { objectName: "cancelRemoval"; text: "Cancel"; onClicked: removeDialog.close() }
                QuietButton {
                    objectName: "clearDownload"
                    visible: window.pendingRemovalIsLibrary && window.pendingHasFiles
                    text: "Delete files only"
                    onClicked: {
                        app.clearDownload(window.pendingRemovalId)
                        removeDialog.close()
                    }
                }
                QuietButton {
                    objectName: "confirmRemoval"
                    text: window.pendingRemovalIsLibrary ? "Delete stream and files"
                          : deleteData.checked ? "Stop and delete files" : "Stop and keep files"
                    destructive: window.pendingRemovalIsLibrary || deleteData.checked
                    onClicked: {
                        if (window.pendingRemovalIsLibrary)
                            app.removeLibraryEntry(window.pendingRemovalId)
                        else
                            app.remove(window.pendingRemovalId, deleteData.checked)
                        removeDialog.close()
                        deleteData.checked = false
                    }
                }
            }
        }
        onClosed: deleteData.checked = false
    }

    Dialog {
        id: endedDialog
        title: "Playback finished"
        modal: true
        anchors.centerIn: parent
        width: 450
        padding: 20
        background: Rectangle {
            color: Theme.raised
            radius: Theme.radiusLarge
            border.color: Theme.line
        }
        contentItem: ColumnLayout {
            spacing: 12
            Label {
                text: "What should BitFly do with this torrent?"
                color: Theme.ink
                font.pixelSize: 15
                font.weight: Font.DemiBold
                wrapMode: Text.Wrap
                Layout.fillWidth: true
            }
            Label {
                text: "Keep it available in the library, delete its data, or seed for "
                      + (app.seedMinutes === 0 ? "the configured duration (currently off)" : app.seedMinutes + " minutes") + "."
                color: Theme.secondary
                font.pixelSize: 12
                wrapMode: Text.Wrap
                Layout.fillWidth: true
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                Item { Layout.fillWidth: true }
                QuietButton { text: "Keep"; onClicked: { app.finishSession(window.endedSessionId, "keep"); endedDialog.close() } }
                QuietButton { text: "Delete data"; destructive: true; onClicked: { app.finishSession(window.endedSessionId, "delete"); endedDialog.close() } }
                QuietButton { text: "Seed"; enabled: app.seedMinutes > 0; onClicked: { app.finishSession(window.endedSessionId, "seed"); endedDialog.close() } }
            }
        }
    }

    Connections {
        target: app
        function onPlaybackEnded(id) {
            window.endedSessionId = id
            endedDialog.open()
        }
    }
}
