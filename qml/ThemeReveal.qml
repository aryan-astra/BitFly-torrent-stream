pragma ComponentBehavior: Bound
import QtQuick

Item {
    id: root
    required property Item target
    property bool muted: !Theme.soundEnabled
    property bool lightMode: !Theme.glass
    readonly property bool busy: capture.running || sweep.running
    signal switchRequested()

    enabled: false
    Accessible.ignored: true
    visible: busy
    property point origin
    property int request: 0
    property real progress: 0
    property bool surfaceReady: false
    // qmllint disable unqualified
    property var sound: typeof themeChime !== "undefined" ? themeChime : null
    // qmllint enable unqualified
    onMutedChanged: if (muted && sound) sound.stop()

    function applyTheme() {
        if (!muted && sound) sound.play(!Theme.dark)
        switchRequested()
    }

    function finish(pending = capture.running) {
        ++request
        capture.stop()
        sweep.stop()
        before.source = ""
        after.source = ""
        if (pending) applyTheme()
    }

    function start(button: Item) {
        if (busy) finish()
        if (Theme.reducedMotion || !target || !target.visible || !width || !height) {
            applyTheme()
            return
        }
        origin = button.mapToItem(root, button.width / 2, button.height / 2)
        const ticket = ++request
        const renderSize = Qt.size(surface.width, surface.height)
        progress = 0
        surfaceReady = false
        capture.start()
        if (!target.grabToImage(result => {
            if (ticket !== root.request) return
            before.source = result.url
            if (before.status !== Image.Ready) {
                root.finish()
                return
            }
            sweep.start()
            capture.stop()
            root.applyTheme()
            if (!root.lightMode) {
                root.target.grabToImage(next => {
                    if (ticket === root.request) after.source = next.url
                }, renderSize)
            }
        }, renderSize)) finish()
    }

    onWidthChanged: if (busy) finish()
    onHeightChanged: if (busy) finish()
    Connections {
        target: Theme
        function onReducedMotionChanged() {
            if (Theme.reducedMotion && root.busy) root.finish()
        }
    }
    Timer {
        id: capture
        interval: 350
        onTriggered: root.finish(true)
    }
    NumberAnimation {
        id: sweep
        target: root
        property: "progress"
        from: 0
        to: 1
        duration: 1580
        onFinished: root.finish()
    }
    Image {
        id: before
        cache: false
        anchors.fill: parent
        visible: !root.surfaceReady
    }
    Image { id: after; visible: false; cache: false }

    // Bound both grabs and the temporary canvas to about 9 MB each at high DPI.
    Loader {
        id: surface
        readonly property real ratio: Math.min(1,
            Math.sqrt(2250000 / (root.width * root.height)) / Screen.devicePixelRatio)
        width: Math.round(root.width * ratio)
        height: Math.round(root.height * ratio)
        transform: Scale {
            xScale: surface.width ? root.width / surface.width : 1
            yScale: surface.height ? root.height / surface.height : 1
        }
        active: sweep.running
        sourceComponent: Canvas {
            renderStrategy: Canvas.Threaded
            readonly property real time: root.progress
            onTimeChanged: requestPaint()
            onPainted: root.surfaceReady = true
            onPaint: {
                if (before.status !== Image.Ready) return
                const c = getContext("2d")
                const px = root.origin.x * width / root.width
                const py = root.origin.y * height / root.height
                const far = Math.hypot(Math.max(px, width - px), Math.max(py, height - py))
                const size = Math.max(root.lightMode ? 34 : 22,
                    Math.ceil(far / (root.lightMode ? 38 : 58)))
                const band = Math.max(size * 3, far * 0.14)
                // Ease into and out of the wave without stalling at either corner.
                const eased = time * time * (3 - 2 * time)
                const front = (far + band) * (time * 0.72 + eased * 0.28)
                const sx = before.sourceSize.width / width, sy = before.sourceSize.height / height
                // A grabbed image keeps its device pixel ratio. Canvas takes the
                // image extents in pixels and the destination origin in scene units.
                if (!root.surfaceReady)
                    c.drawImage(before, 0, 0, before.sourceSize.width, before.sourceSize.height)
                for (let y = 0; y < height; y += size) {
                    const h = Math.min(size, height - y)
                    const dy = y + size / 2 - py
                    if (Math.abs(dy) >= front) continue
                    const reach = Math.sqrt(front * front - dy * dy)
                    const first = Math.max(0, Math.ceil((px - reach) / size - 0.5) * size)
                    const last = Math.min(width, Math.round((px + reach) / size) * size)
                    if (last <= first) continue
                    c.clearRect(first, y, last - first, h)
                    for (let x = first; x < last; x += size) {
                        const dx = x + size / 2 - px
                        const phase = (front - Math.sqrt(dx * dx + dy * dy)) / band
                        if (phase >= 1) continue
                        const angle = Math.PI * phase
                        const tilt = Math.sin(angle)
                        const w = Math.min(size, width - x)
                        const face = Math.max(1, Math.round(Math.abs(Math.cos(angle)) * w))
                        const left = x + Math.round((w - face) / 2)
                        const lift = h > 3 ? Math.round(tilt * tilt) : 0
                        if (phase < 0.5) {
                            c.fillStyle = Theme.dark ? "#d5e4ef" : "#283347"
                            c.globalAlpha = 1 - tilt
                            c.fillRect(x, y, w, h)
                        }
                        c.fillStyle = "#385368"
                        c.globalAlpha = tilt * 0.76
                        c.fillRect(x, y, w, h)
                        c.globalAlpha = 1
                        if (phase < 0.5 || after.status === Image.Ready) {
                            // Round endpoints so the final partial tile cannot sample
                            // past the image at fractional Windows display scales.
                            const u = Math.round(x * sx), v = Math.round(y * sy)
                            c.drawImage(phase < 0.5 ? before : after,
                                u, v, Math.round((x + w) * sx) - u, Math.round((y + h) * sy) - v,
                                left, y + lift, face * sx, (h - lift * 2) * sy)
                        }
                        c.fillStyle = "#e3faff"
                        c.globalAlpha = tilt * tilt * 0.8
                        c.fillRect(left + (phase < 0.5 ? face - 1 : 0), y + lift, 1.5, h - lift * 2)
                        c.globalAlpha = 1
                    }
                }
            }
        }
    }
}
