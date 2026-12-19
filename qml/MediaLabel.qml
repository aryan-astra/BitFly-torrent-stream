pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls

Label {
    id: root
    property string details: truncated ? text : ""

    textFormat: Text.PlainText
    color: Theme.secondary
    font.family: Theme.fontFamily
    font.pixelSize: 13
    elide: Text.ElideRight

    HoverHandler { id: hover }
    Loader {
        active: hover.hovered && root.details.length > 0
        sourceComponent: ToolTip {
            id: tip
            parent: root
            visible: true
            delay: 550
            width: Math.min(360, implicitWidth)
            text: root.details
            contentItem: Text {
                text: tip.text
                textFormat: Text.PlainText
                color: Theme.ink
                font.family: Theme.fontFamily
                font.pixelSize: 13
                wrapMode: Text.Wrap
            }
            background: Rectangle {
                color: Theme.surface
                border.color: Theme.line
                radius: Theme.radiusSmall
            }
        }
    }
}
