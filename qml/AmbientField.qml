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

    // The software path draws only a narrow strip, and never allocates an
    // item per digit. Inactive and reduced-motion windows keep a still frame.
    Loader {
        anchors.verticalCenter: parent.top
        anchors.verticalCenterOffset: field.beamY
        width: parent.width
        height: Math.min(524, parent.height * .68)
        opacity: field.strength
        active: field.strength > 0 && (field.lightMode || (!!sky.item && (sky.item as ShaderEffect).status === ShaderEffect.Error))
        sourceComponent: Canvas {
            id: stream
            readonly property bool night: Theme.dark
            readonly property real bend: (field.vertical - .5) * 50 * field.influence
            property real time: 0
            property double previousFrame: 0
            onNightChanged: requestPaint()
            onBendChanged: if (!field.animating) requestPaint()
            onWidthChanged: requestPaint()
            onHeightChanged: requestPaint()
            Timer {
                interval: 55
                running: field.animating
                repeat: true
                onRunningChanged: stream.previousFrame = Date.now()
                onTriggered: {
                    const now = Date.now()
                    stream.time += Math.max(0, Math.min(.11, (now - stream.previousFrame) / 1000))
                    stream.previousFrame = now
                    stream.requestPaint()
                }
            }
            onPaint: {
                const c = getContext("2d")
                const mid = width / 2
                const axis = height / 2
                const flow = time
                const scale = Math.min(1.25, field.height / 720)
                c.clearRect(0, 0, width, height)
                const spacing = Math.max(13, mid / 64)
                const wires = c.createLinearGradient(mid * .48, axis, mid, axis)
                wires.addColorStop(0, "transparent")
                wires.addColorStop(1, Theme.dotStart)
                c.strokeStyle = wires
                c.lineWidth = .8
                c.font = "10px Consolas"
                for (let lane = -7; lane <= 7; ++lane) {
                    const speed = 32 + (lane + 7) * 11 % 31
                    const phase = flow * speed
                    const spread = Math.abs(lane) / 8
                    // Let each thread take over from the digits as they converge.
                    c.globalAlpha = .66 - .38 * spread
                    c.beginPath()
                    for (let sample = 0; sample <= 16; ++sample) {
                        const side = .52 * sample / 16
                        const step = side / 1.1
                        const gap = (3.6 + 22 * step * step * (3 - 2 * step)) * scale
                        const shift = side * (23 * Math.sin(side * 5.7 + flow * .46) + stream.bend)
                        const y = axis + shift + lane * gap
                        if (!sample)
                            c.moveTo(mid, y)
                        else
                            c.lineTo(mid * (1 - side), y)
                    }
                    c.stroke()
                    for (let x = phase % spacing; x < mid - 26; x += spacing) {
                        const side = 1 - x / mid
                        const step = Math.min(1, side / 1.1)
                        const gap = (3.6 + 22 * step * step * (3 - 2 * step)) * scale
                        const shift = side * (23 * Math.sin(side * 5.7 + flow * .46) + stream.bend)
                        const y = axis + shift + lane * gap
                        if (gap <= 5 || y < 0 || y > height)
                            continue
                        const fade = Math.min(1, (gap - 5) / 4, y / 40, (height - y) / 40)
                        const index = Math.round((x - phase) / spacing)
                        const energy = .5 + .5 * Math.sin(index * .45 + lane * 1.6)
                        c.globalAlpha = (.45 + .49 * energy) * (1 - .86 * spread * spread) * fade
                        c.fillStyle = stream.night && energy > .54 ? "#fffdf3"
                            : lane % 2 === 0 ? Theme.dotStart : Theme.dotEnd
                        c.fillText(Math.sin(index * 92 + lane * 5) > 0 ? "1" : "0", x, y + 3)
                    }
                }
                c.beginPath()
                c.moveTo(mid, axis)
                c.bezierCurveTo(mid * 1.36, axis, mid * 1.74, axis + stream.bend + 23 * Math.sin(flow*.57),
                                width + 12, axis + stream.bend)
                const tint = c.createLinearGradient(mid, axis, width, axis)
                tint.addColorStop(0, Theme.dotStart)
                tint.addColorStop(1, Theme.dotEnd)
                c.strokeStyle = tint
                for (let thickness = 100; thickness >= 16; thickness -= 6) {
                    c.globalAlpha = .008 + .17 * Math.exp(-(thickness - 16) * .055)
                    c.lineWidth = thickness * scale
                    c.stroke()
                }
                c.globalAlpha = .98
                c.lineWidth = 12 * scale
                c.strokeStyle = "#fffefa"
                c.stroke()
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
            property color startColor: Theme.dotStart
            property color endColor: Theme.dotEnd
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
