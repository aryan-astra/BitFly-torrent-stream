pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Popup {
    id: chooser
    required property var controller
    signal browse()
    property var players: []
    anchors.centerIn: Overlay.overlay
    modal: true
    focus: true
    padding: 22
    width: Math.min(478, parent.width - 48)
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
    function choose(player) {
        if (!player) return
        Theme.playSound("select")
        controller.setPlayerPath(player.url)
        close()
    }
    onAboutToShow: players = controller.installedPlayers()
    onOpened: {
        if (players.length) {
            const selected = players.findIndex(item => item.current)
            applications.currentIndex = Math.max(0, selected)
            applications.forceActiveFocus(Qt.TabFocusReason)
        } else {
            browseButton.forceActiveFocus(Qt.TabFocusReason)
        }
    }
    background: Rectangle {
        color: Theme.surface
        radius: Theme.radiusLarge
        border.color: Theme.line
    }
    contentItem: ColumnLayout {
        spacing: 12
        Label {
            text: "Default player for BitFly"
            color: Theme.ink
            font.pixelSize: 20
            font.weight: Font.DemiBold
        }
        Label {
            Layout.fillWidth: true
            text: "Choose a desktop player that accepts HTTP streams. Windows defaults stay the same."
            wrapMode: Text.Wrap
            color: Theme.secondary
        }
        ListView {
            id: applications
            visible: count > 0
            objectName: "installedPlayers"
            model: chooser.players
            Layout.fillWidth: true
            Layout.preferredHeight: Math.min(4, count) * 58
            clip: true
            keyNavigationWraps: true
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ScrollBar {}
            Keys.onReturnPressed: chooser.choose(chooser.players[currentIndex])
            Keys.onEnterPressed: chooser.choose(chooser.players[currentIndex])
            Keys.onSpacePressed: chooser.choose(chooser.players[currentIndex])
            delegate: AbstractButton {
                id: option
                required property var modelData
                width: applications.width - 10
                height: 58
                hoverEnabled: true
                focusPolicy: Qt.NoFocus
                Accessible.name: modelData.name + (modelData.current ? ", selected" : "")
                Accessible.description: modelData.path
                background: Rectangle {
                    radius: Theme.radiusSmall
                    color: option.hovered ? Theme.raised : option.modelData.current ? Theme.accentWash : "transparent"
                    border.color: applications.activeFocus && option.ListView.isCurrentItem ? Theme.accent : "transparent"
                }
                contentItem: RowLayout {
                    spacing: 10
                    NavIcon {
                        Layout.leftMargin: 12
                        name: option.modelData.current ? "check" : "play"
                        color: option.modelData.current ? Theme.accent : Theme.faint
                        Layout.preferredWidth: 18
                        Layout.preferredHeight: 18
                    }
                    ColumnLayout {
                        Layout.fillWidth: true
                        Layout.rightMargin: 9
                        spacing: 2
                        MediaLabel {
                            Layout.fillWidth: true
                            text: option.modelData.name
                            color: Theme.ink
                            font.weight: Font.DemiBold
                            font.pixelSize: 15
                        }
                        MediaLabel {
                            Layout.fillWidth: true
                            text: option.modelData.path
                            elide: Text.ElideMiddle
                        }
                    }
                }
                onClicked: chooser.choose(modelData)
            }
        }
        RowLayout {
            Layout.fillWidth: true
            Item { Layout.fillWidth: true }
            QuietButton { text: "Cancel"; soundCue: "back"; onClicked: chooser.close() }
            QuietButton {
                id: browseButton
                text: "Browse\u2026"
                iconName: "folder"
                highlighted: true
                onClicked: { chooser.close(); chooser.browse() }
            }
        }
    }
}
