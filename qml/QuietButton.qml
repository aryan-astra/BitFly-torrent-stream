import QtQuick
import QtQuick.Controls

Button {
    id: root
    property string iconName
    property bool destructive: false
    property string soundCue: destructive ? "back" : "press"
    onClicked: Theme.playSound(soundCue)
    property color foreground: !enabled ? Theme.faint : destructive ? Theme.danger
                               : highlighted ? Theme.accentInk : Theme.ink
    implicitHeight: 32
    leftPadding: iconName ? 10 : 12
    rightPadding: 12
    verticalPadding: 0
    spacing: 6
    hoverEnabled: true
    font.family: Theme.fontFamily
    font.pixelSize: 14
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
        radius: Theme.radiusSmall
        color: !root.enabled ? (root.flat ? "transparent" : Qt.alpha(Theme.raised, 0.62))
             : root.destructive ? Theme.dangerWash
             : root.highlighted ? Theme.accent : root.flat ? "transparent" : Theme.raised
        border.width: root.visualFocus && !root.highlighted ? 2
                    : !root.enabled || root.flat || root.destructive || root.highlighted ? 0 : 1
        border.color: root.visualFocus ? Theme.accent : Theme.line

        Rectangle {
            anchors.fill: parent
            anchors.margins: -4
            visible: root.visualFocus && root.highlighted
            radius: parent.radius + 4
            color: "transparent"
            border.color: Theme.accent
            border.width: 2
        }

        Rectangle {
            anchors.fill: parent
            anchors.margins: parent.border.width
            radius: parent.radius - parent.border.width
            color: root.highlighted ? Theme.accentHover : Theme.raisedHover
            opacity: root.enabled && !root.destructive && (root.hovered || root.down) ? 1 : 0
            Behavior on opacity { NumberAnimation { duration: Theme.fastMotion } }
        }
        Rectangle {
            anchors.fill: parent
            radius: parent.radius
            color: root.destructive ? Theme.danger : Theme.ink
            opacity: root.down ? 0.12 : root.destructive && root.hovered ? 0.08 : 0
            Behavior on opacity { NumberAnimation { duration: Theme.fastMotion } }
        }
    }
}
