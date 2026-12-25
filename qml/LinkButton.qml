import QtQuick
import QtQuick.Controls

Button {
    id: root
    property string soundCue: "press"
    onClicked: Theme.playSound(soundCue)
    implicitHeight: 28
    horizontalPadding: 5
    verticalPadding: 0
    hoverEnabled: true
    font.family: Theme.fontFamily
    font.pixelSize: 13
    font.weight: Font.DemiBold
    font.underline: enabled
    Accessible.role: Accessible.Link

    contentItem: Text {
        text: root.text
        textFormat: Text.PlainText
        color: !root.enabled ? Theme.faint : root.hovered || root.down ? Theme.accentHover : Theme.accent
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
