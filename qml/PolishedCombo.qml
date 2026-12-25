pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls

ComboBox {
    id: root
    property bool compact: false
    property string iconName
    property string placeholderText
    onActivated: Theme.playSound("select")
    property int elide: Text.ElideRight
    readonly property color symbolColor: !enabled ? Theme.controlEdge : down ? Theme.accent : Theme.secondary

    implicitWidth: 154
    implicitHeight: compact ? 30 : 34
    leftPadding: (compact ? 9 : 12) + (iconName ? 22 : 0)
    rightPadding: compact ? 26 : 30
    verticalPadding: 0
    hoverEnabled: true
    font.family: Theme.fontFamily
    font.pixelSize: compact ? 13 : 14
    font.weight: compact ? Font.DemiBold : Font.Medium

    NavIcon {
        visible: !!root.iconName
        name: root.iconName
        x: root.leftPadding - 22
        anchors.verticalCenter: parent.verticalCenter
        color: root.symbolColor
        width: 16
        height: 16
    }
    indicator: NavIcon {
        name: "down"
        width: 14
        height: 14
        x: root.width - width - (root.compact ? 8 : 10)
        y: (root.height - height) / 2
        color: root.symbolColor
        rotation: root.popup.visible ? 180 : 0
        Behavior on rotation { NumberAnimation { duration: Theme.fastMotion; easing.type: Easing.OutCubic } }
    }
    contentItem: Text {
        text: root.displayText || root.placeholderText
        textFormat: Text.PlainText
        color: root.enabled && root.displayText ? Theme.ink : Theme.faint
        font: root.font
        verticalAlignment: Text.AlignVCenter
        elide: root.elide
    }
    background: Rectangle {
        radius: Theme.radiusSmall
        color: root.compact ? "transparent" : root.enabled ? Theme.raised : Qt.alpha(Theme.raised, 0.62)
        border.width: root.visualFocus ? 2 : root.compact || !root.enabled ? 0 : 1
        border.color: root.visualFocus ? Theme.accent : root.hovered ? Theme.controlEdge : Theme.line
        Rectangle {
            anchors.fill: parent
            anchors.margins: parent.border.width
            radius: parent.radius - parent.border.width
            color: root.down ? Theme.accentWash : Theme.raisedHover
            opacity: root.down || root.hovered ? 1 : 0
            Behavior on opacity { NumberAnimation { duration: Theme.fastMotion } }
        }
    }

    delegate: ItemDelegate {
        id: option
        required property var model
        required property int index
        width: ListView.view.width
        implicitHeight: 32
        text: model[root.textRole]
        leftPadding: 10
        rightPadding: 30
        highlighted: root.highlightedIndex === index
        hoverEnabled: true
        contentItem: Text {
            text: option.text
            textFormat: Text.PlainText
            color: Theme.ink
            font: root.font
            verticalAlignment: Text.AlignVCenter
            elide: root.elide
        }
        NavIcon {
            visible: root.currentIndex === option.index
            name: "check"
            width: 15
            height: 15
            anchors.right: parent.right
            anchors.rightMargin: 9
            anchors.verticalCenter: parent.verticalCenter
            color: Theme.accent
        }
        background: Rectangle {
            radius: Theme.radiusSmall
            color: option.highlighted ? Theme.accentWash : "transparent"
            border.color: Theme.controlEdge
            border.width: option.highlighted ? 1 : 0
        }
    }

    popup: Popup {
        onAboutToShow: Theme.playSound("press")
        y: root.height + 5
        width: Math.max(root.width, 156)
        padding: 5
        margins: 8
        implicitHeight: Math.min(list.contentHeight + verticalPadding * 2, 300)
        contentItem: ListView {
            id: list
            clip: true
            model: root.delegateModel
            currentIndex: root.highlightedIndex
            highlightMoveDuration: 0
            boundsBehavior: Flickable.StopAtBounds
            ScrollIndicator.vertical: ScrollIndicator {}
        }
        background: Rectangle {
            radius: Theme.radius
            color: Theme.surface
            border.color: Theme.line
        }
        enter: Transition {
            NumberAnimation { property: "opacity"; from: 0; to: 1; duration: Theme.fastMotion }
        }
    }
}
