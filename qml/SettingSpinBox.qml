pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls

SpinBox {
    id: root
    implicitWidth: 138
    implicitHeight: 32
    padding: 2
    hoverEnabled: true
    opacity: enabled ? 1 : 0.46
    font.family: Theme.fontFamily
    font.pixelSize: 13
    font.weight: Font.Medium

    contentItem: TextInput {
        text: root.displayText
        font: root.font
        color: Theme.ink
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
        border.color: Theme.accent
        border.width: root.activeFocus ? 2 : 0
    }

    component StepButton: Rectangle {
        id: button
        required property bool increase
        readonly property bool hovered: increase ? root.up.hovered : root.down.hovered
        readonly property bool pressed: increase ? root.up.pressed : root.down.pressed
        x: increase !== root.mirrored ? root.width - width - 2 : 2
        y: 2
        width: 28
        height: root.height - 4
        radius: Math.max(4, Theme.radiusSmall - 2)
        color: pressed ? Theme.accentWash : hovered && enabled ? Theme.raisedHover : "transparent"
        Behavior on color { ColorAnimation { duration: Theme.fastMotion } }
        NavIcon {
            anchors.centerIn: parent
            name: button.increase ? "add" : "minus"
            color: button.pressed ? Theme.accent : Theme.secondary
            opacity: button.enabled ? 1 : 0.4
            width: 16
            height: 16
        }
    }
    down.indicator: StepButton { increase: false }
    up.indicator: StepButton { increase: true }
}
