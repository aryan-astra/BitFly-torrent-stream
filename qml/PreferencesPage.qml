// qmllint disable unqualified
// The C++ controller is exposed as the app context property.
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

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
        function selectAdjacent(step) {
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
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.Wrap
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
            visible: size < 1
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

            ColumnLayout {
                anchors.bottom: parent.bottom
                anchors.bottomMargin: 20
                anchors.horizontalCenter: parent.horizontalCenter
                width: parent.width - 40
                spacing: 7
                visible: y > tabs.y + tabs.height
                Text {
                    text: "Cache used"
                    font.family: Theme.fontFamily
                    font.weight: Font.DemiBold
                    font.pixelSize: 13
                    color: Theme.ink
                }
                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: 5
                    radius: 3
                    color: Theme.line
                    Rectangle {
                        width: parent.width * Math.min(1, app.cacheBytes / Math.max(1, app.cacheLimitGiB * 1073741824))
                        height: parent.height
                        color: width >= parent.width ? Theme.warning : Theme.accent
                        radius: parent.radius
                        Behavior on width { NumberAnimation { duration: Theme.motion; easing.type: Easing.OutCubic } }
                    }
                }
                Text {
                    Layout.fillWidth: true
                    text: Theme.humanSize(app.cacheBytes) + " of " + app.cacheLimitGiB + " GiB"
                    font.family: Theme.fontFamily
                    font.pixelSize: 12
                    color: Theme.secondary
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
                        detail: app.playerPath.length ? app.playerPath : "Choose VLC, mpv or Media Player Classic."
                        LinkButton {
                            text: "Get VLC"
                            onClicked: Qt.openUrlExternally("https://www.videolan.org/vlc/")
                        }
                        QuietButton {
                            text: app.playerPath.length ? "Change player…" : "Choose player…"
                            onClicked: root.choosePlayer()
                        }
                    }
                    SettingRow {
                        title: "Download folder"
                        detail: app.cachePath
                        hint: "New downloads go in a torrents subfolder here. Current streams keep their original folder."
                        IconButton {
                            iconName: "folder"
                            hint: "Open download folder"
                            onClicked: app.openStorageFolder()
                        }
                        QuietButton { text: "Change folder…"; onClicked: root.chooseFolder() }
                    }
                    SettingRow {
                        title: "Cache limit"
                        hint: "This limit covers all download folders. When full, BitFly pauses background streams and blocks new downloads until you free space."
                        SettingSpinBox {
                            Accessible.name: "Cache limit in GiB"
                            from: 1
                            to: 1024
                            value: app.cacheLimitGiB
                            editable: true
                            onValueModified: app.cacheLimitGiB = value
                            textFromValue: value => value + " GiB"
                            valueFromText: text => parseInt(text)
                        }
                    }
                }
                Divider {}
                Group {
                    title: "Library & interface"
                    ToggleRow {
                        toggleName: "previewToggle"
                        title: "Video previews"
                        hint: "VLC saves a frame while you stream. Turning this off keeps the frames you already have."
                        checked: app.generatePreviews
                        onToggled: app.generatePreviews = checked
                    }
                    ToggleRow {
                        toggleName: "onlinePostersToggle"
                        title: "Online posters"
                        detail: "FreeAPI.pro receives titles. Amazon supplies matching posters."
                        hint: "The search leaves out file paths and torrent links. Saved posters stay available offline."
                        checked: app.onlinePosters
                        onToggled: app.onlinePosters = checked
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 14
                        ToggleRow {
                            Layout.preferredWidth: 1
                            toggleName: "soundToggle"
                            title: "Library & theme sounds"
                            hint: "Play a sound when you scroll through the library or switch themes."
                            checked: Theme.soundEnabled
                            onToggled: Theme.soundEnabled = checked
                        }
                        Rectangle { implicitWidth: 1; implicitHeight: 24; color: Theme.line }
                        ToggleRow {
                            Layout.preferredWidth: 1
                            toggleName: "reducedMotionToggle"
                            title: "Reduce motion"
                            checked: app.reducedMotion
                            onToggled: app.reducedMotion = checked
                        }
                    }
                }
            }

            Section {
                Group {
                    title: "Connection limits"
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 16
                        SettingRow {
                            Layout.preferredWidth: 1
                            title: "Download"
                            hint: "Leave bandwidth for other apps. Set the limit to zero for unlimited downloads."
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
                            hint: "Limits uploads while downloading or seeding. Set the limit to zero for unlimited uploads."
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
                            hint: "Maximum number of peers across all streams. More connections use more memory."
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
                    title: "Peer connections"
                    ToggleRow {
                        title: "Find peers with DHT"
                        hint: "Look for peers without a tracker. Private torrents keep their tracker rules."
                        checked: app.dhtEnabled
                        onToggled: app.dhtEnabled = checked
                    }
                    ToggleRow {
                        title: "Find peers on this network"
                        hint: "This announces torrent activity to other devices on your local network."
                        checked: app.localDiscoveryEnabled
                        onToggled: app.localDiscoveryEnabled = checked
                    }
                    ToggleRow {
                        title: "Automatic port mapping"
                        hint: "Ask your router to open a port for incoming connections using UPnP or NAT-PMP."
                        checked: app.portMappingEnabled
                        onToggled: app.portMappingEnabled = checked
                    }
                }
                Divider {}
                Group {
                    title: "Cloudflare One Client"
                    SettingRow {
                        title: "Device connection"
                        detail: app.cloudflareStatus
                        hint: "Cloudflare runs separately and affects other apps too. Finish setup in the client before connecting."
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
                        visible: app.cloudflareInstalled
                        title: "Connection"
                        detail: "Changes apply to the whole device."
                        QuietButton { text: "Connect"; enabled: !app.cloudflareBusy; onClicked: app.connectCloudflare() }
                        QuietButton { text: "Disconnect"; enabled: !app.cloudflareBusy; onClicked: app.disconnectCloudflare() }
                    }
                    SettingRow {
                        visible: app.cloudflareInstalled
                        title: "Change mode"
                        hint: "DNS only protects lookups. Traffic modes also route supported traffic through Cloudflare. Your organisation may restrict changes."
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
                        hint: "Prioritise this much video ahead of playback. The cache limit still controls total storage."
                        SettingSpinBox {
                            Accessible.name: "Read-ahead buffer in MiB"
                            from: 8
                            to: 8192
                            stepSize: 8
                            value: app.streamAheadMiB
                            editable: true
                            onValueModified: app.streamAheadMiB = value
                            textFromValue: value => value + " MiB"
                            valueFromText: text => parseInt(text)
                        }
                    }
                    SettingRow {
                        title: "Seed after playback"
                        hint: "Choose how long to share a stream if you select Seed when playback ends. Zero disables that option."
                        SettingSpinBox {
                            Accessible.name: "Seed duration in minutes"
                            from: 0
                            to: 1440
                            stepSize: 5
                            value: app.seedMinutes
                            editable: true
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
                readonly property bool direct: app.updateMode === "velopack"
                readonly property bool portable: app.updateMode === "portable"
                readonly property bool hasRelease: direct && app.availableVersion.length > 0
                readonly property string channel: direct ? "Stable channel" : portable ? "Portable ZIP" : "Microsoft Store"

                Item {
                    Layout.fillWidth: true
                    implicitHeight: Math.max(updates.availableHeight, release.implicitHeight + 44)
                    ColumnLayout {
                        id: release
                        anchors.centerIn: parent
                        width: Math.min(parent.width - 44, 408)
                        spacing: 6
                        LaunchReveal {
                            Layout.alignment: Qt.AlignHCenter
                            Layout.preferredWidth: 58
                            Layout.preferredHeight: 58
                            Layout.bottomMargin: 4
                        }
                        ReleaseText {
                            text: "BitFly"
                            font.pixelSize: 24
                            font.weight: Font.Bold
                            font.letterSpacing: -0.6
                            color: Theme.ink
                        }
                        ReleaseText {
                            text: (Qt.application.version ? "Version " + Qt.application.version + "  ·  " : "") + updates.channel
                            font.weight: Font.DemiBold
                        }
                        Divider {
                            Layout.topMargin: 16
                            Layout.bottomMargin: 16
                        }
                        ReleaseText {
                            text: updates.direct ? app.updateMessage || "Ready to check for updates"
                                : updates.portable ? "Update manually" : "Store-managed updates"
                            font.pixelSize: 17
                            font.weight: Font.DemiBold
                            color: Theme.ink
                        }
                        ReleaseText {
                            text: updates.portable ? "Download the latest ZIP and close BitFly. Replace the app folder with the extracted files."
                                : !updates.direct ? "Open Microsoft Store to check for a newer version."
                                : updates.hasRelease ? "Installing stops playback and restarts BitFly."
                                : "BitFly checks at launch. You choose when to download and install."
                        }
                        ProgressBar {
                            Layout.topMargin: 8
                            Layout.fillWidth: true
                            visible: updates.hasRelease && app.updateBusy
                            value: app.updateProgress
                            palette.dark: Theme.accent
                            palette.midlight: Theme.line
                            Accessible.name: "Update download progress"
                        }
                        RowLayout {
                            Layout.topMargin: 12
                            Layout.alignment: Qt.AlignHCenter
                            visible: updates.direct || updates.portable
                            spacing: 8
                            QuietButton {
                                objectName: "openReleases"
                                visible: updates.portable
                                text: "View latest release"
                                iconName: "external"
                                highlighted: true
                                onClicked: Qt.openUrlExternally(app.releaseUrl)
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
                            QuietButton {
                                objectName: "downloadUpdate"
                                visible: updates.hasRelease && !app.updateReady
                                text: app.updateBusy ? "Downloading " + Math.round(app.updateProgress * 100) + "%" : "Download update"
                                iconName: "download"
                                enabled: !app.updateBusy
                                highlighted: true
                                onClicked: app.downloadUpdate()
                            }
                            QuietButton {
                                objectName: "installUpdate"
                                visible: updates.direct && app.updateReady
                                text: "Install and restart"
                                enabled: !app.updateBusy
                                highlighted: true
                                onClicked: app.installUpdate()
                            }
                        }
                        ReleaseText {
                            Layout.topMargin: 9
                            visible: updates.direct || updates.portable
                            text: "Direct downloads are unsigned. Windows may flag them."
                            font.pixelSize: 13
                            color: Theme.faint
                        }
                    }
                }
            }
        }
    }
}
