import QtQuick

// The original mark stays intact across themes. Only its visibility changes.
Image {
    id: root
    enabled: false
    Accessible.ignored: true
    source: "assets/bitfly-mark.png"
    sourceSize: Qt.size(2 * width, 2 * height)
    fillMode: Image.PreserveAspectFit
    smooth: true
    mipmap: true
    Component.onCompleted: if (!Theme.reducedMotion) reveal.start()
    Connections {
        target: Theme
        function onReducedMotionChanged() {
            if (Theme.reducedMotion) reveal.complete()
        }
    }
    NumberAnimation {
        id: reveal
        target: root
        property: "opacity"
        from: 0
        to: 1
        duration: Theme.coverMotion
        easing.type: Easing.OutCubic
    }
}
