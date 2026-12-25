// qmllint disable unqualified
// The application controller is exposed as the app context property.
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "MediaFiles.js" as MediaFiles

Item {
    id: root

    // A progress tick republishes the whole queue. Move existing delegates only
    // when the order actually changes, including repeated copies of a file.
    ListModel {
        id: order
        readonly property var entries: app.queue
        onEntriesChanged: if (root.visible) refresh()
        function refresh() {
            for (let i = 0; i < entries.length; ++i) {
                const entry = entries[i]
                const identity = entry.id + ":" + entry.fileIndex
                let source = i
                while (source < count && get(source).identity !== identity) ++source
                if (source === count)
                    insert(i, { identity })
                else if (source > i && count > entries.length)
                    remove(i, source - i)
                else if (source > i)
                    move(source, i, 1)
            }
            if (count > entries.length)
                remove(entries.length, count - entries.length)
        }
    }
    onVisibleChanged: if (visible) order.refresh()

    ColumnLayout {
        anchors.centerIn: parent
        width: Math.max(0, parent.width - 44)
        visible: order.count === 0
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
            text: "In Library, choose files from an active torrent and select Add to queue."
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
        visible: order.count > 0
        spacing: 14

        RowLayout {
            Layout.fillWidth: true
            spacing: 12
            Label {
                text: "Play order"
                font.pixelSize: 18
                font.weight: Font.DemiBold
                color: Theme.ink
            }
            Label {
                text: queue.count === 1 ? "1 file" : queue.count + " files"
                font.pixelSize: 13
                color: Theme.secondary
            }
            Label {
                Layout.fillWidth: true
                Layout.minimumWidth: 0
                text: queue.count > 1 ? "Reorder with the arrows or Alt+↑ / Alt+↓"
                                      : "The next file plays when the player closes."
                horizontalAlignment: Text.AlignRight
                color: Theme.secondary
                font.pixelSize: 13
                wrapMode: Text.Wrap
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
            Accessible.name: "Play order"
            Accessible.description: "Use Alt and the arrow keys to move a file. Delete removes it from the queue."
            model: order
            move: Transition {
                NumberAnimation { property: "y"; duration: Theme.fastMotion; easing.type: Easing.OutCubic }
            }
            displaced: Transition {
                NumberAnimation { property: "y"; duration: Theme.fastMotion; easing.type: Easing.OutCubic }
            }
            ScrollBar.vertical: ScrollBar {
                policy: queue.contentHeight > queue.height ? ScrollBar.AsNeeded : ScrollBar.AlwaysOff
                background: Item {}
                contentItem: Rectangle {
                    implicitWidth: 5
                    radius: 3
                    color: Theme.controlEdge
                }
            }

            function step(from, delta, reorder, keyboard) {
                const to = from + delta
                if (from < 0 || to < 0 || to >= count) return
                if (reorder) {
                    Theme.playSound("tick")
                    app.moveQueue(from, to)
                    forceLayout()
                }
                currentIndex = to
                positionViewAtIndex(to, ListView.Contain)
                if (keyboard && currentItem)
                    currentItem.focusReorder(delta < 0)
            }

            function playOrRemove(index, play, keyboard) {
                const previousCount = count
                Theme.playSound(play ? "press" : "back")
                if (play) app.playQueued(index)
                else app.removeQueue(index)
                if (!keyboard || !order.count || order.count === previousCount) return
                forceLayout()
                currentIndex = Math.min(index, count - 1)
                if (currentItem) currentItem.focusAction(play)
            }

            delegate: Rectangle {
                id: row
                required property int index
                required property string identity
                readonly property var entry: order.entries[index] || ({})
                readonly property string sourceName: entry.name || entry.title || ""
                readonly property string path: String(entry.fileName || entry.media || sourceName || "Torrent")
                    .replace(/\\/g, "/")
                readonly property int separator: path.lastIndexOf("/")
                readonly property string title: path.slice(separator + 1)
                readonly property string folder: separator >= 0 ? path.slice(0, separator)
                                               : sourceName !== title ? sourceName : ""
                readonly property string description: title + (folder ? ", " + folder : "")
                readonly property bool first: index === 0
                // Middle elision can hide the only difference between episodes.
                readonly property string detail: {
                    if (!titleLabel.truncated) return folder
                    const tag = MediaFiles.episodeTag(title)
                    return tag ? tag[0] + (folder ? "   ·   " + folder : "") : folder
                }
                // Playback can advance between a button press and its release.
                property int pressedIndex: -1
                readonly property bool stillCurrent: index >= 0 && index === pressedIndex
                                                     && identity === entry.id + ":" + entry.fileIndex
                readonly property var focusedButton: upButton.activeFocus ? upButton
                    : downButton.activeFocus ? downButton : removeButton.activeFocus ? removeButton
                    : playButton.activeFocus ? playButton : null
                onFocusedButtonChanged: {
                    if (focusedButton && focusedButton.visualFocus && index >= 0)
                        queue.positionViewAtIndex(index, ListView.Contain)
                }
                Keys.onDeletePressed: event => { if (!event.isAutoRepeat && focusedButton) removeButton.click() }
                Keys.onPressed: event => {
                    if ((event.key === Qt.Key_Return || event.key === Qt.Key_Enter) && focusedButton) {
                        event.accepted = true
                        if (!event.isAutoRepeat) focusedButton.click()
                    } else if ((event.key === Qt.Key_Up || event.key === Qt.Key_Down)
                            && (event.modifiers === Qt.NoModifier || event.modifiers === Qt.AltModifier)) {
                        event.accepted = true
                        queue.step(index, event.key === Qt.Key_Up ? -1 : 1, event.modifiers === Qt.AltModifier, true)
                    }
                }
                function focusAction(play) {
                    const target = play && playButton.enabled ? playButton : removeButton
                    target.forceActiveFocus(Qt.TabFocusReason)
                }
                function focusReorder(movingUp) {
                    const target = movingUp ? upButton : downButton
                    const opposite = movingUp ? downButton : upButton
                    const next = target.enabled ? target : opposite
                    next.forceActiveFocus(Qt.TabFocusReason)
                }
                width: queue.width - (queue.contentHeight > queue.height ? 12 : 0)
                height: 66
                z: ListView.isCurrentItem ? 2 : 1
                radius: Theme.radius
                color: hover.hovered ? Theme.raisedHover : first ? Theme.accentWash : Theme.panel
                Behavior on color { ColorAnimation { duration: Theme.fastMotion } }
                Accessible.role: Accessible.Grouping
                Accessible.name: (index + 1) + " of " + queue.count + ". " + description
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
                        MediaLabel {
                            id: titleLabel
                            Layout.fillWidth: true
                            text: row.title
                            details: truncated || folderLabel.truncated ? row.path : ""
                            color: Theme.ink
                            font.pixelSize: 15
                            font.weight: Font.DemiBold
                            elide: Text.ElideMiddle
                        }
                        MediaLabel {
                            id: folderLabel
                            Layout.fillWidth: true
                            visible: text.length > 0
                            text: row.detail
                            details: titleLabel.details
                            elide: Text.ElideMiddle
                        }
                    }
                    Rectangle {
                        implicitWidth: 72
                        implicitHeight: 34
                        radius: Theme.radiusSmall
                        color: row.first ? Theme.surface : Theme.raised
                        Row {
                            anchors.centerIn: parent
                            IconButton {
                                id: upButton
                                soundCue: ""
                                objectName: "queueUp_" + row.index
                                width: 36
                                height: 34
                                iconName: "arrow-up"
                                hint: "Move up (Alt+↑)"
                                Accessible.name: "Move up " + row.description
                                enabled: !row.first
                                onPressed: row.pressedIndex = row.index
                                onClicked: if (row.stillCurrent) queue.step(row.index, -1, true, visualFocus)
                            }
                            IconButton {
                                id: downButton
                                soundCue: ""
                                objectName: "queueDown_" + row.index
                                width: 36
                                height: 34
                                iconName: "arrow-down"
                                hint: "Move down (Alt+↓)"
                                Accessible.name: "Move down " + row.description
                                enabled: row.index < queue.count - 1
                                onPressed: row.pressedIndex = row.index
                                onClicked: if (row.stillCurrent) queue.step(row.index, 1, true, visualFocus)
                            }
                        }
                    }
                    IconButton {
                        id: removeButton
                        soundCue: ""
                        objectName: "queueRemove_" + row.index
                        iconName: "close"
                        hint: "Remove from queue"
                        Accessible.name: "Remove " + row.description + " from queue"
                        destructive: true
                        onPressed: row.pressedIndex = row.index
                        onClicked: if (row.stillCurrent) queue.playOrRemove(row.index, false, visualFocus)
                    }
                    QuietButton {
                        id: playButton
                        soundCue: ""
                        objectName: "queuePlay_" + row.index
                        Layout.leftMargin: 8
                        iconName: "play"
                        text: "Play"
                        highlighted: row.first
                        flat: !row.first
                        enabled: !!row.entry.id && row.entry.fileIndex >= 0
                        Accessible.name: "Play " + row.description
                        Accessible.description: "Playing this file removes it from the queue."
                        onPressed: row.pressedIndex = row.index
                        onClicked: if (row.stillCurrent) queue.playOrRemove(row.index, true, visualFocus)
                    }
                }
            }
        }
    }
}
