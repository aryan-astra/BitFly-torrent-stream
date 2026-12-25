pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls

SpinBox {
    id: root
    onValueModified: Theme.playSound("tick")
    implicitWidth: 138
    implicitHeight: 32
    padding: 2
    hoverEnabled: true
    font.family: Theme.fontFamily
    font.pixelSize: 14
    font.weight: Font.DemiBold

    contentItem: TextInput {
        text: root.displayText
        font: root.font
        color: root.enabled ? Theme.ink : Theme.faint
        selectionColor: Theme.accent
        selectedTextColor: Theme.accentInk
        horizontalAlignment: TextInput.AlignHCenter
        verticalAlignment: TextInput.AlignVCenter
        readOnly: !root.editable
        selectByMouse: root.editable
        validator: root.validator
        inputMethodHints: root.inputMethodHints
        clip: true
    }
    background: Rectangle {
        radius: Theme.radiusSmall
        color: Theme.raised
        border.color: root.activeFocus ? Theme.accent : root.hovered ? Theme.controlEdge : Theme.line
        border.width: root.activeFocus ? 2 : 1
    }

    component StepButton: Item {
        id: button
        required property bool increase
        readonly property bool hovered: increase ? root.up.hovered : root.down.hovered
        readonly property bool pressed: increase ? root.up.pressed : root.down.pressed
        x: increase !== root.mirrored ? root.width - width - 2 : 2
        y: 2
        width: 28
        height: root.height - 4
        Rectangle {
            anchors.fill: parent
            radius: Math.max(4, Theme.radiusSmall - 2)
            color: button.pressed ? Theme.accentWash : Theme.raisedHover
            opacity: button.pressed || (button.hovered && button.enabled) ? 1 : 0
            Behavior on opacity { NumberAnimation { duration: Theme.fastMotion } }
        }
        NavIcon {
            anchors.centerIn: parent
            name: button.increase ? "add" : "minus"
            color: !button.enabled ? Theme.controlEdge : button.pressed ? Theme.accent : Theme.ink
            width: 16
            height: 16
        }
    }
    down.indicator: StepButton { increase: false }
    up.indicator: StepButton { increase: true }
}
