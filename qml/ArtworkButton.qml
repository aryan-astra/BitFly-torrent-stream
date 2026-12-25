pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

IconButton {
    id: root
    required property var entry
    property string artworkView
    property bool live: false
    property bool autoCapture: false
    signal chooseFile()
    signal selectMode(string mode)
    signal capture()
    signal resetCover()

    readonly property bool useFrame: live ? entry.artworkMode === "frame" && (hasFrame || autoCapture)
                                          : artworkView === "frame"
    readonly property bool useCover: live ? !useFrame : artworkView === "poster"
    readonly property bool hasFrame: entry.hasFrame === true
    readonly property bool hasCustom: entry.hasCustomCover === true
    readonly property bool hasPoster: entry.hasPoster === true || entry.thumbnailKind === "poster"

    objectName: "artwork_" + entry.id
    iconName: "image"
    hint: "Change artwork"
    Accessible.name: hint + " for " + (entry.name || "torrent")
    onClicked: options.popup(root, 0, height + 5)

    component Option: MenuItem {
        id: option
        required property string symbol
        property bool offered: true
        onTriggered: Theme.playSound(symbol === "trash" ? "back" : "select")
        implicitHeight: 36
        visible: offered
        height: offered ? implicitHeight : 0
        leftPadding: 10
        rightPadding: 10
        indicator: null
        contentItem: RowLayout {
            spacing: 10
            NavIcon {
                name: option.checked ? "check" : option.symbol
                color: option.checked ? Theme.accent : Theme.secondary
                Layout.preferredWidth: 17
                Layout.preferredHeight: 17
            }
            Label {
                Layout.fillWidth: true
                text: option.text
                color: Theme.ink
                font.family: Theme.fontFamily
                font.pixelSize: 14
            }
        }
        background: Rectangle {
            radius: Theme.radiusSmall
            color: option.highlighted ? Theme.raisedHover : "transparent"
        }
    }

    Menu {
        id: options
        width: 242
        // Give the popup its final size before the list lays out its delegates.
        height: 2 * padding + choose.height + poster.height + frame.height + refresh.height + remove.height
        margins: 8
        padding: 5
        background: Rectangle {
            color: Theme.surface
            radius: Theme.radius
            border.color: Theme.line
        }
        Option {
            id: choose
            symbol: "image"
            text: "Choose local image…"
            onTriggered: root.chooseFile()
        }
        Option {
            id: poster
            symbol: "image"
            offered: root.hasCustom || root.hasPoster || (root.live && root.useFrame)
            action: Action {
                objectName: "useCover_" + root.entry.id
                text: !root.live ? "Show posters in library"
                    : root.hasCustom ? "Use custom image" : root.hasPoster ? "Use poster" : "Hide video frame"
                checkable: root.hasCustom || root.hasPoster
                checked: root.useCover
                enabled: !root.useCover
                onTriggered: root.selectMode("cover")
            }
        }
        Option {
            id: frame
            symbol: "film"
            offered: root.hasFrame || root.live
            action: Action {
                objectName: "useFrame_" + root.entry.id
                text: !root.live ? "Show frames in library"
                    : root.hasFrame ? "Use video frame" : "Capture video frame"
                checkable: root.hasFrame
                checked: root.useFrame && root.hasFrame
                enabled: root.hasFrame ? !root.useFrame : root.live
                onTriggered: root.selectMode("frame")
            }
        }
        Option {
            id: refresh
            offered: root.live && root.hasFrame
            symbol: "retry"
            text: "Capture new frame"
            onTriggered: root.capture()
        }
        Option {
            id: remove
            offered: root.hasCustom
            symbol: "trash"
            text: "Remove custom image"
            onTriggered: root.resetCover()
        }
    }
}
