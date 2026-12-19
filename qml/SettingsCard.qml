import QtQuick
import QtQuick.Layouts

Rectangle {
    id: root
    property string title
    property string iconName
    default property alias content: slot.data

    implicitHeight: shell.implicitHeight + 30
    Layout.fillWidth: true
    radius: Theme.radiusLarge
    color: Theme.panel
    border.width: Theme.glass ? 1 : 0
    border.color: Theme.edge

    ColumnLayout {
        id: shell
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.leftMargin: 20
        anchors.rightMargin: 20
        anchors.topMargin: 16
        spacing: 7

        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            NavIcon {
                visible: !!root.iconName
                name: root.iconName
                color: Theme.accent
                Layout.preferredWidth: 18
                Layout.preferredHeight: 18
            }
            Text {
                Layout.fillWidth: true
                text: root.title
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                color: Theme.ink
                font.family: Theme.fontFamily
                font.pixelSize: 17
                font.weight: Font.DemiBold
            }
        }

        ColumnLayout {
            id: slot
            Layout.fillWidth: true
            spacing: 4
        }
    }
}
