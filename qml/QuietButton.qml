import QtQuick
import QtQuick.Controls

Button {
    id: root
    property string iconName
    property bool destructive: false
    readonly property color foreground: destructive ? Theme.danger : highlighted ? Theme.accentInk : Theme.ink
    implicitHeight: 32
    leftPadding: iconName ? 11 : 14
    rightPadding: 14
    verticalPadding: 0
    spacing: 6
    hoverEnabled: true
    opacity: enabled ? 1 : 0.46
    font.family: Theme.fontFamily
    font.pixelSize: 13
    font.weight: Font.DemiBold

    contentItem: Item {
        implicitWidth: label.implicitWidth + label.x
        implicitHeight: Math.max(label.implicitHeight, symbol.height)

        NavIcon {
            id: symbol
            anchors.verticalCenter: parent.verticalCenter
            visible: !!root.iconName
            name: root.iconName
            width: 16
            height: 16
            color: root.foreground
        }
        Text {
            id: label
            x: root.iconName ? symbol.width + root.spacing : 0
            width: Math.max(0, parent.width - x)
            height: parent.height
            text: root.text
            textFormat: Text.PlainText
            color: root.foreground
            font: root.font
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            elide: Text.ElideRight
        }
    }

    scale: root.down && !Theme.reducedMotion ? 0.97 : 1
    Behavior on scale { NumberAnimation { duration: Theme.fastMotion; easing.type: Easing.OutCubic } }

    background: Rectangle {
        radius: height / 2
        color: root.destructive ? Theme.dangerWash
             : root.highlighted ? (root.hovered ? Theme.accentHover : Theme.accent)
             : root.hovered || root.down ? Theme.raisedHover : root.flat ? "transparent" : Theme.raised
        border.width: root.visualFocus ? 2 : 0
        border.color: root.highlighted ? Theme.ink : Theme.accent
        Behavior on color { ColorAnimation { duration: Theme.fastMotion } }

        Rectangle {
            anchors.fill: parent
            radius: parent.radius
            color: root.destructive ? Theme.danger : Theme.ink
            opacity: root.down ? 0.12 : root.destructive && root.hovered ? 0.08 : 0
            Behavior on opacity { NumberAnimation { duration: Theme.fastMotion } }
        }
    }
}
