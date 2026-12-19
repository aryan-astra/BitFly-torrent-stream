import QtQuick
import QtQuick.Controls

AbstractButton {
    id: root
    required property string label
    required property string iconName
    property bool selected: false
    implicitHeight: 38
    hoverEnabled: true
    Accessible.name: label
    Accessible.selected: selected
    scale: down && !Theme.reducedMotion ? 0.96 : 1
    Behavior on scale { NumberAnimation { duration: Theme.fastMotion; easing.type: Easing.OutCubic } }
    background: Rectangle {
        radius: height / 2
        color: !root.selected && root.hovered ? Qt.alpha(Theme.ink, 0.06) : "transparent"
        border.width: root.visualFocus ? 2 : 0
        border.color: Theme.accent
    }
    contentItem: Item {
        Row {
            anchors.centerIn: parent
            spacing: root.width < 100 ? 5 : 7
            NavIcon {
                anchors.verticalCenter: parent.verticalCenter
                width: 18
                height: width
                name: root.iconName
                color: root.selected ? Theme.accent : caption.color
            }
            Label {
                id: caption
                text: root.label
                font.family: Theme.fontFamily
                font.pixelSize: root.width < 100 ? 13 : 14
                font.weight: root.selected ? Font.Bold : Font.DemiBold
                color: root.selected ? Theme.accent : (root.hovered ? Theme.ink : Theme.secondary)
            }
        }
    }
}
