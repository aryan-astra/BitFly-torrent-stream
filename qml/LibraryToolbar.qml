pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: root
    required property bool fanView
    signal switchView()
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

    implicitHeight: 40

    RowLayout {
        anchors.fill: parent
        spacing: 8

        TextField {
            id: search
            objectName: "libraryQuery"
            Layout.fillWidth: true
            Layout.preferredWidth: 332
            Layout.minimumWidth: 128
            Layout.maximumWidth: 332
            implicitWidth: 240
            implicitHeight: 36
            leftPadding: 36
            rightPadding: clearButton.visible ? clearButton.width + 6 : shortcut.visible ? 60 : 10
            font.family: Theme.fontFamily
            font.pixelSize: 14
            color: Theme.ink
            placeholderTextColor: Theme.faint
            placeholderText: width > 185 ? "Find a title or file" : "Find a title"
            Accessible.name: "Find saved streams by title or filename"
            selectByMouse: true
            Keys.onEscapePressed: root.resetFilters()
            onTextEdited: root.criteriaChanged()
            background: Rectangle {
                radius: Theme.radius
                color: search.activeFocus ? Theme.surface : Theme.panel
                border.color: search.activeFocus ? Theme.accent : "transparent"
                Behavior on color { ColorAnimation { duration: Theme.fastMotion } }
            }
            NavIcon {
                anchors.left: parent.left
                anchors.leftMargin: 11
                anchors.verticalCenter: parent.verticalCenter
                width: 17
                height: 17
                name: "search"
                color: search.activeFocus ? Theme.accent : Theme.faint
            }
            Label {
                id: shortcut
                anchors.right: parent.right
                anchors.rightMargin: 13
                anchors.verticalCenter: parent.verticalCenter
                visible: !search.activeFocus && !search.text.length && search.width > 230
                text: "Ctrl+F"
                font.family: Theme.fontFamily
                font.pixelSize: 12
                color: Theme.faint
            }
            IconButton {
                id: clearButton
                anchors.right: parent.right
                anchors.rightMargin: 3
                anchors.verticalCenter: parent.verticalCenter
                visible: search.text.length > 0
                iconName: "close"
                hint: "Clear search"
                onClicked: {
                    search.clear()
                    root.focusSearch()
                    root.criteriaChanged()
                }
            }
        }

        Label {
            Layout.leftMargin: 6
            visible: !root.fanView && root.width >= 594
            text: root.filtered ? root.matches + " of " + root.total : root.total + " saved"
            font.family: Theme.fontFamily
            font.pixelSize: 13
            color: Theme.faint
        }
        Item { Layout.fillWidth: true; Layout.preferredWidth: 0 }

        PolishedCombo {
            id: filter
            objectName: "libraryFilter"
            Accessible.name: "Filter saved streams by availability"
            compact: true
            iconName: "filter"
            Layout.preferredWidth: 139
            model: ["All streams", "On device", "Links only"]
            onActivated: root.criteriaChanged()
        }
        PolishedCombo {
            id: sort
            objectName: "librarySort"
            Accessible.name: "Sort saved streams"
            compact: true
            iconName: "sort"
            Layout.preferredWidth: 145
            model: ["Recent first", "Title A–Z", "Largest first"]
            onActivated: root.criteriaChanged()
        }
        IconButton {
            objectName: "switchShelf"
            iconName: root.fanView ? "grid" : "cards"
            hint: root.fanView ? "Show grid" : "Show card fan"
            onClicked: root.switchView()
        }
    }
}
