import QtQuick
import QtQuick.Controls

ToolButton {
    id: root
    required property string hint
    implicitWidth: 24
    implicitHeight: 24
    padding: 0
    hoverEnabled: true
    focusPolicy: Qt.StrongFocus
    Accessible.name: "Help"
    Accessible.description: root.hint
    onClicked: if (!tip.visible) tip.open()
    Shortcut {
        sequence: "Esc"
        enabled: tip.visible
        onActivated: tip.close()
    }

    background: Item {
        Rectangle {
            anchors.centerIn: parent
            width: 18
            height: 18
            radius: width / 2
            color: root.hovered || root.visualFocus ? Theme.accentWash : Theme.raised
            border.color: root.hovered || root.visualFocus ? Theme.accent : Theme.controlEdge
            border.width: root.visualFocus ? 2 : 1
            Behavior on color { ColorAnimation { duration: Theme.fastMotion } }
        }
    }
    contentItem: Text {
        text: "?"
        color: root.hovered || root.visualFocus ? Theme.accent : Theme.secondary
        font.family: Theme.fontFamily
        font.pixelSize: 13
        font.weight: Font.DemiBold
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
    }

    ToolTip {
        id: tip
        objectName: "helpTooltip"
        visible: root.visible && (root.hovered || root.visualFocus)
        text: root.hint
        delay: root.activeFocus ? 0 : 350
        timeout: -1
        margins: 8
        horizontalPadding: 10
        verticalPadding: 7
        width: Math.min(248, Math.ceil(message.implicitWidth) + horizontalPadding * 2,
                        root.Window.width - margins * 2)
        x: (root.width - width) / 2
        y: -height - 4
        contentItem: Text {
            id: message
            text: tip.text
            textFormat: Text.PlainText
            color: Theme.dark ? Theme.ink : Theme.surface
            font.family: Theme.fontFamily
            font.pixelSize: 13
            wrapMode: Text.Wrap
        }
        background: Rectangle {
            color: Theme.dark ? Theme.raisedHover : Theme.ink
            border.color: Qt.alpha(Theme.ink, 0.14)
            radius: Theme.radiusSmall
        }
        enter: Transition {
            NumberAnimation { property: "opacity"; from: 0; to: 1; duration: Theme.fastMotion }
        }
    }
}
