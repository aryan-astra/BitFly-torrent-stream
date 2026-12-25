// qmllint disable unqualified
// C++ exposes the app controller and releaseHistory as context properties.
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "SubtitleLanguages.js" as Languages

Item {
    id: root
    signal chooseFolder()
    signal choosePlayer()

    component SectionTab: TabButton {
        id: tab
        required property string iconName
        width: tabs.availableWidth
        implicitHeight: 38
        leftPadding: 12
        hoverEnabled: true
        onClicked: Theme.playSound("select")
        function selectAdjacent(step) {
            Theme.playSound("select")
            const next = (TabBar.index + step + tabs.count) % tabs.count
            tabs.setCurrentIndex(next)
            tabs.itemAt(next).forceActiveFocus(Qt.TabFocusReason)
        }
        Keys.onUpPressed: selectAdjacent(-1)
        Keys.onDownPressed: selectAdjacent(1)
        contentItem: Row {
            spacing: 9
            NavIcon {
                anchors.verticalCenter: parent.verticalCenter
                width: 18
                height: 18
                name: tab.iconName
                color: tab.checked ? Theme.accent : Theme.secondary
            }
            Text {
                anchors.verticalCenter: parent.verticalCenter
                text: tab.text
                font.family: Theme.fontFamily
                font.pixelSize: 14
                font.weight: Font.DemiBold
                color: tab.checked || tab.hovered ? Theme.ink : Theme.secondary
            }
        }
        background: Rectangle {
            radius: Theme.radius
            color: tab.checked ? Theme.surface : Theme.raisedHover
            opacity: tab.checked || tab.hovered || tab.visualFocus ? 1 : 0
            border.color: tab.visualFocus ? Theme.accent : Theme.edge
            border.width: tab.visualFocus ? 2 : 1
            Behavior on opacity { NumberAnimation { duration: Theme.fastMotion } }
        }
    }

    component Group: SettingsCard {
        color: "transparent"
        border.width: 0
    }

    component Divider: Rectangle {
        Layout.fillWidth: true
        Layout.leftMargin: 20
        Layout.rightMargin: 20
        implicitHeight: 1
        color: Theme.line
    }

    component ReleaseText: Text {
        Layout.fillWidth: true
        textFormat: Text.PlainText
        font.family: Theme.fontFamily
        font.pixelSize: 14
        color: Theme.secondary
        wrapMode: Text.Wrap
        Accessible.role: Accessible.StaticText
    }

    component ReleaseEntry: ColumnLayout {
        id: entry
        required property var modelData
        required property int index
        Layout.fillWidth: true
        spacing: 6

        Rectangle {
            visible: entry.index > 0
            Layout.fillWidth: true
            Layout.topMargin: 10
            Layout.bottomMargin: 10
            implicitHeight: 1
            color: Theme.line
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: 10
            ReleaseText {
                Layout.fillWidth: false
                text: entry.modelData.version
                color: Theme.ink
                font.pixelSize: 15
                font.weight: Font.DemiBold
            }
            ReleaseText {
                text: entry.modelData.title
                font.weight: Font.DemiBold
            }
        }
        Repeater {
            model: entry.modelData.changes
            delegate: ReleaseText {
                required property string modelData
                leftPadding: 16
                text: modelData
                Rectangle {
                    x: 3
                    y: 8
                    width: 4
                    height: 4
                    radius: 2
                    color: Theme.faint
                }
            }
        }
    }

    component Section: ScrollView {
        id: view
        default property alias rows: body.data
        property WheelGlide glide: WheelGlide {
            parent: view.contentItem
            view: parent as Flickable
        }
        contentWidth: availableWidth
        contentHeight: body.implicitHeight
        clip: true
        Window.onActiveFocusItemChanged: {
            const item = view.Window.activeFocusItem
            const viewport = view.contentItem as Flickable
            if (!view.activeFocus || !item || item === view || !viewport || viewport.contentHeight <= viewport.height)
                return
            const y = item.mapToItem(body, 0, 0).y
            const bottom = y + item.height + 12
            if (y < viewport.contentY + 12)
                viewport.contentY = Math.max(0, y - 12)
            else if (bottom > viewport.contentY + viewport.height)
                viewport.contentY = Math.min(viewport.contentHeight, bottom) - viewport.height
        }
        ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
        ScrollBar.vertical: ScrollBar {
            parent: view
            x: view.width - width - 2
            y: 10
            height: view.availableHeight - 20
            visible: policy !== ScrollBar.AlwaysOff && size < 1
            background: Item {}
            contentItem: Rectangle {
                implicitWidth: 5
                radius: 3
                color: Theme.line
            }
        }
        ColumnLayout {
            id: body
            width: view.availableWidth
            spacing: 0
        }
    }

    component SpeedLimit: SettingSpinBox {
        implicitWidth: 166
        from: 0
        to: 102400
        editable: true
        textFromValue: value => value === 0 ? "Unlimited" : value + " KiB/s"
        valueFromText: text => text === "Unlimited" ? 0 : parseInt(text)
    }

    component StreamValue: SettingSpinBox {
        implicitWidth: 190
        implicitHeight: 40
        font.pixelSize: 15
        editable: true
    }

    component ToggleRow: SettingRow {
        id: row
        property alias toggleName: toggle.objectName
        property alias checked: toggle.checked
        signal toggled()
        SlideToggle {
            id: toggle
            Accessible.name: row.title
            Accessible.description: row.detail || row.hint
            onToggled: row.toggled()
        }
    }

    Rectangle {
        id: panel
        anchors.horizontalCenter: parent.horizontalCenter
        y: Math.round((parent.height - height) * 0.26)
        width: Math.min(parent.width, 742)
        height: Math.min(parent.height, 486)
        radius: Theme.radiusLarge
        color: Theme.panel
        border.color: Theme.edge

        Rectangle {
            id: rail
            x: 1
            y: 1
            width: 164
            height: parent.height - 2
            topLeftRadius: panel.radius - 1
            bottomLeftRadius: panel.radius - 1
            color: Qt.alpha(Theme.raised, Theme.glass ? 0.58 : 0.78)
            Rectangle { anchors.right: parent.right; height: parent.height; width: 1; color: Theme.line }

            Text {
                x: 20
                y: 17
                text: "Preferences"
                color: Theme.ink
                font.family: Theme.fontFamily
                font.weight: Font.DemiBold
                font.pixelSize: 17
            }
            TabBar {
                id: tabs
                objectName: "settingsTabs"
                x: 10
                y: 56
                width: parent.width - 20
                height: 4 * 38 + 3 * spacing
                spacing: 4
                Accessible.name: "Settings sections"
                background: Item {}
                contentItem: ListView {
                    model: tabs.contentModel
                    currentIndex: tabs.currentIndex
                    spacing: tabs.spacing
                    interactive: false
                }
                SectionTab { text: "General"; iconName: "settings" }
                SectionTab { text: "Network"; iconName: "network" }
                SectionTab { text: "Advanced"; iconName: "activity" }
                SectionTab { text: "Updates"; iconName: "download" }
            }

            DonateButton {
                id: donate
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.bottom: parent.bottom
                anchors.bottomMargin: 16
                onClicked: Theme.playSound("press")
            }
            ColumnLayout {
                anchors.bottom: donate.top
                anchors.bottomMargin: 16
                anchors.horizontalCenter: parent.horizontalCenter
                width: parent.width - 40
                spacing: 2
                visible: y > tabs.y + tabs.height
                Text {
                    text: "Storage used"
                    font.family: Theme.fontFamily
                    font.pixelSize: 13
                    color: Theme.secondary
                }
                Text {
                    Layout.fillWidth: true
                    text: Theme.humanSize(app.cacheBytes)
                    font.family: Theme.fontFamily
                    font.pixelSize: 17
                    font.weight: Font.DemiBold
                    color: Theme.ink
                    wrapMode: Text.Wrap
                }
            }
        }

        StackLayout {
            anchors.left: rail.right
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.bottom: parent.bottom
            anchors.margins: 1
            currentIndex: tabs.currentIndex

            Section {
                Group {
                    title: "Playback & downloads"
                    SettingRow {
                        title: app.playerPath.length ? "Media player · " + app.playerName : "Media player"
                        detail: "Choose any installed media player (.exe)." + (app.playerPath.length ? "\n" + app.playerPath : "")
                        hint: "BitFly uses VLC by default. Other players need to support HTTP streams."
                        LinkButton {
                            visible: !app.vlcPath.length
                            text: "Get VLC"
                            onClicked: Qt.openUrlExternally("https://www.videolan.org/vlc/")
                        }
                        QuietButton {
                            objectName: "choosePlayerButton"
                            text: "Choose player…"
                            onClicked: root.choosePlayer()
                        }
                    }
                    SettingRow {
                        title: "Download folder"
                        detail: app.cachePath
                        hint: "New downloads go in a torrents subfolder here. Current streams stay where they are."
                        IconButton {
                            iconName: "folder"
                            hint: "Open download folder"
                            onClicked: app.openStorageFolder()
                        }
                        QuietButton { text: "Change folder…"; onClicked: root.chooseFolder() }
                    }
                    ToggleRow {
                        toggleName: "storageSaverToggle"
                        title: "Storage Saver"
                        detail: "Keep new streams in memory. Older parts drop out as you watch."
                        hint: "Existing downloads stay on disk. Rewinding or reopening may need peers and use more data. You won’t have an offline copy."
                        checked: app.storageSaver
                        onToggled: app.storageSaver = checked
                    }
                }
                Divider {}
                Group {
                    title: "Subtitles"
                    SettingRow {
                        title: "Preferred language"
                        PolishedCombo {
                            objectName: "subtitleLanguage"
                            Accessible.name: "Preferred subtitle language"
                            model: Languages.names
                            currentIndex: Math.max(0, Languages.codes.indexOf(app.subtitleLanguage))
                            onActivated: index => app.subtitleLanguage = Languages.codes[index]
                        }
                    }
                    ToggleRow {
                        toggleName: "autoSubtitlesToggle"
                        title: "Find missing subtitles"
                        detail: "Send the title, episode and language to TheSubtitleDB when no subtitles are detected."
                        hint: "BitFly will attach the best match. Use the CC button on a stream to choose a different file."
                        checked: app.autoSubtitles
                        onToggled: app.autoSubtitles = checked
                    }
                }
                Divider {}
                Group {
                    title: "Library & interface"
                    ToggleRow {
                        toggleName: "previewToggle"
                        title: "Video previews"
                        detail: "Use VLC to save a still frame while you stream."
                        hint: "Turning this off keeps the previews you already have."
                        checked: app.generatePreviews
                        onToggled: app.generatePreviews = checked
                    }
                    ToggleRow {
                        toggleName: "reducedMotionToggle"
                        title: "Reduce motion"
                        detail: "Stop background animations and shorten transitions."
                        checked: app.reducedMotion
                        onToggled: app.reducedMotion = checked
                    }
                }
            }

            Section {
                id: network
                property bool revealCloudflare: false
                onContentHeightChanged: {
                    if (!revealCloudflare) return
                    revealCloudflare = false
                    const viewport = contentItem as Flickable
                    // Leave a little of the section's bottom padding below the fold.
                    viewport.contentY = Math.max(0, contentHeight - availableHeight - 10)
                }

                Group {
                    title: "Connection limits"
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 16
                        SettingRow {
                            Layout.preferredWidth: 1
                            title: "Download"
                            hint: "Limit download speed to leave room for other apps. Set to 0 for unlimited speed."
                            SpeedLimit {
                                Accessible.name: "Download limit in KiB per second"
                                stepSize: 256
                                value: app.downloadLimitKiB
                                onValueModified: app.downloadLimitKiB = value
                            }
                        }
                        SettingRow {
                            Layout.preferredWidth: 1
                            title: "Upload"
                            hint: "Limit upload speed while downloading or seeding. Set to 0 for unlimited speed."
                            SpeedLimit {
                                Accessible.name: "Upload limit in KiB per second"
                                stepSize: 16
                                value: app.uploadLimitKiB
                                onValueModified: app.uploadLimitKiB = value
                            }
                        }
                        SettingRow {
                            Layout.preferredWidth: 1
                            title: "Peers"
                            hint: "The most peers BitFly can use across all streams. More peers use more memory."
                            SettingSpinBox {
                                Accessible.name: "Maximum peer connections"
                                implicitWidth: 166
                                from: 20
                                to: 1000
                                stepSize: 10
                                value: app.connectionLimit
                                editable: true
                                onValueModified: app.connectionLimit = value
                                textFromValue: value => value.toString()
                                valueFromText: text => parseInt(text)
                            }
                        }
                    }
                }
                Divider {}
                Group {
                    title: "Connections"
                    ToggleRow {
                        title: "Find peers with DHT"
                        hint: "Look for peers without a tracker. Private torrents keep their tracker rules."
                        checked: app.dhtEnabled
                        onToggled: app.dhtEnabled = checked
                    }
                    ToggleRow {
                        title: "Find peers on this network"
                        hint: "Other devices on your local network can see which torrents you’re sharing."
                        checked: app.localDiscoveryEnabled
                        onToggled: app.localDiscoveryEnabled = checked
                    }
                    ToggleRow {
                        title: "Automatic port mapping"
                        hint: "Ask your router to open a port for incoming connections using UPnP or NAT-PMP."
                        checked: app.portMappingEnabled
                        onToggled: app.portMappingEnabled = checked
                    }
                    Divider {
                        Layout.leftMargin: 0
                        Layout.rightMargin: 0
                    }
                    ToggleRow {
                        toggleName: "cloudflareToggle"
                        title: "Cloudflare One Client"
                        detail: "Show Cloudflare controls in BitFly."
                        hint: "BitFly checks the client’s status when you enable this. Your VPN connection stays as it is."
                        checked: app.cloudflareEnabled
                        onToggled: {
                            network.revealCloudflare = checked
                            app.cloudflareEnabled = checked
                        }
                    }
                    SettingRow {
                        visible: app.cloudflareEnabled
                        title: "Device connection"
                        detail: app.cloudflareStatus
                        hint: "Finish setup in the Cloudflare app before connecting."
                        QuietButton {
                            objectName: "refreshCloudflare"
                            text: app.cloudflareBusy ? "Checking…" : "Refresh"
                            enabled: !app.cloudflareBusy
                            onClicked: app.refreshCloudflare()
                        }
                        QuietButton {
                            text: app.cloudflareInstalled ? "Open client" : "Get client"
                            onClicked: app.cloudflareInstalled ? app.openCloudflareClient() : app.openCloudflareDownload()
                        }
                    }
                    SettingRow {
                        visible: app.cloudflareEnabled && app.cloudflareInstalled
                        title: "Connection"
                        detail: "Changes apply to the whole device."
                        QuietButton { text: "Connect"; enabled: !app.cloudflareBusy; onClicked: app.connectCloudflare() }
                        QuietButton { text: "Disconnect"; enabled: !app.cloudflareBusy; onClicked: app.disconnectCloudflare() }
                    }
                    SettingRow {
                        visible: app.cloudflareEnabled && app.cloudflareInstalled
                        title: "Change mode"
                        hint: "DNS modes cover lookups. Traffic modes route supported traffic through Cloudflare. Your organisation may limit these choices."
                        PolishedCombo {
                            id: cloudflareMode
                            Accessible.name: "Cloudflare connection mode"
                            implicitWidth: 220
                            textRole: "label"
                            valueRole: "mode"
                            model: [
                                { label: "DNS · HTTPS", mode: "doh" },
                                { label: "DNS · TLS", mode: "dot" },
                                { label: "Traffic + DNS · HTTPS", mode: "warp+doh" },
                                { label: "Traffic + DNS · TLS", mode: "warp+dot" },
                                { label: "Traffic only", mode: "tunnel_only" }
                            ]
                            currentIndex: -1
                            placeholderText: "Choose a mode…"
                            enabled: !app.cloudflareBusy
                            onActivated: {
                                app.setCloudflareMode(cloudflareMode.currentValue)
                                cloudflareMode.currentIndex = -1
                            }
                        }
                    }
                }
            }

            Section {
                Group {
                    title: "Streaming"
                    SettingRow {
                        title: "Read-ahead buffer"
                        detail: "How much video to download ahead of playback."
                        hint: "A larger buffer can help when your connection slows down. Try increasing it if playback often pauses."
                        StreamValue {
                            Accessible.name: "Read-ahead buffer in MiB"
                            from: 8
                            to: 8192
                            stepSize: 8
                            value: app.streamAheadMiB
                            onValueModified: app.streamAheadMiB = value
                            textFromValue: value => value + " MiB"
                            valueFromText: text => parseInt(text)
                        }
                    }
                    SettingRow {
                        title: "Seed after playback"
                        detail: "How long to share a file if you choose to seed it."
                        hint: "Seeding uploads parts of the file to other people. Set to 0 to turn off the option."
                        StreamValue {
                            Accessible.name: "Seed duration in minutes"
                            from: 0
                            to: 1440
                            stepSize: 5
                            value: app.seedMinutes
                            onValueModified: app.seedMinutes = value
                            textFromValue: value => value === 0 ? "Off" : value + " min"
                            valueFromText: text => text === "Off" ? 0 : parseInt(text)
                        }
                    }
                }
                Divider {}
                Group {
                    title: "Diagnostics"
                    ToggleRow {
                        toggleName: "diagnosticsToggle"
                        title: "Show stream details"
                        detail: app.advanced
                            ? app.connectionLimit + " peer slots  ·  " + app.streamAheadMiB + " MiB read-ahead  ·  "
                              + (app.uploadLimitKiB ? app.uploadLimitKiB + " KiB/s upload limit" : "Unlimited uploads")
                            : "See peer counts, download speeds and buffer levels here."
                        checked: app.advanced
                        onToggled: app.advanced = checked
                    }
                    Label {
                        visible: app.advanced && !app.sessions.length
                        text: "No active streams"
                        color: Theme.faint
                        font.family: Theme.fontFamily
                        font.pixelSize: 13
                    }
                    Repeater {
                        model: root.visible && tabs.currentIndex === 2 && app.advanced ? app.sessions.length : 0
                        delegate: SettingRow {
                            required property int index
                            readonly property var session: app.sessions[index] ?? ({})
                            title: session.name || session.fileName || "Stream"
                            detail: (session.peers === 1 ? "1 peer" : (session.peers || 0) + " peers")
                                    + "  ·  " + Theme.humanSize(session.rate) + "/s down  ·  "
                                    + Theme.humanSize(session.uploadRate) + "/s up  ·  "
                                    + Math.round((session.buffer || 0) * 100) + "% startup buffer"
                        }
                    }
                }
            }

            Section {
                id: updates
                objectName: "updateSection"
                ScrollBar.vertical.policy: ScrollBar.AlwaysOff
                readonly property bool direct: app.updateMode === "velopack"
                readonly property bool portable: app.updateMode === "portable"
                readonly property bool hasRelease: direct && app.availableVersion.length > 0
                readonly property Flickable viewport: contentItem as Flickable
                glide: WheelGlide {
                    parent: updates.viewport
                    view: updates.viewport
                    // Keep wheel steps active after touch input, even with motion disabled.
                    enabled: updates.visible && updates.contentHeight > updates.availableHeight
                    travel.duration: Theme.fastMotion
                }

                function scrollTo(y, animate = false) {
                    glide.travel.stop()
                    viewport.cancelFlick()
                    const target = Math.max(0, Math.min(y, contentHeight - availableHeight))
                    if (animate && !Theme.reducedMotion && target !== viewport.contentY) {
                        glide.travel.from = viewport.contentY
                        glide.travel.to = target
                        glide.travel.start()
                    } else {
                        viewport.contentY = target
                    }
                }

                property bool revealChangelog: false
                onContentHeightChanged: {
                    if (!revealChangelog) return
                    revealChangelog = false
                    // Wait for the wrapping text to take its final height.
                    Qt.callLater(() => {
                        const latest = releases.itemAt(0)
                        if (!latest) return
                        const bottom = history.y + latest.height + 16
                        if (bottom > viewport.contentY + availableHeight)
                            scrollTo(changelog.y - 8, true)
                    })
                }

                Keys.onPressed: event => {
                    const y = viewport.contentY
                    const page = availableHeight - 40
                    switch (event.key) {
                    case Qt.Key_Up: scrollTo(y - 40); break
                    case Qt.Key_Down: scrollTo(y + 40); break
                    case Qt.Key_PageUp: scrollTo(y - page); break
                    case Qt.Key_PageDown: scrollTo(y + page); break
                    case Qt.Key_Home: scrollTo(0); break
                    case Qt.Key_End: scrollTo(contentHeight); break
                    default: return
                    }
                    event.accepted = true
                }

                RowLayout {
                    Layout.fillWidth: true
                    Layout.margins: 20
                    Layout.topMargin: 16
                    spacing: 12
                    ReleaseText {
                        objectName: "installedVersion"
                        text: "Version " + Qt.application.version
                        font.pixelSize: 17
                        font.weight: Font.DemiBold
                        color: Theme.ink
                        Accessible.name: "Installed version " + Qt.application.version
                    }
                    ReleaseText {
                        Layout.fillWidth: false
                        visible: updates.direct || updates.portable
                        text: updates.direct ? "Stable channel" : "Portable ZIP"
                        font.pixelSize: 13
                        color: Theme.faint
                    }
                }
                Divider {}
                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.margins: 20
                    spacing: 6
                    ReleaseText {
                        id: status
                        objectName: "updateStatus"
                        text: updates.direct ? app.updateMessage || "Ready to check for updates"
                            : updates.portable ? "Update manually" : "Microsoft Store manages updates."
                        font.pixelSize: 16
                        font.weight: Font.DemiBold
                        color: Theme.ink
                        onTextChanged: if (status.visible) Accessible.announce(status.text)
                    }
                    ReleaseText {
                        id: instructions
                        text: updates.portable ? "Download and extract the latest ZIP.\nClose BitFly, then replace the app folder with the extracted files."
                            : !updates.direct ? "Open the Store to check for a newer version."
                            : updates.hasRelease ? "Installing stops playback and restarts BitFly."
                            : "BitFly checks at launch. You choose when to download and install."
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        Layout.topMargin: 6
                        visible: updates.direct && app.updateBusy && (updates.hasRelease || !Theme.reducedMotion)
                        spacing: 12
                        ProgressBar {
                            objectName: "updateProgress"
                            Layout.fillWidth: true
                            indeterminate: !updates.hasRelease
                            value: app.updateProgress
                            palette.dark: Theme.accent
                            palette.midlight: Theme.line
                            Accessible.name: indeterminate ? "Checking for updates" : "Update download progress"
                        }
                        ReleaseText {
                            Layout.fillWidth: false
                            visible: updates.hasRelease
                            text: Math.round(app.updateProgress * 100) + "%"
                            font.pixelSize: 13
                            Accessible.ignored: true
                        }
                    }
                    GridLayout {
                        Layout.topMargin: 12
                        Layout.alignment: Qt.AlignLeft
                        visible: updates.direct || updates.portable
                        columns: updates.availableWidth < 360 ? 1 : 2
                        columnSpacing: 8
                        rowSpacing: 8
                        QuietButton {
                            objectName: "openReleases"
                            visible: updates.portable
                            text: "View latest release"
                            Accessible.description: "Open the latest BitFly release on GitHub"
                            iconName: "external"
                            highlighted: true
                            onClicked: Qt.openUrlExternally(app.releaseUrl)
                        }
                        QuietButton {
                            objectName: "downloadUpdate"
                            visible: updates.hasRelease && !app.updateReady
                            text: "Download update"
                            iconName: "download"
                            enabled: !app.updateBusy
                            highlighted: true
                            onClicked: app.downloadUpdate()
                        }
                        QuietButton {
                            objectName: "installUpdate"
                            visible: updates.direct && app.updateReady
                            text: "Install and restart"
                            Accessible.description: instructions.text
                            enabled: !app.updateBusy
                            highlighted: true
                            onClicked: app.installUpdate()
                        }
                        QuietButton {
                            objectName: "checkForUpdates"
                            visible: updates.direct
                            text: updates.hasRelease ? "Check again" : "Check for updates"
                            iconName: "retry"
                            enabled: !app.updateBusy
                            highlighted: !updates.hasRelease
                            onClicked: app.checkUpdates()
                        }
                    }
                    ReleaseText {
                        Layout.topMargin: 8
                        visible: updates.direct || updates.portable
                        text: "Windows may flag direct downloads because they’re unsigned."
                        font.pixelSize: 13
                        color: Theme.faint
                    }
                }
                Divider { visible: changelog.visible }
                QuietButton {
                    id: changelog
                    objectName: "changelogToggle"
                    visible: releaseHistory.length > 0
                    Layout.fillWidth: true
                    Layout.margins: 8
                    implicitHeight: 40
                    flat: true
                    scale: 1
                    text: "Changelog"
                    checkable: true
                    Accessible.description: checked ? "Expanded. Scroll to read earlier changes." : "Show release notes"
                    Keys.onReturnPressed: event => { if (!event.isAutoRepeat) click() }
                    Keys.onEnterPressed: event => { if (!event.isAutoRepeat) click() }
                    onCheckedChanged: {
                        updates.revealChangelog = checked
                        if (!checked) updates.scrollTo(0)
                    }
                    contentItem: RowLayout {
                        spacing: 8
                        ReleaseText {
                            text: changelog.text
                            font.pixelSize: 16
                            font.weight: Font.DemiBold
                            color: Theme.ink
                            Accessible.ignored: true
                        }
                        ReleaseText {
                            Layout.fillWidth: false
                            text: releaseHistory.length === 1 ? "1 entry" : releaseHistory.length + " entries"
                            font.pixelSize: 13
                            color: Theme.faint
                            Accessible.ignored: true
                        }
                        NavIcon {
                            name: "down"
                            color: Theme.secondary
                            Layout.preferredWidth: 18
                            Layout.preferredHeight: 18
                            rotation: changelog.checked ? 180 : 0
                            Behavior on rotation {
                                NumberAnimation { duration: Theme.fastMotion; easing.type: Easing.OutCubic }
                            }
                        }
                    }
                }
                ColumnLayout {
                    id: history
                    objectName: "changelogBody"
                    Layout.fillWidth: true
                    Layout.margins: 20
                    Layout.topMargin: 0
                    spacing: 0
                    visible: changelog.checked
                    opacity: changelog.checked ? 1 : 0
                    Behavior on opacity { NumberAnimation { duration: Theme.fastMotion } }
                    Repeater {
                        id: releases
                        model: changelog.checked ? releaseHistory : []
                        delegate: ReleaseEntry {}
                    }
                }
            }
        }
    }
}
