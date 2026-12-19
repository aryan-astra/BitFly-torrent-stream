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
    readonly property color streamColor: Theme.dark ? "#ffffff" : "#0758e8"
    readonly property color beamCenter: Theme.dark ? "#ffffff" : "#3891ff"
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
            readonly property color ink: Theme.dark ? Theme.ink : field.streamColor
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
                const digitAlpha = Theme.dark ? .41 : .73
                const strandAlpha = Theme.dark ? .06 : .25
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
                        c.globalAlpha = fade * edge * (digitAlpha + .15 * n) * (.61 + .39 * seed)
                        c.fillText(n < 0 ? "0" : "1", mid - x - 3, y + 3)
                    }
                    c.globalAlpha = (strandAlpha + .18 * seed) * edge
                    c.stroke()
                }
                // The glow and the brighter center follow the same level beam.
                const radius = Math.max(3, Math.min(5, height / 175))
                const glow = c.createLinearGradient(0, axis - 72, 0, axis + 72)
                for (const edge of [-1, 1]) {
                    for (const d of [0, 1, 2, 4, 7, 12, 20, 33, 48, 66]) {
                        const opacity = (.48 * Math.exp(-d * .42) + .21 * Math.exp(-d * .069))
                                      * (Theme.dark ? 1 : .72)
                        glow.addColorStop(.5 + edge * (radius + d) / 144, Qt.alpha(field.streamColor, opacity))
                    }
                    glow.addColorStop(.5 + edge * .5, "transparent")
                }
                c.globalAlpha = 1
                c.fillStyle = glow
                c.fillRect(mid, axis - 72, mid, 144)
                const core = c.createLinearGradient(0, axis - radius, 0, axis + radius)
                core.addColorStop(0, field.streamColor)
                core.addColorStop(.5, field.beamCenter)
                core.addColorStop(1, field.streamColor)
                c.fillStyle = core
                c.fillRect(mid, axis - radius, mid, 2 * radius)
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
            property color signalColor: field.streamColor
            property color coreColor: field.beamCenter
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
