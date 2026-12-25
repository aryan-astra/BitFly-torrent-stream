import QtQuick
import QtQuick.Controls

Switch {
    id: root
    onToggled: Theme.playSound(checked ? "select" : "back")
    implicitWidth: implicitContentWidth
    implicitHeight: 32
    padding: 0
    spacing: 9
    hoverEnabled: true
    opacity: enabled ? 1 : 0.65
    font.family: Theme.fontFamily
    font.pixelSize: 14

    indicator: Rectangle {
        id: track
        width: 40
        height: 22
        x: root.text ? (root.mirrored ? root.width - width : 0) : (root.width - width) / 2
        y: (root.height - height) / 2
        radius: height / 2
        color: Qt.alpha(Theme.ink, root.hovered ? 0.56 : 0.49)
        Behavior on color { ColorAnimation { duration: Theme.fastMotion } }

        Rectangle {
            anchors.fill: parent
            radius: parent.radius
            color: root.hovered ? Theme.accentHover : Theme.accent
            opacity: root.position
            Behavior on opacity {
                enabled: !root.down && !Theme.reducedMotion
                NumberAnimation { duration: Theme.fastMotion; easing.type: Easing.OutCubic }
            }
        }
        Rectangle {
            anchors.fill: parent
            anchors.margins: -3
            radius: height / 2
            visible: root.visualFocus
            color: "transparent"
            border.color: Theme.accent
            border.width: 2
        }
        Rectangle {
            height: track.height - 4
            width: height
            x: 2 + root.visualPosition * (track.width - width - 4)
            y: 2
            radius: height / 2
            color: Theme.accentInk
            scale: root.down && !Theme.reducedMotion ? 0.90 : 1
            Behavior on scale { NumberAnimation { duration: Theme.fastMotion; easing.type: Easing.OutCubic } }
            Behavior on x {
                enabled: !root.down && !Theme.reducedMotion
                NumberAnimation { duration: Theme.fastMotion; easing.type: Easing.OutCubic }
            }
            NavIcon {
                anchors.centerIn: parent
                name: "check"
                width: 14
                height: 14
                color: Theme.accent
                opacity: root.checked ? 1 : 0
                Behavior on opacity { NumberAnimation { duration: Theme.fastMotion } }
            }
        }
    }

    contentItem: Text {
        leftPadding: root.mirrored ? 0 : track.width + (root.text ? root.spacing : 0)
        rightPadding: root.mirrored ? track.width + (root.text ? root.spacing : 0) : 0
        text: root.text
        textFormat: Text.PlainText
        color: Theme.ink
        font: root.font
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }
}
