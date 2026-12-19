pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts

Item {
    id: root
    required property var entry
    required property string artworkView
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
    readonly property string location: available ? "On device" : "Link only"
    readonly property bool namesOnly: artworkView === "title"
    readonly property bool missingPoster: artworkView === "poster" && art.missing
    readonly property bool locationAsCaption: missingPoster && (!item.fileName || item.fileName === title)
    implicitWidth: 200
    implicitHeight: art.height + 104
    Accessible.role: Accessible.Grouping
    Accessible.name: title + (available ? ", files on device" : ", saved link")

    MediaCover {
        id: art
        objectName: "cover_" + root.itemId
        width: parent.width
        visible: !root.namesOnly
        height: root.namesOnly ? 0 : Math.ceil(width * (root.artworkView === "frame" ? 9 / 16 : 1.5))
        libraryEntry: root.item
        artworkView: root.artworkView
        fileName: root.item.fileName || root.title
        placeholderTitle: root.artworkView === "poster" ? root.title : ""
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
                visible: !art.missing
                width: 48
                height: width
                radius: width / 2
                color: Theme.surface
                NavIcon {
                    anchors.centerIn: parent
                    name: "play"
                    color: Theme.ink
                }
            }
        }
    }

    Rectangle {
        visible: root.namesOnly
        width: parent.width
        height: 1
        color: Theme.line
    }

    MediaLabel {
        id: titleLabel
        anchors.top: art.bottom
        anchors.topMargin: 8
        width: parent.width
        text: root.locationAsCaption ? root.location : root.missingPoster ? root.item.fileName : root.title
        details: root.title + (root.item.fileName ? "\n" + root.item.fileName : "")
        color: titleHover.hovered ? Theme.accentHover : Theme.ink
        font.pixelSize: root.namesOnly ? 16 : 15
        font.weight: Font.DemiBold
        wrapMode: Text.Wrap
        maximumLineCount: root.namesOnly ? 3 : 2
        HoverHandler { id: titleHover; cursorShape: Qt.PointingHandCursor }
        TapHandler { onTapped: root.playRequested(root.itemId) }
    }

    MediaLabel {
        visible: !root.namesOnly
        anchors.top: titleLabel.bottom
        anchors.topMargin: 1
        width: parent.width
        text: root.locationAsCaption ? Theme.humanSize(root.item.total, "")
            : root.location + (root.item.total > 0 ? "   ·   " + Theme.humanSize(root.item.total) : "")
        color: Theme.dark ? Theme.ink : Theme.secondary
    }

    RowLayout {
        anchors.bottom: parent.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        spacing: 2
        QuietButton {
            objectName: "playSaved_" + root.itemId
            text: "Play"
            iconName: "play"
            Accessible.name: "Play " + root.title
            foreground: hovered ? Theme.accentHover : Theme.dark ? Theme.ink : Theme.accent
            leftPadding: 3
            rightPadding: 7
            font.pixelSize: 14
            flat: true
            onClicked: root.playRequested(root.itemId)
        }
        Item { Layout.fillWidth: true }
        ArtworkButton {
            entry: root.item
            artworkView: root.artworkView
            onChooseFile: root.artworkRequested(root.itemId)
            onSelectMode: mode => root.artworkModeRequested(root.itemId, mode)
            onResetCover: root.resetCoverRequested(root.itemId)
        }
        IconButton {
            visible: root.available
            iconName: "folder"
            hint: "Open containing folder"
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
