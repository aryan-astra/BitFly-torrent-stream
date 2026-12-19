import QtQuick
import QtQuick.Controls

Button {
    id: root
    implicitHeight: 28
    horizontalPadding: 5
    verticalPadding: 0
    hoverEnabled: true
    opacity: enabled ? 1 : 0.46
    font.family: Theme.fontFamily
    font.pixelSize: 13
    font.weight: Font.Medium
    font.underline: hovered || visualFocus
    Accessible.role: Accessible.Link

    contentItem: Text {
        text: root.text
        textFormat: Text.PlainText
        color: root.hovered || root.down ? Theme.accentHover : Theme.accent
        font: root.font
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }

    background: Rectangle {
        color: root.down ? Theme.accentWash : "transparent"
        border.color: Theme.accent
        border.width: root.visualFocus ? 2 : 0
        radius: Theme.radiusSmall
    }
}
