pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls

// A frame can only be captured during a live session. A saved frame can
// still be selected offline, including after automatic previews are disabled.
QuietButton {
    id: root
    required property var entry
    property bool live: false
    property bool autoCapture: false
    signal chooseFile()
    signal selectMode(string mode)
    signal capture()
    signal resetCover()

    readonly property bool useFrame: entry.artworkMode === "frame" && (hasFrame || (live && autoCapture))
    readonly property bool hasFrame: entry.hasFrame === true
    readonly property bool hasCustom: entry.hasCustomCover === true
    readonly property bool canSelectFrame: live || hasFrame
    objectName: "artwork_" + entry.id
    text: (entry.thumbnailKind === "frame" ? "Frame" : "Cover") + "  ▾"
    font.pixelSize: 12
    implicitHeight: 28
    leftPadding: 10
    rightPadding: 10
    Accessible.name: "Choose artwork for " + (entry.name || "torrent")
    onClicked: options.popup(root, 0, height + 4)

    Menu {
        id: options
        width: 246
        margins: 8
        padding: 5
        background: Rectangle { color: Theme.surface; radius: Theme.radius; border.color: Theme.line }
        Action {
            objectName: "useCover_" + root.entry.id
            text: root.hasCustom ? "Use custom cover" : "Use generated cover"
            checkable: true
            checked: !root.useFrame
            enabled: root.useFrame
            onTriggered: root.selectMode("cover")
        }
        Action {
            objectName: "useFrame_" + root.entry.id
            text: root.canSelectFrame ? "Use video frame" : "Reopen to capture a frame"
            checkable: true
            checked: root.useFrame && root.canSelectFrame
            enabled: root.canSelectFrame && (!root.useFrame || !root.hasFrame)
            onTriggered: root.selectMode("frame")
        }
        MenuSeparator {}
        Action { text: "Choose cover image…"; onTriggered: root.chooseFile() }
        Action { text: "Reset custom cover"; enabled: root.hasCustom; onTriggered: root.resetCover() }
        MenuItem {
            text: "Capture new frame"
            visible: root.live
            height: visible ? implicitHeight : 0
            onTriggered: root.capture()
        }
    }
}
