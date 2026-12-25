import QtQuick
import QtQuick.Controls

ToolButton {
    id: root
    property string iconName
    property string glyph
    property string hint
    property bool destructive: false
    property string soundCue: destructive || iconName === "close" ? "back" : "press"
    onClicked: Theme.playSound(soundCue)
    property int iconSize: 18
    readonly property color foreground: destructive && (hovered || visualFocus || down) ? Theme.danger
                                       : checked ? Theme.accent
                                       : hovered || visualFocus ? Theme.ink : Theme.secondary
    implicitWidth: 30
    implicitHeight: 30
    padding: 0
    hoverEnabled: true
    opacity: enabled ? 1 : 0.60
    Accessible.name: root.hint
    scale: root.down && !Theme.reducedMotion ? 0.93 : 1
    Behavior on scale { NumberAnimation { duration: Theme.fastMotion; easing.type: Easing.OutCubic } }

    contentItem: Item {
        NavIcon {
            anchors.centerIn: parent
            width: root.iconSize
            height: root.iconSize
            visible: !!root.iconName
            name: root.iconName
            color: root.foreground
        }
        Text {
            anchors.centerIn: parent
            visible: !root.iconName
            text: root.glyph
            color: root.foreground
            font.family: Theme.fontFamily
            font.pixelSize: 14
            font.weight: Font.DemiBold
        }
    }

    background: Rectangle {
        radius: Theme.radiusSmall
        color: root.checked ? Theme.accentWash : root.destructive ? Theme.dangerWash : Theme.raisedHover
        opacity: root.checked || root.hovered || root.down || root.visualFocus ? 1 : 0
        Behavior on opacity { NumberAnimation { duration: Theme.fastMotion } }
        border.width: root.visualFocus ? 2 : 0
        border.color: Theme.accent
    }

    ToolTip {
        visible: !!root.hint && (root.hovered || root.visualFocus) && !root.down
        text: root.hint
        delay: 550
        horizontalPadding: 10
        verticalPadding: 6
        font.family: Theme.fontFamily
        font.pixelSize: 13
        palette.toolTipText: Theme.dark ? Theme.ink : Theme.surface
        background: Rectangle {
            radius: Theme.radiusSmall
            color: Theme.dark ? Theme.raisedHover : Theme.ink
            border.color: Qt.alpha(Theme.ink, 0.14)
        }
    }
}
