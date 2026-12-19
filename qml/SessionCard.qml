pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: root
    required property var session
    required property bool autoCapture
    signal playRequested(string id, int fileIndex)
    signal queueRequested(string id, int fileIndex)
    signal pauseRequested(string id, bool paused)
    signal removeRequested(string id)
    signal revealRequested(string id)
    signal artworkRequested(string id)
    signal artworkModeRequested(string id, string mode)
    signal resetCoverRequested(string id)
    signal refreshRequested(string id)

    property var mediaFiles: []
    property int selectedFileIndex: session.selected === undefined ? -1 : session.selected
    readonly property int chosenIndex: {
        for (let i = 0; i < mediaFiles.length; ++i)
            if (mediaFiles[i].index === selectedFileIndex) return i
        return mediaFiles.length ? 0 : -1
    }
    readonly property var selectedFile: chosenIndex < 0 ? null : mediaFiles[chosenIndex]
    readonly property string title: session.name || "Resolving torrent…"
    readonly property string status: session.state || "Resolving"
    readonly property bool isPaused: status.toLowerCase().includes("pause")
    readonly property real progress: Math.max(0, Math.min(1, Number(session.progress || 0)))
    readonly property color statusColor: session.error || status.toLowerCase().includes("error")
        ? Theme.danger : isPaused ? Theme.secondary : progress >= 1 ? Theme.success : Theme.accent

    // Rate and buffer ticks also refresh the session. Keep the popup model and
    // its scroll position intact while the list of playable files is unchanged.
    onSessionChanged: {
        const next = (session.files || []).filter(file => file.playable)
        if (next.length !== mediaFiles.length || next.some((file, i) =>
                file.index !== mediaFiles[i].index || file.name !== mediaFiles[i].name
                || file.size !== mediaFiles[i].size))
            mediaFiles = next
    }

    implicitHeight: body.implicitHeight + 32
    radius: Theme.radiusLarge
    color: Theme.panel
    Accessible.role: Accessible.Grouping
    Accessible.name: title

    ColumnLayout {
        id: body
        anchors.fill: parent
        anchors.margins: 16
        spacing: 11

        RowLayout {
            Layout.fillWidth: true
            Layout.preferredHeight: 122
            spacing: 14
            Item {
                Layout.preferredWidth: Math.min(144, Math.max(86, Math.round(root.width * 0.30)))
                Layout.fillHeight: true
                MediaCover {
                    objectName: "cover_" + root.session.id
                    anchors.centerIn: parent
                    width: ready ? Math.min(parent.width, Math.max(80, parent.height * imageRatio)) : parent.width
                    height: ready ? Math.min(parent.height, width / imageRatio) : parent.height
                    animateReveal: true
                    source: String(root.session.thumbnail || "")
                    fileName: root.selectedFile ? root.selectedFile.name : root.title
                }
            }
            ColumnLayout {
                Layout.fillWidth: true
                Layout.minimumWidth: 0
                Layout.fillHeight: true
                spacing: 3
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 6
                    Rectangle {
                        implicitWidth: 7
                        implicitHeight: 7
                        radius: width / 2
                        color: root.statusColor
                    }
                    MediaLabel {
                        Layout.fillWidth: true
                        text: root.status
                        color: root.statusColor
                        font.weight: Font.DemiBold
                    }
                }
                MediaLabel {
                    Layout.fillWidth: true
                    Layout.topMargin: 2
                    text: root.title
                    color: Theme.ink
                    font.pixelSize: 16
                    font.weight: Font.DemiBold
                    wrapMode: Text.Wrap
                    maximumLineCount: 2
                }
                Item { Layout.fillHeight: true }
                MediaLabel {
                    Layout.fillWidth: true
                    text: {
                        const peers = Number(root.session.peers || 0)
                        const rate = Number(root.session.rate || 0)
                        if (!peers && !rate && !root.isPaused && root.progress < 1) return "Waiting for peers"
                        return peers + (peers === 1 ? " peer" : " peers") +
                            (!root.isPaused && rate > 0 ? "   ·   " + Theme.humanSize(rate) + "/s" : "")
                    }
                }
                MediaLabel {
                    objectName: "previewStatus_" + root.session.id
                    Layout.fillWidth: true
                    visible: text.length > 0
                    text: root.session.error || root.session.previewStatus || ""
                    color: root.session.error ? Theme.danger : Theme.faint
                    font.pixelSize: 12
                }
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 5
            Rectangle {
                Layout.fillWidth: true
                implicitHeight: 5
                radius: height / 2
                color: Theme.raised
                Rectangle {
                    property real fraction: root.progress
                    width: parent.width * fraction
                    height: parent.height
                    radius: parent.radius
                    color: root.statusColor
                    Behavior on fraction { NumberAnimation { duration: Theme.motion; easing.type: Easing.OutCubic } }
                }
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                MediaLabel {
                    text: Math.round(root.progress * 100) + "%"
                    color: Theme.ink
                    font.weight: Font.DemiBold
                }
                MediaLabel {
                    Layout.fillWidth: true
                    text: Theme.humanSize(root.session.downloaded) + " / " + Theme.humanSize(root.session.total, "—")
                }
                MediaLabel {
                    text: "Buffer " + Math.round(Number(root.session.buffer || 0) * 100) + "%"
                    color: Theme.faint
                }
            }
        }

        PolishedCombo {
            id: fileChoice
            objectName: "fileChoice_" + root.session.id
            Accessible.name: "Media file in " + root.title
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            model: root.mediaFiles
            textRole: "name"
            currentIndex: root.chosenIndex
            placeholderText: "No playable media found"
            elide: Text.ElideMiddle
            onActivated: index => {
                if (index >= 0 && index < root.mediaFiles.length)
                    root.selectedFileIndex = root.mediaFiles[index].index
            }
            enabled: root.mediaFiles.length > 0
            font.pixelSize: 13
            delegate: ItemDelegate {
                id: fileDelegate
                required property int index
                required property var modelData
                width: ListView.view.width
                hoverEnabled: true
                highlighted: fileChoice.highlightedIndex === index
                contentItem: RowLayout {
                    MediaLabel {
                        Layout.fillWidth: true
                        text: fileDelegate.modelData.name
                        elide: Text.ElideMiddle
                        color: Theme.ink
                    }
                    MediaLabel {
                        text: Theme.humanSize(fileDelegate.modelData.size, "—")
                        color: Theme.faint
                    }
                }
                background: Rectangle {
                    color: fileDelegate.highlighted || fileDelegate.hovered ? Theme.raisedHover : "transparent"
                    radius: Theme.radiusSmall
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: root.width > 340 ? 6 : 2
            QuietButton {
                iconName: "play"
                text: root.session.vlcRunning ? "Playing" : "Play"
                highlighted: true
                leftPadding: 11
                rightPadding: 11
                enabled: !!root.selectedFile && !!root.session.id && !root.session.vlcRunning
                onClicked: root.playRequested(root.session.id, root.selectedFile.index)
            }
            QuietButton {
                text: root.isPaused ? "Resume" : "Pause"
                flat: true
                leftPadding: 8
                rightPadding: 8
                enabled: !!root.session.id && !root.session.vlcRunning
                onClicked: root.pauseRequested(root.session.id, !root.isPaused)
            }
            IconButton {
                iconName: "playlist-plus"
                hint: "Add to queue"
                enabled: !!root.selectedFile && !!root.session.id
                onClicked: root.queueRequested(root.session.id, root.selectedFile.index)
            }
            Item { Layout.fillWidth: true }
            ArtworkButton {
                entry: root.session
                live: true
                autoCapture: root.autoCapture
                onChooseFile: root.artworkRequested(root.session.id)
                onSelectMode: mode => root.artworkModeRequested(root.session.id, mode)
                onResetCover: root.resetCoverRequested(root.session.id)
                onCapture: root.refreshRequested(root.session.id)
            }
            IconButton {
                iconName: "folder"
                hint: "Open containing folder"
                onClicked: root.revealRequested(root.session.id)
            }
            IconButton {
                objectName: "removeSession_" + root.session.id
                iconName: "trash"
                hint: "Remove session"
                destructive: true
                onClicked: root.removeRequested(root.session.id)
            }
        }
    }
}
