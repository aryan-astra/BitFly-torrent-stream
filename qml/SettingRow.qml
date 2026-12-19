import QtQuick
import QtQuick.Layouts

Item {
    id: root
    property string title
    property string hint
    property string detail
    default property alias content: slot.data
    readonly property bool stacked: slot.implicitWidth > 0 && width < slot.implicitWidth + 208
    implicitHeight: 12 + (stacked ? labels.height + 8 + slot.height : Math.max(labels.height, slot.height))
    Layout.fillWidth: true

    Column {
        id: labels
        y: root.stacked ? 6 : Math.round((root.height - height) / 2)
        width: root.stacked || !slot.width ? root.width : Math.max(0, root.width - slot.width - 20)
        spacing: 2

        Row {
            width: labels.width
            height: Math.max(titleLabel.implicitHeight, help.height)
            spacing: 4
            Text {
                id: titleLabel
                width: Math.min(implicitWidth, Math.max(0, parent.width - (help.visible ? help.width + parent.spacing : 0)))
                anchors.verticalCenter: parent.verticalCenter
                text: root.title
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                color: Theme.ink
                font.family: Theme.fontFamily
                font.pixelSize: 14
                font.weight: Font.DemiBold
            }
            HelpDot {
                id: help
                anchors.verticalCenter: parent.verticalCenter
                objectName: "help_" + root.title
                visible: !!root.hint
                hint: root.hint
                Accessible.name: "Help for " + root.title
            }
        }
        Text {
            visible: !!root.detail
            width: labels.width
            text: root.detail
            textFormat: Text.PlainText
            color: Theme.secondary
            font.family: Theme.fontFamily
            font.pixelSize: 13
            wrapMode: Text.Wrap
        }
    }

    RowLayout {
        id: slot
        width: Math.min(root.width, implicitWidth)
        x: root.stacked ? 0 : root.width - width
        y: root.stacked ? labels.y + labels.height + 8 : Math.round((root.height - height) / 2)
        spacing: 8
    }
}
