import QtQuick
import QtQuick.Controls

ItemDelegate {
    id: root
    required property string label
    required property string iconName
    property int count: 0
    property bool selected: false
    implicitHeight: 48
    hoverEnabled: true
    leftPadding: 12
    rightPadding: 10
    Accessible.name: root.label
    Accessible.selected: root.selected
    background: Rectangle {
        radius: Theme.radius
        color: root.selected ? Theme.accentWash : (root.hovered ? Theme.raised : "transparent")
        Behavior on color { ColorAnimation { duration: Theme.motion } }
        border.width: root.activeFocus ? 1 : 0
        border.color: Theme.accent
        Rectangle {
            opacity: root.selected ? 1 : 0
            Behavior on opacity { NumberAnimation { duration: Theme.fastMotion } }
            width: 3
            height: root.selected ? 26 : 0
            Behavior on height { NumberAnimation { duration: Theme.motion; easing.type: Easing.OutCubic } }
            radius: 2
            color: Theme.accent
            anchors.left: parent.left
            anchors.verticalCenter: parent.verticalCenter
        }
    }
    Rectangle {
        visible: root.count > 0
        anchors.right: parent.right
        anchors.rightMargin: 10
        anchors.verticalCenter: parent.verticalCenter
        color: root.selected ? Theme.surface : Theme.raised
        width: countText.implicitWidth + 14
        height: 22
        radius: 11
        Text {
            id: countText
            anchors.centerIn: parent
            text: root.count > 99 ? "99+" : root.count.toString()
            font.family: Theme.fontFamily
            color: root.selected ? Theme.accent : Theme.secondary
            font.pixelSize: 12
            font.weight: Font.DemiBold
        }
    }
    contentItem: Row {
        spacing: 9
        NavIcon {
            name: root.iconName
            color: root.selected ? Theme.accent : Theme.faint
            anchors.verticalCenter: parent.verticalCenter
            rotation: Theme.reducedMotion ? 0 : root.down ? 5 : (root.hovered && !Theme.reducedMotion ? -6 : 0)
            scale: Theme.reducedMotion ? 1 : root.down ? 0.92 : (root.hovered && !Theme.reducedMotion ? 1.08 : 1)
            Behavior on rotation { NumberAnimation { duration: Theme.fastMotion; easing.type: Easing.OutCubic } }
            Behavior on scale { NumberAnimation { duration: Theme.fastMotion; easing.type: Easing.OutCubic } }
        }
        Text {
            text: root.label
            color: root.selected ? Theme.ink : Theme.secondary
            font.family: Theme.fontFamily
            font.pixelSize: 14
            font.weight: root.selected ? Font.DemiBold : Font.Normal
            anchors.verticalCenter: parent.verticalCenter
        }
    }
}
