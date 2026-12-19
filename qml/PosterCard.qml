pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: root
    required property var entry
    signal playRequested(string id)
    signal removeRequested(string id)
    signal revealRequested(string id)
    signal artworkRequested(string id)
    signal artworkModeRequested(string id, string mode)
    signal resetCoverRequested(string id)

    readonly property var item: entry || ({})
    readonly property string itemId: String(item.id || "")
    readonly property string title: String(item.name || item.fileName || "Untitled torrent")
    readonly property bool available: item.available === true
    readonly property string playHint: available ? "Stream again" : "Download again"
    implicitWidth: 200
    implicitHeight: art.height + 104
    Accessible.role: Accessible.Grouping
    Accessible.name: title + (available ? ", files on device" : ", saved link")

    MediaCover {
        id: art
        objectName: "cover_" + root.itemId
        width: parent.width
        height: Math.ceil(width * 1.5)
        source: String(root.item.thumbnail || "")
        dimmed: !root.available
        HoverHandler {
            id: artHover
            cursorShape: Qt.PointingHandCursor
        }
        TapHandler { onTapped: root.playRequested(root.itemId) }
        Rectangle {
            anchors.fill: parent
            radius: art.currentCornerRadius
            color: "#26000000"
            opacity: artHover.hovered ? 1 : 0
            Behavior on opacity { NumberAnimation { duration: Theme.fastMotion } }
            Rectangle {
                anchors.centerIn: parent
                width: 48
                height: width
                radius: width / 2
                color: Theme.surface
                NavIcon {
                    anchors.centerIn: parent
                    name: root.available ? "play" : "download"
                    color: Theme.ink
                }
            }
        }
    }

    MediaLabel {
        id: titleLabel
        anchors.top: art.bottom
        anchors.topMargin: 8
        width: parent.width
        text: root.title
        details: root.title + (root.item.fileName ? "\n" + root.item.fileName : "")
        color: Theme.ink
        font.pixelSize: 15
        font.weight: Font.DemiBold
        wrapMode: Text.Wrap
        maximumLineCount: 2
    }

    MediaLabel {
        anchors.top: titleLabel.bottom
        anchors.topMargin: 1
        width: parent.width
        text: (root.available ? "On device" : "Link only")
            + (root.item.total > 0 ? "   ·   " + Theme.humanSize(root.item.total) : "")
        color: Theme.faint
    }

    RowLayout {
        anchors.bottom: parent.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        spacing: 2
        QuietButton {
            text: root.available ? "Play" : "Download"
            iconName: root.available ? "play" : "download"
            Accessible.name: root.playHint + " · " + root.title
            foreground: hovered ? Theme.accentHover : Theme.accent
            leftPadding: 3
            rightPadding: 7
            font.pixelSize: 14
            flat: true
            onClicked: root.playRequested(root.itemId)
            ToolTip.visible: hovered || visualFocus
            ToolTip.delay: 450
            ToolTip.text: root.playHint
        }
        Item { Layout.fillWidth: true }
        ArtworkButton {
            entry: root.item
            onChooseFile: root.artworkRequested(root.itemId)
            onSelectMode: mode => root.artworkModeRequested(root.itemId, mode)
            onResetCover: root.resetCoverRequested(root.itemId)
        }
        IconButton {
            visible: root.available
            iconName: "folder"
            hint: "Open download folder"
            onClicked: root.revealRequested(root.itemId)
        }
        IconButton {
            objectName: "removeSaved_" + root.itemId
            iconName: "trash"
            hint: "Remove from library"
            destructive: true
            onClicked: root.removeRequested(root.itemId)
        }
    }
}
