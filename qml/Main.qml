// qmllint disable unqualified
// The app object is supplied by the C++ context property contract.
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import QtQuick.Window
import QtCore as Core

ApplicationWindow {
    id: window
    width: 1060
    height: 700
    minimumWidth: 800
    minimumHeight: 520
    visible: true
    title: "BitFly" + (Qt.application.version.length ? " " + Qt.application.version : "") + "  ·  Stream torrents seamlessly"
    color: Theme.window
    font.family: Theme.fontFamily
    font.pixelSize: 14
    palette.window: Theme.window
    palette.windowText: Theme.ink
    palette.text: Theme.ink
    palette.buttonText: Theme.ink
    palette.button: Theme.raised
    palette.link: Theme.accent
    palette.linkVisited: Theme.accentHover
    palette.toolTipBase: Theme.surface
    palette.toolTipText: Theme.ink
    palette.accent: Theme.accent
    palette.highlight: Theme.accent
    palette.highlightedText: Theme.accentInk
    palette.base: Theme.surface

    property string page: "Home"
    function navigate(destination: string) {
        if (page === destination) return
        Theme.playSound("select")
        page = destination
    }
    property bool fanView: true
    property string artworkView: "poster"
    onArtworkViewChanged: if (settingsStore.item) settingsStore.item.artworkView = artworkView
    function useSavedArtwork(mode: string) {
        artworkView = mode === "frame" ? "frame" : "poster"
    }
    onFanViewChanged: if (settingsStore.item) settingsStore.item.fanView = fanView
    property string pendingRemovalId: ""
    property bool pendingRemovalIsLibrary: false
    property bool pendingHasFiles: false
    property string pendingRemovalName: ""
    property string pendingArtworkId: ""
    property var waitingForChoice: []
    readonly property FilePicker picker: filePicker.item as FilePicker
    readonly property SubtitlePicker subtitles: subtitleLoader.item as SubtitlePicker
    readonly property bool choosingFiles: picker?.visible ?? false
    readonly property bool dialogBusy: removeDialog.visible || endedDialog.visible
        || playerChooser.visible || torrentDialog.visible || artworkDialog.visible
        || playerFile.visible || cacheDialog.visible || (subtitles?.visible ?? false)

    // Metadata and player exits can arrive together. Keep the open prompt
    // bound to one torrent until the user has finished with it.
    function requestChoice(id: string, finished: bool) {
        if (finished ? endedDialog.visible && endedDialog.sessionId === id
                     : choosingFiles && picker.sessionId === id)
            return
        if (waitingForChoice.some(choice => choice.id === id && choice.finished === finished))
            return
        waitingForChoice.push({ id, finished })
        showNextChoice()
    }
    function showNextChoice() {
        if (choosingFiles || dialogBusy || themeReveal.busy) return
        while (waitingForChoice.length) {
            const choice = waitingForChoice.shift()
            const row = app.sessions.find(entry => entry.id === choice.id)
            if (!row) continue
            if (choice.finished) {
                endedDialog.sessionId = row.id
                endedDialog.sessionName = displayName(row)
                endedDialog.open()
            } else {
                filePicker.active = true
                picker.present(row)
            }
            return
        }
    }
    onDialogBusyChanged: if (!dialogBusy) Qt.callLater(showNextChoice)

    // Closed pickers retain their delegates and the previous file list. Release
    // them while the window's input delivery agent is still alive. Waiting for
    // the closed handler to return also lets a queued picker reuse the loader.
    function releasePickers() {
        if (!choosingFiles) filePicker.active = false
        if (!subtitles?.visible) subtitleLoader.active = false
    }
    onClosing: {
        filePicker.active = false
        subtitleLoader.active = false
    }

    function displayName(item) {
        return item.name || item.title || item.fileName || item.id || "Torrent"
    }
    function displayFile(item) {
        return item.fileName || item.media || ""
    }
    function requestSavedRemoval(entry) {
        pendingRemovalId = entry.id
        pendingRemovalName = displayName(entry)
        pendingRemovalIsLibrary = true
        pendingHasFiles = entry.available === true
        removeDialog.open()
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
        if (choosingFiles && !app.sessions.some(entry => entry.id === picker.sessionId))
            picker.close()
        if (endedDialog.visible && !app.sessions.some(entry => entry.id === endedDialog.sessionId))
            endedDialog.close()
        if (subtitles?.visible && !app.sessions.some(entry =>
                entry.id === subtitles.sessionId && entry.selected === subtitles.fileIndex))
            subtitles.close()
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
        enabled: window.page !== "Search" && !window.dialogBusy && !window.choosingFiles
        onActivated: {
            window.navigate("Library")
            magnetDock.focusSearch()
            libraryScroll.revealToolbar()
        }
    }
    Shortcut {
        sequence: "Ctrl+L"
        enabled: !window.dialogBusy && !window.choosingFiles
        onActivated: {
            window.navigate("Home")
            magnetDock.activate()
        }
    }
    Component.onCompleted: window.syncAll()
    Connections {
        target: app
        function onChanged() { window.syncAll() }
        function onFileSelectionRequested(id) { window.requestChoice(id, false) }
        function onPlaybackEnded(id) { window.requestChoice(id, true) }
    }

    Binding { target: Theme; property: "reducedMotion"; value: app.reducedMotion }
    readonly property bool lightEffects: typeof reducedEffects === "undefined" || reducedEffects
    Binding { target: Theme; property: "glass"; value: !window.lightEffects }
    Loader {
        id: settingsStore
        active: typeof preferencesLocation !== "undefined"
        sourceComponent: Core.Settings {
            location: preferencesLocation
            property bool dark: false
            property bool fanView: true
            property string artworkView: "poster"
            Component.onCompleted: {
                window.fanView = fanView
                Theme.dark = dark
                window.artworkView = ["poster", "frame", "title"].includes(artworkView) ? artworkView : "poster"
            }
        }
    }
    Connections {
        target: Theme
        function onDarkChanged() { if (settingsStore.item) settingsStore.item.dark = Theme.dark }
    }
    Shortcut { sequence: "Ctrl+1"; enabled: !window.choosingFiles && !window.dialogBusy; onActivated: window.navigate("Library") }
    Shortcut { sequence: "Ctrl+2"; enabled: !window.choosingFiles && !window.dialogBusy; onActivated: window.navigate("Queue") }
    Shortcut { sequence: "Ctrl+3"; enabled: !window.choosingFiles && !window.dialogBusy; onActivated: window.navigate("Search") }
    Shortcut { sequence: "Ctrl+4"; enabled: !window.choosingFiles && !window.dialogBusy; onActivated: window.navigate("Settings") }

    ThemeReveal {
        id: themeReveal
        objectName: "themeReveal"
        anchors.fill: parent
        z: 1000
        target: uiContent
        logo: window.page === "Home" ? bitGate : headerLogo
        onBusyChanged: if (!busy) Qt.callLater(window.showNextChoice)
        onSwitchRequested: Theme.dark = !Theme.dark
    }
    Rectangle {
        id: uiContent
        anchors.fill: parent
        color: Theme.window
        HoverHandler {
            id: ambientPointer
            blocking: false
            enabled: !Theme.reducedMotion && window.active
        }
        AmbientField {
            id: skyField
            objectName: "ambientField"
            anchors.fill: parent
            lightMode: window.lightEffects
            featured: window.page === "Home"
            beamY: pages.y + pages.height * .5 - 34 + pageOffset.y
            pointer: ambientPointer.point.position
            tracking: ambientPointer.enabled && ambientPointer.hovered
        }

        ColumnLayout {
            anchors.fill: parent
            anchors.leftMargin: 22
            anchors.rightMargin: 22
            anchors.bottomMargin: 16
            spacing: 0
            Item {
                Layout.fillWidth: true
                Layout.preferredHeight: window.height < 610 ? 70 : 86
                Row {
                    anchors.left: parent.left
                    anchors.leftMargin: 5
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: 10
                    LaunchReveal { id: headerLogo; width: 34; height: 34 }
                    Label {
                        text: "BitFly"
                        font.pixelSize: 21
                        font.weight: Font.Bold
                        font.letterSpacing: -0.6
                        anchors.verticalCenter: parent.verticalCenter
                        color: Theme.ink
                    }
                }
                GlassPill {
                    id: navigationBar
                    sky: skyField
                    fallback: Theme.raised
                    pressure: navHover.hovered ? 1 : 0
                    HoverHandler { id: navHover; blocking: false }
                    readonly property real buttonWidth: Math.min(112, Math.floor((parent.width - 244) / 5))
                    readonly property int selection: ["Home", "Library", "Queue", "Search", "Settings"].indexOf(window.page)
                    anchors.centerIn: parent
                    height: 48
                    width: 5 * buttonWidth + 10
                    Rectangle {
                        x: 5 + navigationBar.buttonWidth * navigationBar.selection
                        y: 5
                        height: 38
                        width: navigationBar.buttonWidth
                        radius: 19
                        color: Theme.dark ? Theme.raisedHover : Theme.surface
                        border.color: Theme.glass ? Qt.alpha(Theme.ink, 0.07) : Theme.line
                        Behavior on x { NumberAnimation { duration: Theme.reducedMotion ? 0 : 440; easing.type: Easing.InOutCubic } }
                    }
                    Row {
                        anchors.centerIn: parent
                        NavItem {
                            objectName: "navHome"
                            width: navigationBar.buttonWidth
                            label: "Home"
                            iconName: "home"
                            selected: window.page === label
                            onClicked: window.navigate(label)
                        }
                        NavItem {
                            objectName: "navLibrary"
                            width: navigationBar.buttonWidth
                            label: "Library"
                            iconName: "library"
                            selected: window.page === label
                            onClicked: window.navigate(label)
                        }
                        NavItem {
                            objectName: "navQueue"
                            width: navigationBar.buttonWidth
                            label: "Queue"
                            iconName: "queue"
                            selected: window.page === label
                            onClicked: window.navigate(label)
                        }
                        NavItem {
                            objectName: "navSearch"
                            width: navigationBar.buttonWidth
                            label: "Search"
                            iconName: "search"
                            selected: window.page === label
                            onClicked: window.navigate(label)
                        }
                        NavItem {
                            objectName: "navSettings"
                            width: navigationBar.buttonWidth
                            label: "Settings"
                            iconName: "settings"
                            selected: window.page === label
                            onClicked: window.navigate(label)
                        }
                    }
                }
                ModeSwitch {
                    id: themeButton
                    objectName: "themeButton"
                    anchors.right: parent.right
                    anchors.rightMargin: 5
                    anchors.verticalCenter: parent.verticalCenter
                    onClicked: themeReveal.start(themeButton)
                }
            }

            Rectangle {
                id: banner
                z: 1
                readonly property bool isError: app.error.length > 0
                visible: isError || app.notice.length > 0
                Layout.fillWidth: true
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
                onCurrentIndexChanged: {
                    if (Theme.reducedMotion) {
                        pageArrival.stop()
                        pageOffset.y = 0
                        pages.opacity = 1
                    } else {
                        pageArrival.restart()
                    }
                }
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
                Layout.bottomMargin: magnetDock.visible ? 74 : 0
                currentIndex: window.page === "Home" ? 4 : window.page === "Queue" ? 1 : window.page === "Settings" ? 2 : window.page === "Search" ? 3 : 0
                Layout.fillWidth: true
                Layout.fillHeight: true

                Item {
                    GridView {
                        id: libraryScroll
                        WheelGlide {
                            id: libraryWheel
                            view: libraryScroll
                            enabled: !Theme.reducedMotion && libraryScroll.visible
                                     && libraryScroll.contentHeight > libraryScroll.height
                                     && !libraryScroll.shelfHeader?.overFan
                            onActiveChanged: if (active) libraryScroll.userHasScrolled = true
                            onStepped: forward => { if (!window.fanView) Theme.libraryStep(forward) }
                        }
                        objectName: "libraryRepeater"
                        anchors.fill: parent
                        bottomMargin: 6
                        maximumFlickVelocity: 3400
                        flickDeceleration: 2350
                        clip: true
                        readonly property var shelfHeader: headerItem
                        readonly property var tools: shelfHeader?.toolbar ?? null
                        readonly property var filteredRows: window.savedMatches(tools)
                        model: window.fanView ? [] : filteredRows
                        function revealToolbar() {
                            if (!tools?.visible) return
                            userHasScrolled = activeSessions.count > 0
                            contentY = headerItem.y + tools.y
                            returnToBounds()
                        }
                        boundsBehavior: Flickable.StopAtBounds
                        populate: Transition {
                            NumberAnimation { property: "opacity"; from: 0; to: 1; duration: Theme.fastMotion }
                        }
                        readonly property int columns: Math.max(2, Math.min(8, Math.floor(width / 188)))
                        cellWidth: width / columns
                        cellHeight: 122 + (window.artworkView === "title" ? 0 :
                            Math.ceil((cellWidth - 14) * (window.artworkView === "frame" ? 9 / 16 : 1.5)))
                        cacheBuffer: cellHeight
                        reuseItems: true
                        property bool userHasScrolled: false
                        // WheelGlide signals immediately. For native flicks, use the first
                        // movement in each direction, then distance rather than frame count.
                        property real lastTickY: 0
                        property int flickDirection: 0
                        onMovementStarted: {
                            userHasScrolled = true
                            flickDirection = 0
                        }
                        onContentYChanged: {
                            if (window.fanView || !moving || libraryWheel.travel.running) {
                                lastTickY = contentY
                                return
                            }
                            const distance = contentY - lastTickY
                            const direction = Math.sign(distance)
                            if (Math.abs(distance) < (direction === flickDirection ? 96 : 3)) return
                            lastTickY = contentY
                            flickDirection = direction
                            Theme.libraryStep(direction > 0)
                        }
                        ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
                        header: ColumnLayout {
                            property alias toolbar: savedTools
                            readonly property bool overFan: shelfLoader.active && fanPointer.hovered
                            width: libraryScroll.width
                            spacing: 14
                            onHeightChanged: {
                                if (!libraryScroll.userHasScrolled)
                                    Qt.callLater(function () { libraryScroll.positionViewAtBeginning() })
                            }
                            Label {
                                visible: activeSessions.count > 0
                                Layout.topMargin: 6
                                text: "In progress"
                                font.weight: Font.DemiBold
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
                                    readonly property int columns: Math.max(1, Math.min(3, Math.floor(width / 348)))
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
                                            onChooseRequested: window.requestChoice(rowId, false)
                                            onSubtitlesRequested: (id, fileIndex, fileName) => {
                                                subtitleLoader.active = true
                                                window.subtitles.present(id, fileIndex, fileName)
                                            }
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
                                Layout.preferredHeight: Math.max(210, libraryScroll.height - 20)
                                ColumnLayout {
                                    anchors.centerIn: parent
                                    spacing: 12
                                    NavIcon {
                                        Layout.alignment: Qt.AlignHCenter
                                        Layout.preferredWidth: 33
                                        Layout.preferredHeight: 33
                                        name: "library"
                                        color: Theme.secondary
                                    }
                                    Label {
                                        Layout.alignment: Qt.AlignHCenter
                                        text: "No saved streams yet"
                                        color: Theme.ink
                                        font.pixelSize: 23
                                        font.weight: Font.DemiBold
                                    }
                                    QuietButton {
                                        Layout.alignment: Qt.AlignHCenter
                                        text: "Add a stream"
                                        iconName: "magnet"
                                        onClicked: { window.page = "Home"; magnetDock.activate() }
                                    }
                                }
                            }

                            LibraryToolbar {
                                id: savedTools
                                query: magnetDock.query
                                artworkView: window.artworkView
                                onArtworkViewRequested: mode => {
                                    window.artworkView = mode
                                    Qt.callLater(libraryScroll.revealToolbar)
                                }
                                onClearQuery: magnetDock.resetSearch()
                                visible: total > 0
                                Layout.fillWidth: true
                                total: window.savedRows.length
                                matches: libraryScroll.filteredRows.length
                                fanView: window.fanView
                                onSwitchView: {
                                    window.fanView = !window.fanView
                                    Qt.callLater(libraryScroll.revealToolbar)
                                }
                                onCriteriaChanged: Qt.callLater(libraryScroll.revealToolbar)
                            }
                            Loader {
                                id: shelfLoader
                                Layout.fillWidth: true
                                Layout.preferredHeight: Math.max(288, Math.min(630, libraryScroll.height - savedTools.height - 20))
                                visible: active
                                active: window.fanView && libraryScroll.filteredRows.length > 0
                                HoverHandler { id: fanPointer; blocking: false }
                                sourceComponent: DriftShelf {
                                    id: fan
                                    objectName: "driftShelf"
                                    entries: libraryScroll.filteredRows
                                    artworkView: window.artworkView
                                    onArtworkModeRequested: (id, mode) => window.useSavedArtwork(mode)
                                    onResetCoverRequested: id => { app.resetLibraryArtwork(id); window.artworkView = "poster" }
                                    onPlayRequested: id => app.relaunch(id)
                                    onArtworkRequested: id => { window.pendingArtworkId = id; artworkDialog.open() }
                                    onRevealRequested: id => app.revealSession(id)
                                    onRemoveRequested: id => window.requestSavedRemoval(fan.currentEntry)
                                }
                            }
                            Rectangle {
                                visible: window.savedRows.length > 0 && libraryScroll.filteredRows.length === 0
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
                                artworkView: window.artworkView
                                onArtworkModeRequested: (id, mode) => window.useSavedArtwork(mode)
                                onResetCoverRequested: id => { app.resetLibraryArtwork(id); window.artworkView = "poster" }
                                onPlayRequested: id => app.relaunch(id)
                                onArtworkRequested: id => { window.pendingArtworkId = id; artworkDialog.open() }
                                onRevealRequested: id => app.revealSession(id)
                                onRemoveRequested: id => window.requestSavedRemoval(shelfCell.modelData)
                            }
                        }
                    }
                }
                DeferredPage { sourceComponent: QueuePage {} }
                DeferredPage {
                    sourceComponent: PreferencesPage {
                        onChooseFolder: cacheDialog.open()
                        onChoosePlayer: playerChooser.open()
                    }
                }
                DeferredPage {
                    sourceComponent: SearchPage {
                        controller: app
                        shortcutsEnabled: !window.choosingFiles && !window.dialogBusy
                        onStreamChosen: window.page = "Library"
                    }
                }
                Item {
                    objectName: "homePage"
                    LaunchReveal {
                        id: bitGate
                        anchors.centerIn: parent
                        anchors.verticalCenterOffset: -34
                        width: window.height < 610 ? 72 : 86
                        height: width
                    }
                    ColumnLayout {
                        anchors.horizontalCenter: parent.horizontalCenter
                        anchors.top: bitGate.bottom
                        anchors.topMargin: 20
                        spacing: 8
                        Label {
                            Layout.alignment: Qt.AlignHCenter
                            text: "Ready to stream"
                            color: Theme.ink
                            font.pixelSize: 29
                            font.letterSpacing: -0.7
                            font.weight: Font.DemiBold
                        }
                        Label {
                            Layout.alignment: Qt.AlignHCenter
                            text: "Paste a magnet link below or open a torrent file."
                            color: Theme.secondary
                            font.pixelSize: 15
                        }
                    }
                }
            }
        }

        MagnetDock {
            id: magnetDock
            sky: skyField
            objectName: "magnetDock"
            visible: window.page === "Home" || window.page === "Library"
            library: window.page === "Library"
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.bottom: parent.bottom
            anchors.bottomMargin: 24
            onSubmit: value => {
                app.openInput(value)
                window.page = "Library"
                libraryScroll.positionViewAtBeginning()
            }
            onCriteriaChanged: Qt.callLater(libraryScroll.revealToolbar)
            onBrowse: torrentDialog.open()
        }
    }

    Loader {
        id: filePicker
        active: false
        sourceComponent: FilePicker {
            onSubmitted: (id, indices, playNow) => {
                if (!app.submitFiles(id, indices, playNow)) {
                    showError(app.error || "Check your selection and try again.")
                    return
                }
                Theme.playSound("confirm")
                close()
                window.page = playNow ? "Library" : "Queue"
                if (playNow) libraryScroll.positionViewAtBeginning()
            }
            onClosed: {
                Qt.callLater(window.releasePickers)
                Qt.callLater(window.showNextChoice)
            }
        }
    }
    Loader {
        id: subtitleLoader
        active: false
        sourceComponent: SubtitlePicker {
            controller: app
            onClosed: Qt.callLater(window.releasePickers)
        }
    }
    FileDialog {
        id: torrentDialog
        title: "Open torrent file"
        nameFilters: ["Torrent files (*.torrent)"]
        fileMode: FileDialog.OpenFile
        onAccepted: {
            magnetDock.cancel()
            app.openTorrent(selectedFile)
            Theme.playSound("confirm")
            window.page = "Library"
            libraryScroll.positionViewAtBeginning()
        }
    }
    FileDialog {
        id: artworkDialog
        title: "Choose library artwork"
        nameFilters: ["Images (*.png *.jpg *.jpeg *.webp)"]
        fileMode: FileDialog.OpenFile
        onAccepted: {
            if (app.setLibraryArtwork(window.pendingArtworkId, selectedFile))
                window.artworkView = "poster"
        }
    }
    PlayerChooser {
        id: playerChooser
        objectName: "playerChooser"
        controller: app
        onBrowse: playerFile.open()
    }
    FileDialog {
        id: playerFile
        title: "Choose a trusted media player for BitFly"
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
                onToggled: Theme.playSound(checked ? "select" : "back")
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
                QuietButton { objectName: "cancelRemoval"; text: "Cancel"; soundCue: "back"; onClicked: removeDialog.close() }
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
        objectName: "playbackEndedDialog"
        property string sessionId: ""
        property string sessionName: ""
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
                objectName: "finishedTorrent"
                text: endedDialog.sessionName
                textFormat: Text.PlainText
                color: Theme.ink
                font.pixelSize: 15
                font.weight: Font.DemiBold
                wrapMode: Text.Wrap
                maximumLineCount: 3
                elide: Text.ElideMiddle
                Layout.fillWidth: true
            }
            Label {
                text: app.seedMinutes > 0
                    ? "Keep the files, delete them, or share with peers for " + app.seedMinutes + (app.seedMinutes === 1 ? " minute." : " minutes.")
                    : "Keep the files in your library or delete them from this device."
                color: Theme.secondary
                font.pixelSize: 12
                wrapMode: Text.Wrap
                Layout.fillWidth: true
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                Item { Layout.fillWidth: true }
                QuietButton { objectName: "keepFinished"; text: "Keep"; onClicked: endedDialog.finish("keep") }
                QuietButton {
                    objectName: "deleteFinished"
                    text: "Delete data"
                    destructive: true
                    onClicked: endedDialog.finish("delete")
                }
                QuietButton {
                    objectName: "seedFinished"
                    text: "Seed"
                    visible: app.seedMinutes > 0
                    onClicked: if (app.seedMinutes > 0) endedDialog.finish("seed")
                }
            }
        }
        function finish(action: string) {
            if (!opened) return
            app.finishSession(sessionId, action)
            close()
        }
    }
}
