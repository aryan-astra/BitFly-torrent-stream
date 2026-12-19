import QtQuick

FlightMark {
    id: root
    enabled: false

    unfold: 0
    Component.onCompleted: {
        if (Theme.reducedMotion) root.unfold = 1
        else reveal.start()
    }
    Connections {
        target: Theme
        function onReducedMotionChanged() {
            if (Theme.reducedMotion) reveal.complete()
        }
    }
    NumberAnimation {
        id: reveal
        target: root
        property: "unfold"
        from: 0
        to: 1
        duration: Theme.coverMotion
        easing.type: Easing.InOutQuad
    }
}
