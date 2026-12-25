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
    required property string artworkView
    signal artworkViewRequested(string mode)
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

    component ViewOption: RadioButton {
        id: option
        required property string mode
        required property string hint
        objectName: "artworkView_" + mode
        activeFocusOnTab: checked || activeFocus
        checked: root.artworkView === mode
        onClicked: {
            if (root.artworkView !== mode) Theme.playSound("select")
            root.artworkViewRequested(mode)
        }
        Keys.onLeftPressed: choices.step(option, -1)
        Keys.onRightPressed: choices.step(option, 1)
        width: 78
        height: 30
        padding: 0
        hoverEnabled: true
        indicator: null
        Accessible.name: text
        Accessible.description: hint
        ToolTip.visible: hovered || visualFocus
        ToolTip.delay: 550
        ToolTip.text: hint
        contentItem: Text {
            text: option.text
            font.family: Theme.fontFamily
            font.pixelSize: 13
            font.weight: option.checked ? Font.Bold : Font.DemiBold
            color: option.checked ? Theme.accentInk : Theme.secondary
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
        }
        background: Rectangle {
            radius: height / 2
            color: option.checked ? Theme.accent : option.hovered ? Theme.raisedHover : "transparent"
            border.color: option.checked ? Theme.accentInk : Theme.ink
            border.width: option.visualFocus ? 2 : 0
        }
    }

    RowLayout {
        anchors.fill: parent
        spacing: 8

        Rectangle {
            Accessible.role: Accessible.Grouping
            Accessible.name: "Library artwork"
            implicitWidth: choices.width + 6
            implicitHeight: choices.height + 6
            color: Theme.raised
            radius: height / 2
            Row {
                id: choices
                function step(current, direction) {
                    const index = (children.indexOf(current) + direction + children.length) % children.length
                    const next = children[index]
                    next.forceActiveFocus(Qt.TabFocusReason)
                    next.click()
                }
                anchors.centerIn: parent
                ViewOption { mode: "poster"; text: "Posters"; hint: "Show posters and custom covers" }
                ViewOption { mode: "title"; text: "Names"; hint: "Show names without artwork" }
                ViewOption { mode: "frame"; text: "Frames"; hint: "Show captured video frames when available" }
            }
        }
        Label {
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            Layout.leftMargin: 2
            font.family: Theme.fontFamily
            font.pixelSize: 13
            font.weight: Font.Medium
            text: root.filtered ? root.matches + " of " + root.total + " streams" : ""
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
            soundCue: "select"
            iconName: root.fanView ? "grid" : "cards"
            hint: root.fanView ? "Show grid" : "Show card fan"
            onClicked: root.switchView()
        }
    }
}
