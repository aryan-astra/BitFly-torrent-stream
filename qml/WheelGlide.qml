pragma ComponentBehavior: Bound
import QtQuick

// Smooth discrete wheel steps only. Touch and precision trackpads keep native momentum.
WheelHandler {
    id: wheel
    required property Flickable view
    signal stepped(bool forward)
    target: null
    acceptedDevices: PointerDevice.Mouse
    enabled: !Theme.reducedMotion && view && view.visible && view.contentHeight > view.height
    property NumberAnimation travel: NumberAnimation {
        target: wheel.view
        property: "contentY"
        duration: 175
        easing.type: Easing.OutCubic
    }
    onEnabledChanged: if (!enabled && travel) travel.stop()
    onWheel: event => {
        if (event.pixelDelta.y !== 0 || event.angleDelta.y === 0 || view.dragging) {
            travel.stop()
            event.accepted = false
            return
        }
        const step = -event.angleDelta.y * 0.8
        const current = view.contentY
        const continued = travel.running && (travel.to - current) * step > 0
        const previous = continued ? travel.to : current
        const next = previous + step
        travel.stop()
        view.cancelFlick()
        const first = view.originY - view.topMargin
        const last = view.originY + view.contentHeight - view.height + view.bottomMargin
        travel.from = current
        travel.to = Math.max(first, Math.min(last, next))
        if (travel.to !== current) {
            if (travel.to !== previous) stepped(step > 0)
            travel.start()
        }
        event.accepted = true
    }
}
