pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: root
    required property int total
    required property int matches
    readonly property string query: search.text.trim().toLowerCase()
    readonly property int availability: filter.currentIndex
    readonly property int order: sort.currentIndex
    readonly property bool filtered: query.length > 0 || availability > 0
    signal criteriaChanged()

    function focusSearch() {
        search.forceActiveFocus()
        search.selectAll()
    }

    function resetFilters() {
        filter.currentIndex = 0
        search.clear()
        focusSearch()
        criteriaChanged()
    }

    implicitHeight: 52
    color: Theme.surface
    radius: Theme.radiusLarge
    border.color: Theme.line

    component Picker: ComboBox {
        id: picker
        implicitHeight: 34
        implicitWidth: 134
        font.family: Theme.fontFamily
        font.pixelSize: 13
        leftPadding: 10
        rightPadding: 28
        indicator: Label {
            x: picker.width - width - 10
            anchors.verticalCenter: parent.verticalCenter
            text: "▾"
            color: Theme.secondary
        }
        background: Rectangle {
            radius: Theme.radiusSmall
            color: picker.hovered ? Theme.raisedHover : Theme.raised
            border.color: picker.activeFocus ? Theme.accent : Theme.line
        }
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 16
        anchors.rightMargin: 9
        spacing: 8
        Label {
            text: "Saved streams"
            font.family: Theme.displayFamily
            font.pixelSize: 19
            color: Theme.ink
        }
        Label {
            text: root.filtered ? root.matches + " / " + root.total : root.total.toString()
            font.pixelSize: 13
            font.weight: Font.DemiBold
            color: Theme.secondary
        }
        Item { Layout.fillWidth: true; Layout.maximumWidth: Math.max(0, root.width - 780) }
        TextField {
            id: search
            objectName: "libraryQuery"
            Layout.fillWidth: true
            Layout.minimumWidth: 108
            implicitHeight: 34
            leftPadding: 11
            rightPadding: clearButton.visible ? clearButton.width + 4 : 8
            font.pixelSize: 13
            color: Theme.ink
            placeholderTextColor: Theme.faint
            placeholderText: width > 220 ? "Find a title or file    Ctrl+F" : "Find a title or file"
            Accessible.name: "Find saved streams by title or filename"
            selectByMouse: true
            Keys.onEscapePressed: root.resetFilters()
            onTextEdited: root.criteriaChanged()
            background: Rectangle {
                radius: Theme.radiusSmall
                color: Theme.window
                border.color: search.activeFocus ? Theme.accent : Theme.line
            }
            IconButton {
                id: clearButton
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                visible: search.text.length > 0
                glyph: "×"
                hint: "Clear search"
                onClicked: { search.clear(); root.focusSearch(); root.criteriaChanged() }
            }
        }
        Picker {
            id: filter
            objectName: "libraryFilter"
            Accessible.name: "Filter saved streams by availability"
            model: ["All streams", "On device", "Links only"]
            onActivated: root.criteriaChanged()
        }
        Picker {
            id: sort
            objectName: "librarySort"
            Accessible.name: "Sort saved streams"
            model: ["Recent first", "Title A–Z", "Largest first"]
            onActivated: root.criteriaChanged()
        }
    }
}
