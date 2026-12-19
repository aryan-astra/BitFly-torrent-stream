pragma ComponentBehavior: Bound
import QtQuick

Item {
    id: root
    required property Item target
    readonly property bool busy: sweep.running
    readonly property int durationMs: 1850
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

    // Budget about 9 MB per image. Round each cell to physical pixels so
    // fractional display scaling cannot leave seams between adjacent rows.
    Loader {
        id: surface
        readonly property real dpi: Screen.devicePixelRatio
        readonly property int cellWidth: Math.round(7 * dpi)
        readonly property int cellHeight: Math.round(9 * dpi)
        onDpiChanged: if (root.busy) root.finish()
        readonly property real ratio: Math.min(1, Math.sqrt(2250000 / (root.width * root.height)) / dpi)
        readonly property int columns: Math.floor(root.width * ratio / 7)
        readonly property int rows: Math.floor(root.height * ratio / 9)
        width: columns * cellWidth / dpi
        height: rows * cellHeight / dpi
        transform: Scale {
            xScale: surface.width ? root.width / surface.width : 1
            yScale: surface.height ? root.height / surface.height : 1
        }
        active: root.busy && !root.pending
        sourceComponent: Canvas {
            id: field
            renderStrategy: Canvas.Immediate
            smooth: false
            property var ranks
            readonly property int stripLength: 48
            readonly property int split: Math.round(root.origin.x * surface.columns / root.width)
            readonly property var edges: new Uint32Array(delays.length * surface.rows * 2)
            readonly property var delays: [0, 44, 67, 90, 113, root.flipMs]
            readonly property var paintedCounts: new Uint32Array(delays.length)
            readonly property real rate: Math.log(root.bitCount / 6) / root.durationMs

            // Counting sort into one-pixel rings. A rank belongs to exactly one
            // cell, including where the growing circle clips the window edges.
            function radialRanks() {
                const px = root.origin.x * surface.columns * 7 / root.width
                const py = root.origin.y * surface.rows * 9 / root.height
                const columns = surface.columns
                const n = root.bitCount
                const ring = new Uint32Array(n)
                const ends = new Uint32Array(Math.ceil(Math.hypot(columns * 7, surface.rows * 9)) + 1)
                const cells = new Uint32Array(n)
                for (let i = 0; i < n; ++i) {
                    const dx = (i % columns + 0.5) * 7 - px
                    const dy = (Math.floor(i / columns) + 0.5) * 9 - py
                    const radius = Math.floor(Math.sqrt(dx * dx + dy * dy))
                    ring[i] = radius
                    ++ends[radius]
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

            // Stamp horizontal runs from a reusable strip of five flip frames.
            Image {
                id: atlas
                visible: false
                onStatusChanged: if (status === Image.Ready) field.requestPaint()
            }
            Canvas {
                opacity: 0
                width: Math.ceil(field.stripLength * surface.cellWidth / surface.dpi) + 1
                height: Math.ceil(5 * surface.cellHeight / surface.dpi) + 1
                renderStrategy: Canvas.Immediate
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
                    const digits = ["01110 10001 10001 10001 10001 10001 01110",
                                    "00100 01100 00100 00100 00100 00100 11111"]
                    const colors = ["#ff5260", "#ffdb74", "#7bed65"]
                    c.fillStyle = "#23221a"
                    c.fillRect(0, 0, field.stripLength * 7, 5 * 9)
                    for (let i = 0; i < field.stripLength; ++i) {
                        const face = ((i * 34166849 + i * i * 22182) >>> 16) % 6
                        c.fillStyle = colors[face % 3]
                        for (let phase = 0; phase < 5; ++phase) {
                            const digit = digits[(face % 2) ^ (phase > 2 ? 1 : 0)]
                            for (let y = 0; y < 7; ++y) {
                                for (let x = 0; x < 5; ++x) {
                                    if (digit[y * 6 + x] !== "1") continue
                                    const offset = Math.round((x - 2) * Math.abs(phase - 2) / 2)
                                    c.fillRect(i * 7 + 3 + offset, phase * 9 + 1 + y, 1, 1)
                                }
                            }
                        }
                    }
                }
            }

            function drawRun(c, row, x, end, phase) {
                const w = surface.cellWidth
                const h = surface.cellHeight
                if (phase === 5) {
                    c.clearRect(x * w, row * h, (end - x) * w, h)
                    return
                }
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
                    if (before.status === Image.Ready)
                        c.drawImage(before, 0, 0, before.sourceSize.width, before.sourceSize.height)
                    root.started = sweep.elapsedTime
                    root.surfaceReady = true
                    if (root.sound) root.sound.playBits(Theme.dark, root.bitCount, root.durationMs)
                }

                // Inverse of ThemeChime's onset time for bit i. Retain the
                // canvas between frames and stamp only changed cells.
                const ms = (sweep.elapsedTime - root.started) * 1000
                const cells = ranks
                const front = edges
                const rows = surface.rows
                const middle = split
                const counts = paintedCounts
                const columns = surface.columns
                const dpi = surface.dpi
                c.save()
                c.scale(1 / dpi, 1 / dpi)
                for (let phase = 0; phase < delays.length; ++phase) {
                    const age = ms - delays[phase]
                    if (age < 0) break
                    const count = age >= root.durationMs ? cells.length : Math.floor(6 * Math.exp(rate * age))
                    const previous = counts[phase]
                    if (count === previous) continue
                    for (let row = 0; row < rows; ++row) {
                        const index = (phase * rows + row) * 2
                        const base = row * columns
                        const left = previous ? front[index] : middle
                        const right = previous ? front[index + 1] : middle
                        let x = left
                        while (x > 0 && cells[base + x - 1] < count) --x
                        if (x < left) drawRun(c, row, x, left, phase)
                        front[index] = x
                        x = right
                        while (x < columns && cells[base + x] < count) ++x
                        if (x > right) drawRun(c, row, right, x, phase)
                        front[index + 1] = x
                    }
                    counts[phase] = count
                }
                c.restore()
            }
        }
    }
}
