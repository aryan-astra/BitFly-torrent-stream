pragma ComponentBehavior: Bound
import QtQuick

Item {
    id: field
    required property bool lightMode
    property bool featured: false
    required property point pointer
    required property bool tracking
    readonly property var texture: sky.item
    readonly property point gaze: Qt.point(horizontal, vertical)
    property real strength: featured ? 1 : 0
    property real influence: tracking ? 1 : 0
    property real horizontal: tracking ? Math.max(0, Math.min(1, pointer.x / Math.max(1, width))) : 0.5
    property real vertical: tracking ? Math.max(0, Math.min(1, pointer.y / Math.max(1, height))) : 0.5
    Behavior on horizontal { enabled: !Theme.reducedMotion; SmoothedAnimation { velocity: 3.0; duration: 190 } }
    Behavior on vertical { enabled: !Theme.reducedMotion; SmoothedAnimation { velocity: 3.0; duration: 190 } }
    Behavior on influence { NumberAnimation { duration: Theme.fastMotion } }
    Behavior on strength { NumberAnimation { duration: Theme.motion; easing.type: Easing.InOutCubic } }
    Accessible.ignored: true

    // Only allocate the software surface on the fallback path. Moving the
    // pointer translates the cached texture without repainting its points.
    Loader {
        anchors.fill: parent
        active: field.lightMode || (!!sky.item && (sky.item as ShaderEffect).status === ShaderEffect.Error)
        sourceComponent: Canvas {
            id: dots
            readonly property bool night: Theme.dark
            onNightChanged: requestPaint()
            onWidthChanged: requestPaint()
            onHeightChanged: requestPaint()
            opacity: .23 + .77 * field.strength
            transform: Translate {
                x: (field.horizontal - .5) * -18
                y: (field.vertical - .5) * -22
            }
            onPaint: {
                const ctx = getContext("2d")
                ctx.clearRect(0, 0, width, height)
                const spacing = Math.max(10, width / 132)
                const colors = ctx.createLinearGradient(0, 0, width, 0)
                colors.addColorStop(0, Theme.dotStart)
                colors.addColorStop(1, Theme.dotEnd)
                ctx.fillStyle = colors
                for (let row = -13; row <= 13; ++row) {
                    const v = row / 14
                    const band = Math.pow(Math.cos(v * 1.57), 1.6)
                    for (let x = 0; x < width; x += spacing) {
                        const u = x / width
                        const y = .627 - .137 * Math.sin(7.2*u + 1.75) - .044 * Math.cos(12*u - 1.3)
                        const spread = .164 + .087 * Math.cos(10*u - .95)
                        const level = y + v * spread
                        const side = Math.min(1, Math.max(0, (Math.abs(u-.5) - .13) * 3.15))
                        const edge = Math.min(1, Math.min(x, width-x) / 30)
                        const visibility = Math.min(1, side + Math.max(0, Math.abs(level-.48)-.1)*3.4)
                        const radius = Math.min(spread * height / 34, .55 + 1.35 * band)
                        ctx.globalAlpha = band * visibility * (.42 + .39 * side) * edge
                        ctx.beginPath()
                        ctx.arc(x - spacing*(v*3.2 + 1.7*Math.sin(4.5*u+v*1.1)), level * height,
                                radius, 0, Math.PI * 2)
                        ctx.fill()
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
            property color baseColor: Theme.window
            property color startColor: Theme.dotStart
            property color endColor: Theme.dotEnd
            property real aspect: width / Math.max(1, height)
            property point gaze: field.gaze
            property real emphasis: field.strength
            property real proximity: field.influence
            property real rows: Math.min(84, height / 10)
            layer.enabled: true
            layer.smooth: true
            layer.textureSize: Qt.size(Math.min(1440, Math.ceil(width)), Math.min(900, Math.ceil(height)))
            fragmentShader: "qrc:/shaders/sky.frag.qsb"
            onStatusChanged: if (status === ShaderEffect.Error) console.warn(log)
        }
    }
}
