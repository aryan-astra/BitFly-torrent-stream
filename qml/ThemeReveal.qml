pragma ComponentBehavior: Bound
import QtQuick

Item {
    id: root
    required property Item target
    readonly property bool busy: sweep.running
    readonly property int durationMs: 1740
    readonly property int flipMs: 160
    readonly property int bitCount: surface.columns * surface.rows
    signal switchRequested()

    enabled: false
    Accessible.ignored: true
    visible: busy
    property point origin
    property int request: 0
    property real progress: 0
    property real started: 0
    property bool pending: false
    property bool surfaceReady: false
    // qmllint disable unqualified
    property var sound: typeof themeChime !== "undefined" ? themeChime : null
    // qmllint enable unqualified

    function reveal() {
        pending = false
        if (before.status !== Image.Ready) before.source = ""
        switchRequested()
    }

    function finish(interrupted = true) {
        ++request
        sweep.stop()
        if (interrupted && sound) sound.stop()
        before.source = ""
        if (pending) reveal()
    }

    function start(button: Item) {
        if (busy) finish()
        if (Theme.reducedMotion || !target || !target.visible || bitCount < 6) {
            if (sound) sound.playBits(!Theme.dark, 6, 120)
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
            if (root.pending && elapsedTime >= 0.24) root.reveal()
            if (!root.surfaceReady) {
                if (elapsedTime >= 1.5) root.finish()
                return
            }
            const ms = (elapsedTime - root.started) * 1000
            root.progress = Math.min(1, ms / root.durationMs)
            if (ms >= root.durationMs + root.flipMs) root.finish(false)
            else (surface.item as Canvas).requestPaint()
        }
    }
    Image {
        id: before
        cache: false
        anchors.fill: parent
        visible: !root.surfaceReady
        onStatusChanged: if (root.pending && status === Image.Ready) root.reveal()
    }

    // Keep the snapshot at native resolution up to about 9 MB per image.
    // Only the glyph atlas needs whole physical pixels per cell.
    Loader {
        id: surface
        readonly property real dpi: Screen.devicePixelRatio
        readonly property int cellWidth: Math.round(7 * dpi)
        readonly property int cellHeight: Math.round(9 * dpi)
        onDpiChanged: if (root.busy) root.finish()
        readonly property real ratio: Math.min(1, Math.sqrt(2250000 / (root.width * root.height)) / dpi)
        readonly property int columns: Math.floor(root.width * ratio / 7)
        readonly property int rows: Math.floor(root.height * ratio / 9)
        width: Math.round(root.width * ratio)
        height: Math.round(root.height * ratio)
        transform: Scale {
            xScale: surface.width ? root.width / surface.width : 1
            yScale: surface.height ? root.height / surface.height : 1
        }
        active: root.busy && !root.pending
        sourceComponent: Canvas {
            id: field
            renderStrategy: Canvas.Immediate
            antialiasing: true
            property var ranks
            readonly property int stripLength: 48
            readonly property int split: Math.round(root.origin.x * surface.columns / root.width)
            readonly property real px: root.origin.x * surface.columns * 7 / root.width
            readonly property real py: root.origin.y * surface.rows * 9 / root.height
            readonly property var ringStarts: new Uint32Array(
                Math.ceil(Math.hypot(surface.columns * 7, surface.rows * 9)) + 1)
            property int radius: 0
            readonly property var phases: [
                { age: 0, inset: 0, alpha: 0.58 },
                { age: 52, inset: 8, alpha: 0.35 },
                { age: 78, inset: 12, alpha: 0.25 },
                { age: 112, inset: 18, alpha: 0.10 },
                { age: root.flipMs, inset: 25, alpha: 0 }
            ]
            readonly property var edges: new Uint32Array(phases.length * surface.rows * 2)
            readonly property var paintedCounts: new Uint32Array(phases.length)
            readonly property real rate: Math.log(root.bitCount / 6) / root.durationMs

            // Counting sort into one-pixel rings. A rank belongs to exactly one
            // cell, including where the growing circle clips the window edges.
            function radialRanks() {
                const columns = surface.columns
                const n = root.bitCount
                const ring = new Uint32Array(n)
                const ends = ringStarts
                const cells = new Uint32Array(n)
                const cx = px
                const cy = py
                for (let i = 0; i < n; ++i) {
                    const dx = (i % columns + 0.5) * 7 - cx
                    const dy = (Math.floor(i / columns) + 0.5) * 9 - cy
                    const r = Math.floor(Math.sqrt(dx * dx + dy * dy))
                    ring[i] = r
                    ++ends[r]
                }
                for (let i = 1; i < ends.length; ++i) ends[i] += ends[i - 1]
                // Resolve ties from the edges inward so every row remains contiguous.
                const middle = split
                for (let i = 0; i < n; ++i) {
                    const x = i % columns
                    const cell = x < middle ? i : i - x + columns - 1 - (x - middle)
                    cells[cell] = --ends[ring[cell]]
                }
                return cells
            }

            // Reuse transparent strips so the new UI stays visible through the digits.
            Image {
                id: atlas
                visible: false
                onStatusChanged: if (status === Image.Ready) field.requestPaint()
            }
            Canvas {
                opacity: 0
                width: Math.ceil(field.stripLength * surface.cellWidth / surface.dpi) + 1
                height: Math.ceil((field.phases.length - 1) * surface.cellHeight / surface.dpi) + 1
                renderStrategy: Canvas.Immediate
                antialiasing: true
                property bool captured: false
                // Reading a Canvas during its paint callback can re-enter paint.
                function capture() { atlas.source = toDataURL() }
                onPainted: {
                    if (captured) return
                    captured = true
                    Qt.callLater(capture)
                }
                onPaint: {
                    const c = getContext("2d")
                    c.scale(surface.cellWidth / (7 * surface.dpi), surface.cellHeight / (9 * surface.dpi))
                    const frames = field.phases
                    c.strokeStyle = Theme.ink
                    c.lineWidth = 1
                    c.lineJoin = "round"
                    for (let i = 0; i < field.stripLength; ++i) {
                        const face = ((i * 34166849 + i * i * 22182) >>> 16) % 2
                        const x = i * 7 + 3.5
                        for (let phase = 0; phase < frames.length - 1; ++phase) {
                            const y = phase * 9 + 1.5
                            c.globalAlpha = frames[phase].alpha
                            c.beginPath()
                            if (phase === 1) {
                                c.moveTo(x, y)
                                c.lineTo(x, y + 6)
                            } else if (face ^ (phase > 1 ? 1 : 0)) {
                                c.moveTo(x - 1.6, y + 1.2)
                                c.lineTo(x, y)
                                c.lineTo(x, y + 6)
                                c.moveTo(x - 1.6, y + 6)
                                c.lineTo(x + 1.6, y + 6)
                            } else {
                                c.ellipse(x - 1.9, y, 3.8, 6)
                            }
                            c.stroke()
                        }
                    }
                }
            }

            // Inverse of ThemeChime's onset time for bit i.
            function bitCountAt(ms) {
                if (ms >= root.durationMs) return root.bitCount
                return Math.floor(6 * Math.exp(rate * ms))
            }

            function advance(ms) {
                const starts = ringStarts
                const head = bitCountAt(ms)
                let r = radius
                while (r < starts.length && starts[r] < head) ++r
                radius = r

                // Limit a flip by both time and distance so the trail stays
                // thin even when the last few frames span hundreds of pixels.
                const counts = paintedCounts
                let changed = counts[0] !== head
                counts[0] = head
                for (let i = 1; i < phases.length; ++i) {
                    const phase = phases[i]
                    if (ms < phase.age) break
                    const count = Math.max(bitCountAt(ms - phase.age), starts[Math.max(0, r - phase.inset)])
                    if (count === counts[i]) continue
                    counts[i] = count
                    changed = true
                }
                return changed
            }

            function drawRun(c, row, x, end, phase) {
                const w = surface.cellWidth
                const h = surface.cellHeight
                const offset = ((row * 823579 + row * row * 27503) >>> 13) % stripLength
                while (x < end) {
                    const first = (x + offset) % stripLength
                    const count = Math.min(end - x, stripLength - first)
                    c.drawImage(atlas, first * w, phase * h, count * w, h, x * w, row * h, count * w, h)
                    x += count
                }
            }

            onPaint: {
                if (atlas.status !== Image.Ready || !root.busy) return
                const c = getContext("2d")
                if (!ranks) {
                    ranks = radialRanks()
                    edges.fill(split)
                    if (before.status === Image.Ready)
                        c.drawImage(before, 0, 0, before.sourceSize.width, before.sourceSize.height)
                    root.started = sweep.elapsedTime
                    root.surfaceReady = true
                    if (root.sound) root.sound.playBits(Theme.dark, root.bitCount, root.durationMs)
                }

                if (!advance((sweep.elapsedTime - root.started) * 1000)) return
                const cells = ranks
                const front = edges
                const rows = surface.rows
                const counts = paintedCounts
                const columns = surface.columns
                // Erase the old snapshot on a smooth arc. Draw the bits behind
                // it so they only touch the exposed side of the live view.
                const r = radius + 6 // Include the corners of the outermost cells.
                c.save()
                c.scale(width / (columns * 7), height / (rows * 9))
                c.globalCompositeOperation = "qt-clear"
                c.beginPath()
                c.ellipse(px - r, py - r, 2 * r, 2 * r)
                c.fill()
                c.scale(7 / surface.cellWidth, 9 / surface.cellHeight)
                c.globalCompositeOperation = "destination-over"
                const stride = rows * 2
                for (let phase = 0; phase < counts.length; ++phase) {
                    const count = counts[phase]
                    for (let row = 0; row < rows; ++row) {
                        const index = (phase * rows + row) * 2
                        const base = row * columns
                        let left = front[index]
                        let right = front[index + 1]
                        while (left > 0 && cells[base + left - 1] < count) --left
                        while (right < columns && cells[base + right] < count) ++right
                        front[index] = left
                        front[index + 1] = right
                        if (phase === 0) continue
                        const outer = index - stride
                        if (front[outer] < left) drawRun(c, row, front[outer], left, phase - 1)
                        if (right < front[outer + 1]) drawRun(c, row, right, front[outer + 1], phase - 1)
                    }
                    if (!count) break
                }
                c.restore()
            }
        }
    }
}
