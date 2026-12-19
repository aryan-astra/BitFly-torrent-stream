// qmllint disable unqualified
// The application controller is exposed as the app context property.
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: root
    readonly property var entries: app.queue

    ColumnLayout {
        anchors.centerIn: parent
        width: Math.max(0, parent.width - 44)
        visible: root.entries.length === 0
        spacing: 8

        NavIcon {
            Layout.alignment: Qt.AlignHCenter
            Layout.bottomMargin: 6
            implicitWidth: 38
            implicitHeight: 38
            name: "queue"
            color: Theme.accent
        }
        Label {
            Layout.alignment: Qt.AlignHCenter
            text: "Nothing queued"
            font.pixelSize: 18
            font.weight: Font.DemiBold
            color: Theme.ink
        }
        Label {
            Layout.fillWidth: true
            text: "Choose a file in an active session and select Add to queue."
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.Wrap
            font.pixelSize: 14
            color: Theme.secondary
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.leftMargin: 22
        anchors.rightMargin: 22
        anchors.topMargin: 8
        anchors.bottomMargin: 16
        visible: root.entries.length > 0
        spacing: 14

        RowLayout {
            Layout.fillWidth: true
            spacing: 12
            Label {
                Layout.fillWidth: true
                text: "The next file plays when the player closes."
                color: Theme.secondary
                font.pixelSize: 14
                wrapMode: Text.Wrap
            }
            Label {
                text: queue.count === 1 ? "1 file" : queue.count + " files"
                font.pixelSize: 13
                color: Theme.faint
            }
        }

        ListView {
            id: queue
            WheelGlide { view: queue }
            objectName: "queueList"
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            spacing: 4
            boundsBehavior: Flickable.StopAtBounds
            highlightMoveDuration: Theme.fastMotion
            // Keep scroll position and keyboard focus across controller refreshes.
            model: root.entries.length
            ScrollBar.vertical: ScrollBar {
                background: Item {}
                contentItem: Rectangle {
                    implicitWidth: 5
                    radius: 3
                    color: Theme.line
                }
            }

            function move(from, to, keyboard) {
                if (to < 0 || to >= count) return
                app.moveQueue(from, to)
                currentIndex = to
                positionViewAtIndex(to, ListView.Contain)
                if (keyboard && currentItem)
                    currentItem.focusReorder(to < from)
            }

            delegate: Rectangle {
                id: row
                required property int index
                readonly property var entry: root.entries[index] || ({})
                readonly property string title: entry.name || entry.title || entry.fileName || entry.id || "Torrent"
                readonly property string file: entry.fileName || entry.media || ""
                readonly property bool first: index === 0
                function focusReorder(movingUp) {
                    const target = movingUp ? upButton : downButton
                    const opposite = movingUp ? downButton : upButton
                    const next = target.enabled ? target : opposite
                    next.forceActiveFocus(Qt.TabFocusReason)
                }
                width: queue.width - (queue.contentHeight > queue.height ? 12 : 0)
                height: 66
                radius: Theme.radius
                color: hover.hovered ? Theme.raisedHover : first ? Theme.accentWash : Theme.panel
                Behavior on color { ColorAnimation { duration: Theme.fastMotion } }
                Accessible.role: Accessible.Grouping
                Accessible.name: (index + 1) + ". " + title
                HoverHandler { id: hover }

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 12
                    anchors.rightMargin: 12
                    spacing: 6

                    Label {
                        Layout.preferredWidth: 36
                        Layout.rightMargin: 6
                        text: (row.index + 1).toString().padStart(2, "0")
                        font.pixelSize: 14
                        font.weight: Font.DemiBold
                        color: row.first ? Theme.accent : Theme.faint
                        horizontalAlignment: Text.AlignHCenter
                    }
                    ColumnLayout {
                        Layout.fillWidth: true
                        Layout.minimumWidth: 0
                        spacing: 2
                        Label {
                            id: titleLabel
                            Layout.fillWidth: true
                            text: row.title
                            textFormat: Text.PlainText
                            color: Theme.ink
                            font.pixelSize: 15
                            font.weight: Font.DemiBold
                            elide: Text.ElideMiddle
                        }
                        Label {
                            id: fileLabel
                            Layout.fillWidth: true
                            visible: text.length > 0 && text !== row.title
                            text: row.file
                            textFormat: Text.PlainText
                            color: Theme.secondary
                            font.pixelSize: 13
                            elide: Text.ElideMiddle
                        }
                        HoverHandler { id: textHover }
                        ToolTip.visible: textHover.hovered && (titleLabel.truncated || fileLabel.truncated)
                        ToolTip.delay: 550
                        ToolTip.text: row.title + (fileLabel.visible ? "\n" + row.file : "")
                    }
                    IconButton {
                        id: upButton
                        objectName: "queueUp_" + row.index
                        iconName: "up"
                        hint: "Move up"
                        enabled: !row.first
                        onClicked: queue.move(row.index, row.index - 1, visualFocus)
                    }
                    IconButton {
                        id: downButton
                        objectName: "queueDown_" + row.index
                        iconName: "down"
                        hint: "Move down"
                        enabled: row.index < queue.count - 1
                        onClicked: queue.move(row.index, row.index + 1, visualFocus)
                    }
                    IconButton {
                        objectName: "queueRemove_" + row.index
                        iconName: "close"
                        hint: "Remove from queue"
                        destructive: true
                        onClicked: app.removeQueue(row.index)
                    }
                    QuietButton {
                        objectName: "queuePlay_" + row.index
                        Layout.leftMargin: 8
                        iconName: "play"
                        text: "Play"
                        highlighted: row.first
                        flat: !row.first
                        enabled: row.entry.id !== undefined && row.entry.fileIndex !== undefined
                        Accessible.name: "Play " + row.title
                        onClicked: app.playQueued(row.index)
                    }
                }
            }
        }
    }
}
