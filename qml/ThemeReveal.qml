pragma ComponentBehavior: Bound
import QtQuick

Item {
    id: root
    required property Item target
    property bool muted: !Theme.soundEnabled
    property bool lightMode: !Theme.glass
    readonly property bool busy: sweep.running
    signal switchRequested()

    enabled: false
    Accessible.ignored: true
    visible: busy
    property point origin
    property int request: 0
    property real progress: 0
    property bool pending: false
    property bool surfaceReady: false
    // qmllint disable unqualified
    property var sound: typeof themeChime !== "undefined" ? themeChime : null
    // qmllint enable unqualified
    onMutedChanged: if (muted && sound) sound.stop()

    function reveal() {
        pending = false
        if (before.status !== Image.Ready) before.source = ""
        switchRequested()
    }

    function finish() {
        ++request
        sweep.stop()
        before.source = ""
        if (pending) reveal()
    }

    function start(button: Item) {
        if (busy) finish()
        if (!muted && sound) sound.play(!Theme.dark)
        if (Theme.reducedMotion || !target || !target.visible || !width || !height) {
            switchRequested()
            return
        }
        origin = button.mapToItem(root, button.width / 2, button.height / 2)
        const ticket = ++request
        progress = 0
        surfaceReady = false
        pending = true
        sweep.start()
        if (!target.grabToImage(result => {
            if (ticket !== root.request || !root.pending) return
            before.source = result.url
        }, Qt.size(surface.width, surface.height))) reveal()
    }

    onWidthChanged: if (busy) finish()
    onHeightChanged: if (busy) finish()
    Connections {
        target: Theme
        function onReducedMotionChanged() {
            if (Theme.reducedMotion && root.busy) root.finish()
        }
    }
    FrameAnimation {
        id: sweep
        onTriggered: {
            // Count capture time as part of the cue. A missing frame still gets the wave.
            if (root.pending && elapsedTime >= 0.24) root.reveal()
            root.progress = Math.min(1, elapsedTime / 1.83)
            if (root.progress >= 1) root.finish()
        }
    }
    Image {
        id: before
        cache: false
        anchors.fill: parent
        visible: !root.surfaceReady
        onStatusChanged: if (root.pending && status === Image.Ready) root.reveal()
    }

    // Bound the grab and the temporary canvas to about 9 MB each at high DPI.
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
        active: root.busy && !root.pending
        sourceComponent: Canvas {
            renderStrategy: Canvas.Immediate
            readonly property real time: root.progress
            onTimeChanged: requestPaint()
            onPainted: root.surfaceReady = true
            // Rasterize two 4 × 6 digits once. Each lit pixel has rose, gold and green stripes.
            Canvas {
                id: glyphs
                opacity: 0
                width: 64
                height: 40
                renderStrategy: Canvas.Immediate
                onPaint: {
                    const c = getContext("2d")
                    const digits = ["0110 1001 1001 1001 1001 0110",
                                    "0010 0110 0010 0010 0010 0111"]
                    const colors = ["#ff5260", "#ffdb74", "#7bed65"]
                    for (let i = 0; i < digits.length; ++i) {
                        const glyph = digits[i].split(" ").join("")
                        for (let j = 0; j < glyph.length; ++j) {
                            if (glyph[j] !== "1") continue
                            for (let k = 0; k < 3; ++k) {
                                c.fillStyle = colors[k]
                                c.fillRect(i * 32 + 4 + j % 4 * 6 + k * 2, 2 + Math.floor(j / 4) * 6, 2, 5)
                            }
                        }
                    }
                }
            }
            onPaint: {
                const c = getContext("2d")
                const px = root.origin.x * width / root.width
                const py = root.origin.y * height / root.height
                const far = Math.hypot(Math.max(px, width - px), Math.max(py, height - py))
                const span = Math.max(84, far * 0.135)
                const eased = time * time * (3 - 2 * time)
                const travel = time * 0.78 + eased * 0.22
                const radius = (far + span * 1.15) * travel - span * 0.15
                const outer = radius + span
                c.globalAlpha = 1
                if (before.status === Image.Ready) {
                    c.drawImage(before, 0, 0, before.sourceSize.width, before.sourceSize.height)
                    if (radius > 0) {
                        c.globalCompositeOperation = "qt-clear"
                        c.beginPath()
                        c.arc(px, py, radius, 0, Math.PI * 2)
                        c.fill()
                        c.globalCompositeOperation = "source-over"
                    }
                } else {
                    c.clearRect(0, 0, width, height)
                }

                const feather = Math.min(1, time * 14, (1 - time) * 18)
                const rim = c.createRadialGradient(px, py, 0, px, py, outer)
                const edge = Math.max(0, radius / outer)
                rim.addColorStop(Math.max(0, (radius - span) / outer), "rgba(26,25,18,0)")
                rim.addColorStop(Math.max(0, (radius - span * 0.5) / outer), "rgba(31,29,22,0.68)")
                rim.addColorStop(edge, "#23221a")
                rim.addColorStop((radius + span * 0.48) / outer, "rgba(37,35,26,0.8)")
                rim.addColorStop(1, "rgba(47,42,33,0)")
                c.globalAlpha = feather
                c.fillStyle = rim
                c.fillRect(0, 0, width, height)

                const step = Math.max(root.lightMode ? 34 : 30, Math.round(far / (root.lightMode ? 30 : 34)))
                // Canvas uses physical pixels for image extents, scene units for position.
                const dpi = Screen.devicePixelRatio
                for (let row = 0; row * step < height; ++row) {
                    const y = (row + 0.5) * step
                    const dy = py - y
                    if (Math.abs(dy) >= outer) continue
                    const reach = Math.sqrt(outer * outer - dy * dy)
                    const first = Math.max(0, Math.floor((px - reach) / step) - 1)
                    const last = Math.min(width, px + reach)
                    for (let col = first; col * step < last; ++col) {
                        const x = (col + (row % 2 ? 0.75 : 0.25)) * step
                        const dx = px - x
                        const distance = Math.sqrt(dx * dx + dy * dy)
                        const phase = (distance - radius) / span
                        if (Math.abs(phase) >= 1) continue
                        const offset = ((col * 23 + row * 11) % 7 - 3) * 0.055
                        const turn = Math.max(-1, Math.min(1, (phase + offset) * 2.35))
                        const face = Math.sin(turn * Math.PI * 0.5)
                        const bit = (row * 11 + col * 7 + row * row + col * col) % 13 < 6
                        const digit = (face < 0) !== bit ? 1 : 0
                        const w = Math.max(1.8, step * 0.73 * Math.abs(face))
                        const h = step * 0.9
                        c.globalAlpha = feather * Math.pow(1 - phase * phase, 1.45)
                        c.drawImage(glyphs, digit * 32 * dpi, 0, 32 * dpi, 40 * dpi,
                                    x - w / 2, y - h / 2, w * dpi, h * dpi)
                    }
                }
            }
        }
    }
}
