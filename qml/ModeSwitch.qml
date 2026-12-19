pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls

AbstractButton {
    id: control
    implicitWidth: 74
    implicitHeight: 36
    readonly property string iconName: Theme.dark ? "sun" : "moon"
    Accessible.name: Theme.dark ? "Use light theme" : "Use dark theme"
    hoverEnabled: true
    ToolTip.visible: hovered || visualFocus
    ToolTip.delay: 550
    ToolTip.text: Accessible.name

    background: Rectangle {
        radius: height / 2
        color: Theme.raised
        border.color: control.visualFocus ? Theme.accent : Qt.alpha(Theme.ink, control.hovered ? 0.20 : 0.08)
        border.width: control.visualFocus ? 2 : 1
    }
    contentItem: Item {
        Rectangle {
            x: Theme.dark ? parent.width - width - 4 : 4
            anchors.verticalCenter: parent.verticalCenter
            height: parent.height - 8
            width: height
            radius: height / 2
            color: Theme.dark ? Theme.raisedHover : Theme.surface
            border.color: control.hovered ? Theme.accent : Theme.controlEdge
            Behavior on x { NumberAnimation { duration: Theme.motion; easing.type: Easing.InOutCubic } }
        }
        NavIcon {
            name: "sun"
            width: 18
            height: width
            x: (parent.height - width) / 2
            anchors.verticalCenter: parent.verticalCenter
            color: Theme.dark ? Theme.faint : Theme.warning
        }
        NavIcon {
            name: "moon"
            width: 17
            height: width
            x: parent.width - (parent.height + width) / 2
            anchors.verticalCenter: parent.verticalCenter
            color: Theme.dark ? Theme.accent : Theme.secondary
        }
    }
}
