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
    Keys.onEscapePressed: event => {
        event.accepted = tip.visible
        if (tip.visible) tip.close()
    }

    background: Item {
        Rectangle {
            anchors.centerIn: parent
            width: 17
            height: 17
            radius: width / 2
            color: root.hovered || root.visualFocus ? Theme.accent : Theme.raised
            Behavior on color { ColorAnimation { duration: Theme.fastMotion } }
        }
    }
    contentItem: Text {
        text: "?"
        color: root.hovered || root.visualFocus ? Theme.accentInk : Theme.secondary
        font.family: Theme.fontFamily
        font.pixelSize: 12
        font.weight: Font.DemiBold
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
    }

    ToolTip {
        id: tip
        objectName: "helpTooltip"
        visible: root.visible && (root.hovered || root.activeFocus)
        text: root.hint
        delay: root.activeFocus ? 0 : 350
        timeout: -1
        margins: 12
        horizontalPadding: 14
        verticalPadding: 11
        width: Math.min(312, message.implicitWidth + 28, root.Window.width - 24)
        x: (root.width - width) / 2
        y: -height - 4
        contentItem: Text {
            id: message
            text: tip.text
            textFormat: Text.PlainText
            color: Theme.surface
            font.family: Theme.fontFamily
            font.pixelSize: 13
            lineHeight: 1.15
            wrapMode: Text.Wrap
        }
        background: Rectangle {
            color: Theme.ink
            radius: Theme.radius
        }
        enter: Transition {
            NumberAnimation { property: "opacity"; from: 0; to: 1; duration: Theme.fastMotion }
        }
    }
}
