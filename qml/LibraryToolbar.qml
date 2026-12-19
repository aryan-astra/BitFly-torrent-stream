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
    required property string query
    required property bool allCovered
    required property bool posterBusy
    required property bool postersEnabled
    required property string posterStatus
    signal findPosters()
    signal clearQuery()
    readonly property int availability: filter.currentIndex
    readonly property int order: sort.currentIndex
    readonly property bool filtered: query.length > 0 || availability > 0
    signal criteriaChanged()

    function resetFilters() {
        filter.currentIndex = 0
        clearQuery()
        criteriaChanged()
    }

    implicitHeight: 40

    RowLayout {
        anchors.fill: parent
        spacing: 8

        QuietButton {
            objectName: "findPosters"
            iconName: "image"
            visible: !root.allCovered && !root.posterBusy
            text: root.postersEnabled ? "Retry posters" : "Find posters"
            onClicked: root.findPosters()
            ToolTip.visible: hovered || visualFocus
            ToolTip.delay: 400
            ToolTip.text: "Send cleaned titles to FreeAPI.pro and load matching posters from Amazon."
        }
        Label {
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            Layout.leftMargin: 2
            font.pixelSize: 13
            font.weight: Font.Medium
            text: root.allCovered && !root.posterBusy
                ? (root.filtered ? root.matches + " of " + root.total + " streams" : "")
                : root.postersEnabled ? (root.posterStatus || "Online posters on")
                : "Send titles to FreeAPI.pro"
            textFormat: Text.PlainText
            color: Theme.secondary
            elide: Text.ElideRight
            ToolTip.visible: truncated && statusHover.hovered
            ToolTip.text: text
            HoverHandler { id: statusHover }
        }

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
