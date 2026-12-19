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
        implicitHeight: 34
        hoverEnabled: true
        contentItem: Text {
            text: tab.text
            font.family: Theme.fontFamily
            font.pixelSize: 14
            font.weight: tab.checked ? Font.DemiBold : Font.Medium
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            color: tab.checked ? Theme.accent : Theme.secondary
        }
        background: Rectangle {
            radius: Theme.radiusSmall
            color: tab.checked ? Theme.surface : Theme.raisedHover
            opacity: tab.checked || tab.hovered || tab.visualFocus ? 1 : 0
            border.color: Theme.accent
            border.width: tab.visualFocus ? 2 : 0
            // ColorAnimation to transparent interpolates through black.
            Behavior on opacity { NumberAnimation { duration: Theme.fastMotion } }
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
        rightPadding: 12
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
            x: view.width - width
            height: view.availableHeight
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
            spacing: 14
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

    ColumnLayout {
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.top: parent.top
        anchors.topMargin: 8
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 16
        width: Math.min(parent.width - 32, 912)
        spacing: 16

        TabBar {
            id: tabs
            objectName: "settingsTabs"
            Layout.preferredWidth: 454
            Layout.maximumWidth: parent.width
            padding: 4
            spacing: 2
            Accessible.name: "Settings sections"
            background: Rectangle {
                color: Theme.raised
                radius: Theme.radius
            }
            SectionTab { text: "General" }
            SectionTab { text: "Network" }
            SectionTab { text: "Advanced" }
            SectionTab { text: "Updates" }
        }

        StackLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            currentIndex: tabs.currentIndex

            Section {
                SettingsCard {
                    title: "Playback & downloads"
                    iconName: "play"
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
                        detail: Theme.humanSize(app.cacheBytes) + " of " + app.cacheLimitGiB + " GiB used"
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
                }
                SettingsCard {
                    title: "Library & interface"
                    iconName: "library"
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
                        detail: "Send movie and series titles to FreeAPI.pro. Matching posters load from Amazon."
                        hint: "The search leaves out file paths and torrent links. Saved posters stay available offline."
                        checked: app.onlinePosters
                        onToggled: app.onlinePosters = checked
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 20
                        ToggleRow {
                            Layout.preferredWidth: 1
                            toggleName: "soundToggle"
                            title: "Sound on theme change"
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
                SettingsCard {
                    title: "Speed limits"
                    iconName: "download"
                    SettingRow {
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
                        title: "Upload"
                        hint: "Limits uploads while downloading or seeding. Set the limit to zero for unlimited uploads."
                        SpeedLimit {
                            Accessible.name: "Upload limit in KiB per second"
                            stepSize: 16
                            value: app.uploadLimitKiB
                            onValueModified: app.uploadLimitKiB = value
                        }
                    }
                }
                SettingsCard {
                    title: "Peer connections"
                    iconName: "network"
                    SettingRow {
                        title: "Connection limit"
                        hint: "Maximum number of peers across all streams. More connections use more memory."
                        SettingSpinBox {
                            Accessible.name: "Maximum peer connections"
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
                SettingsCard {
                    title: "Cloudflare One Client"
                    iconName: "activity"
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
                SettingsCard {
                    title: "Streaming"
                    iconName: "film"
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
                SettingsCard {
                    title: "Diagnostics"
                    iconName: "activity"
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
                SettingsCard {
                    title: Qt.application.version.length ? "BitFly " + Qt.application.version : "BitFly"
                    iconName: "download"
                    SettingRow {
                        visible: app.updateMode === "store"
                        title: "Microsoft Store"
                        detail: "The Microsoft Store manages updates for this installation."
                    }
                    SettingRow {
                        visible: app.updateMode === "portable"
                        title: "Portable copy"
                        detail: "Download the latest ZIP, close BitFly and replace the extracted folder."
                        QuietButton {
                            objectName: "openReleases"
                            text: "View releases"
                            onClicked: Qt.openUrlExternally(app.releaseUrl)
                        }
                    }
                    SettingRow {
                        visible: app.updateMode === "velopack"
                        title: "Stable releases"
                        detail: app.updateMessage
                        QuietButton {
                            objectName: "checkForUpdates"
                            text: "Check now"
                            enabled: !app.updateBusy
                            onClicked: app.checkUpdates()
                        }
                        QuietButton {
                            objectName: "downloadUpdate"
                            visible: app.availableVersion.length > 0 && !app.updateReady
                            text: app.updateBusy ? "Downloading…" : "Download update"
                            enabled: !app.updateBusy
                            highlighted: true
                            onClicked: app.downloadUpdate()
                        }
                        QuietButton {
                            objectName: "installUpdate"
                            visible: app.updateReady
                            text: "Install and restart"
                            enabled: !app.updateBusy
                            highlighted: true
                            onClicked: app.installUpdate()
                        }
                    }
                    ProgressBar {
                        Layout.fillWidth: true
                        visible: app.updateMode === "velopack" && app.updateBusy && app.availableVersion.length > 0
                        value: app.updateProgress
                        Accessible.name: "Update download progress"
                    }
                    Label {
                        Layout.fillWidth: true
                        visible: app.updateMode === "velopack"
                        text: "BitFly checks at launch. You choose when to download. Installing stops playback and restarts BitFly."
                        font.pixelSize: 13
                        color: Theme.secondary
                        wrapMode: Text.Wrap
                    }
                    Label {
                        Layout.fillWidth: true
                        visible: app.updateMode === "velopack" || app.updateMode === "portable"
                        text: "Direct downloads are unsigned. Windows may show a publisher warning."
                        font.pixelSize: 13
                        color: Theme.warning
                        wrapMode: Text.Wrap
                    }
                }
            }
        }
    }
}
