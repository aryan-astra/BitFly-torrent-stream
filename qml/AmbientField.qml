pragma ComponentBehavior: Bound
import QtQuick

Item {
    id: field
    required property bool lightMode
    required property bool featured
    required property point pointer
    required property bool tracking
    required property real beamY
    readonly property var texture: sky.item
    readonly property bool animating: featured && visible && Window.active && !Theme.reducedMotion
    property real strength: featured ? 1 : 0
    property real influence: tracking ? 1 : 0
    property real horizontal: tracking ? Math.max(0, Math.min(1, pointer.x / Math.max(1, width))) : 0.5
    property real vertical: tracking ? Math.max(0, Math.min(1, pointer.y / Math.max(1, height))) : 0.5
    Behavior on horizontal { enabled: !Theme.reducedMotion; SmoothedAnimation { velocity: 3; duration: 190 } }
    Behavior on vertical { enabled: !Theme.reducedMotion; SmoothedAnimation { velocity: 3; duration: 190 } }
    Behavior on influence { NumberAnimation { duration: Theme.fastMotion } }
    Behavior on strength { NumberAnimation { duration: Theme.motion; easing.type: Easing.InOutCubic } }
    Accessible.ignored: true

    // Bake the CPU fallback once and only redraw it for a change of theme,
    // geometry or pointer position. There is no software idle animation loop.
    Loader {
        anchors.fill: parent
        opacity: field.strength
        active: field.strength > 0 && (field.lightMode || (!!sky.item && (sky.item as ShaderEffect).status === ShaderEffect.Error))
        sourceComponent: Canvas {
            id: stream
            readonly property color ink: Theme.ink
            readonly property real bend: (field.vertical - .5) * 30 * field.influence
            readonly property real axis: field.beamY
            onInkChanged: requestPaint()
            onAxisChanged: requestPaint()
            onWidthChanged: requestPaint()
            onHeightChanged: requestPaint()
            onBendChanged: if (!refresh.running) refresh.start()
            Timer {
                id: refresh
                interval: 45
                onTriggered: stream.requestPaint()
            }
            onPaint: {
                const c = getContext("2d")
                const mid = width / 2
                const rows = Math.min(30, Math.max(12, Math.floor(height / 36)))
                const step = Math.max(14, mid / 60)
                c.clearRect(0, 0, width, height)
                c.font = "10px Consolas"
                c.strokeStyle = ink
                c.fillStyle = ink
                c.lineWidth = .8
                for (let lane = -rows; lane <= rows; ++lane) {
                    const seed = Math.abs(Math.sin(lane * 23.7 + 1.4))
                    const edge = 1 - Math.pow(Math.abs(lane / (rows + 1)), 3)
                    c.beginPath()
                    c.moveTo(mid, axis + lane * 1.2)
                    for (let i = 0; i < 61; ++i) {
                        const x = (i + seed) * step
                        if (x >= mid) break
                        const s = x / mid
                        const t = Math.max(0, (s - .06) / 1.09)
                        const pitch = 1.2 + (.425 * height / rows - 1.2) * t * t * (3 - 2 * t)
                        const y = axis + lane * pitch + (.5 * height - axis) * s * s
                                  - height * .031 * Math.sin(6 * s) * s + s * bend
                        if (pitch < 9) c.lineTo(mid - x, y)
                        const fade = Math.min(1, (pitch - 8) / 4, (y - 60) / 55, (height - 25 - y) / 75)
                        if (fade <= 0) continue
                        const n = Math.sin(97 * i + 42 * lane)
                        c.globalAlpha = fade * edge * (.41 + .15 * n) * (.61 + .39 * seed)
                        c.fillText(n < 0 ? "0" : "1", mid - x - 3, y + 3)
                    }
                    c.globalAlpha = (.06 + .18 * seed) * edge
                    c.stroke()
                }
                // Subdivide the same three edges as the GPU ribbon. A small
                // number of fine strokes keeps the fold visible at low DPI.
                for (let face = 0; face < 3; ++face) {
                    for (let j = 0; j < 24; ++j) {
                        const v = j / 24
                        c.beginPath()
                        c.moveTo(mid, axis)
                        for (let i = 1; i <= 56; ++i) {
                            const s = i / 56
                            const a = .14 * Math.sin(5.25 * s - .42)
                            const b = .149 * Math.sin(5.25 * s + 2.2)
                            const d = .188 * Math.sin(4.7 * s + 3.44)
                            const start = face === 0 ? a : face === 1 ? b : d
                            const end = face === 0 ? b : face === 1 ? d : a
                            c.lineTo(mid * (1 + s), axis + s * (height * (start + (end - start) * v) + bend))
                        }
                        c.globalAlpha = (.055 + .31 * Math.exp(-v * 5)) * (1 - .19 * face)
                        c.stroke()
                    }
                }
            }
        }
    }
    Loader {
        id: sky
        anchors.fill: parent
        active: !field.lightMode
        sourceComponent: ShaderEffect {
            id: signalField
            property color baseColor: Theme.window
            property point extent: Qt.point(width, height)
            property point gaze: Qt.point(field.horizontal, field.vertical)
            property real emphasis: field.strength
            property real proximity: field.influence
            property real axisY: field.beamY
            property real clockTime: 0
            property real night: Theme.dark ? 1 : 0
            FrameAnimation {
                running: field.animating
                onTriggered: signalField.clockTime += Math.min(frameTime, .05)
            }
            layer.enabled: true
            layer.smooth: true
            layer.textureSize: Qt.size(Math.min(1600, Math.ceil(width)), Math.min(1000, Math.ceil(height)))
            fragmentShader: "qrc:/shaders/sky.frag.qsb"
            onStatusChanged: if (status === ShaderEffect.Error) console.warn(log)
        }
    }
}
