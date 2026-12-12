pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: root
    required property var entry
    signal playRequested(string id)
    signal removeRequested(string id)
    signal revealRequested(string id)
    signal artworkRequested(string id)
    signal artworkModeRequested(string id, string mode)
    signal resetCoverRequested(string id)
    readonly property var item: root.entry || ({})
    readonly property string itemId: String(root.item.id || "")
    readonly property string title: String(root.item.name || "Untitled torrent")
    readonly property bool available: root.item.available === true
    readonly property bool hovered: hover.hovered
    implicitWidth: 200
    implicitHeight: (width - 20) * 9 / 16 + 126
    radius: Theme.radiusLarge
    color: Theme.surface
    border.color: root.hovered ? Theme.accent : Theme.line
    Behavior on border.color { ColorAnimation { duration: Theme.fastMotion } }
    scale: root.hovered && !Theme.reducedMotion ? 1.012 : 1
    Behavior on scale { NumberAnimation { duration: Theme.fastMotion; easing.type: Easing.OutCubic } }

    ColumnLayout {
        id: body
        anchors.fill: parent
        anchors.margins: 10
        spacing: 6
        Item {
            Layout.fillWidth: true
            Layout.preferredHeight: width * 9 / 16
            MediaCover {
                objectName: "cover_" + root.itemId
                anchors.fill: parent
                source: String(root.item.thumbnail || "")
                dimmed: !root.available
            }
            ArtworkButton {
                anchors.top: parent.top
                anchors.right: parent.right
                anchors.margins: 6
                entry: root.item
                onChooseFile: root.artworkRequested(root.itemId)
                onSelectMode: mode => root.artworkModeRequested(root.itemId, mode)
                onResetCover: root.resetCoverRequested(root.itemId)
            }
        }
        Label {
            Layout.fillWidth: true
            Layout.preferredHeight: 38
            textFormat: Text.PlainText
            verticalAlignment: Text.AlignVCenter
            text: root.title
            HoverHandler { id: titleHover }
            color: Theme.ink
            font.family: Theme.fontFamily
            font.pixelSize: 14
            font.weight: Font.DemiBold
            wrapMode: Text.Wrap
            maximumLineCount: 2
            elide: Text.ElideRight
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: 6
            Rectangle {
                implicitWidth: 7
                implicitHeight: 7
                radius: 4
                color: root.available ? Theme.success : Theme.faint
            }
            Label {
                text: root.available ? "On device" : "Link only"
                color: root.available ? Theme.success : Theme.secondary
                font.pixelSize: 12
                font.weight: Font.DemiBold
            }
            Label {
                visible: root.item.total > 0
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignRight
                text: Theme.humanSize(root.item.total)
                color: Theme.faint
                font.pixelSize: 12
                elide: Text.ElideRight
            }
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: 4
            QuietButton {
                Layout.fillWidth: true
                text: root.available ? "Stream again" : "Redownload"
                font.pixelSize: 13
                highlighted: root.hovered
                implicitHeight: 30
                onClicked: root.playRequested(root.itemId)
            }
            IconButton {
                glyph: "↗"
                hint: "Open download folder"
                enabled: root.available
                onClicked: root.revealRequested(root.itemId)
            }
            IconButton {
                objectName: "removeSaved_" + root.itemId
                glyph: "×"
                hint: "Remove from library and delete retained files"
                destructive: true
                onClicked: root.removeRequested(root.itemId)
            }
        }
    }
    HoverHandler { id: hover }
    ToolTip {
        id: details
        visible: titleHover.hovered
        delay: 900
        text: root.title + (root.item.fileName ? "\n" + root.item.fileName : "")
        width: Math.min(350, implicitWidth)
        contentItem: Text {
            text: details.text
            textFormat: Text.PlainText
            color: Theme.ink
            wrapMode: Text.Wrap
        }
        background: Rectangle { color: Theme.surface; border.color: Theme.line; radius: Theme.radiusSmall }
    }
    Accessible.role: Accessible.Grouping
    Accessible.name: root.title + (root.available ? ", files on device" : ", saved link")
}
