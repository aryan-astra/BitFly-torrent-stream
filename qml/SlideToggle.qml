import QtQuick
import QtQuick.Controls

Switch {
    id: root
    implicitWidth: implicitContentWidth
    implicitHeight: 32
    padding: 0
    spacing: 9
    hoverEnabled: true
    opacity: enabled ? 1 : 0.46
    font.family: Theme.fontFamily
    font.pixelSize: 14

    indicator: Rectangle {
        id: track
        width: 40
        height: 23
        x: root.text ? (root.mirrored ? root.width - width : 0) : (root.width - width) / 2
        y: (root.height - height) / 2
        radius: height / 2
        color: root.checked ? (root.hovered ? Theme.accentHover : Theme.accent)
                            : Qt.alpha(Theme.ink, root.hovered ? 0.34 : 0.25)
        Behavior on color { ColorAnimation { duration: Theme.fastMotion } }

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
            width: height + (root.down ? 3 : 0)
            x: 2 + root.visualPosition * (track.width - width - 4)
            y: 2
            radius: height / 2
            color: "white"
            border.color: "#10000000"
            Behavior on width { NumberAnimation { duration: Theme.fastMotion } }
            Behavior on x {
                enabled: !root.down && !Theme.reducedMotion
                NumberAnimation { duration: Theme.motion; easing.type: Easing.OutCubic }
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
