pragma ComponentBehavior: Bound
import QtQuick

// Two short ribbons, drawn once per size or palette. Pointer motion only moves the layers.
Item {
    id: root
    required property point offset
    readonly property real travel: Theme.reducedMotion || !Theme.glass ? 0 : 1
    readonly property real lift: offset.y * 0.09 * travel
    readonly property real slide: offset.x * 0.035 * travel
    Accessible.ignored: true

    component Ribbon: Canvas {
        id: trail
        required property bool outgoing
        property bool night: Theme.dark
        property real shift: root.slide
        property real dy: root.lift * (outgoing ? -1 : 1)
        Behavior on shift { enabled: !Theme.reducedMotion; SmoothedAnimation { duration: 270; velocity: 230 } }
        Behavior on dy { enabled: !Theme.reducedMotion; SmoothedAnimation { duration: 300; velocity: 280 } }
        onNightChanged: requestPaint()
        onWidthChanged: requestPaint()
        onHeightChanged: requestPaint()
        width: Math.round(root.width * 0.52)
        height: Math.min(root.height, 310)
        x: (outgoing ? root.width - width + 20 : -20) + shift
        y: (root.height - height) * 0.5 + dy
        smooth: true
        onPaint: {
            const ctx = getContext("2d")
            ctx.clearRect(0, 0, width, height)
            ctx.save()
            if (outgoing) {
                ctx.translate(width, height)
                ctx.rotate(Math.PI)
            }
            // Widen at the edges, then converge into a trail of individual pixels.
            const edgeFade = ctx.createLinearGradient(0, 0, width * 0.67, 0)
            edgeFade.addColorStop(0, "transparent")
            edgeFade.addColorStop(0.13, "transparent")
            edgeFade.addColorStop(0.48, night ? "#adceee" : "#536f94")
            edgeFade.addColorStop(1, night ? "#adceee" : "#536f94")
            const ink = night ? "#adceee" : "#536f94"
            const accent = night ? "#ffad8e" : "#dd6549"
            const intensity = night ? 0.85 : 1
            for (let j = -7; j <= 7; j++) {
                ctx.beginPath()
                ctx.lineWidth = j === 0 ? 1.55 : 1
                ctx.strokeStyle = j === 0 && outgoing ? accent : edgeFade
                ctx.globalAlpha = (j === 0 ? 0.34 : 0.165 - Math.abs(j) * 0.013) * intensity
                const end = 0.63 - Math.abs(j) * 0.045
                for (let i = 0; i <= 80; ++i) {
                    const t = i / 80 * end
                    const y = height * (0.49 + 0.195 * Math.sin(t * 5.8 - 1.1)
                              + j * 0.043 * Math.cos(t * 3.8) * (1 - t * 0.94))
                    if (i === 0 || (j === 0 && outgoing && t < 0.22)) ctx.moveTo(t * width, y)
                    else ctx.lineTo(t * width, y)
                }
                ctx.stroke()
            }
            for (let i = 0; i < 48; ++i) {
                const t = 0.32 + (i * 17 % 49) / 49 * 0.5
                const distance = Math.sin(i * 3.9) * (0.33 - t * 0.355)
                const y = height * (0.49 + 0.195 * Math.sin(t * 5.8 - 1.1) + distance)
                const edge = 2 + i % 5
                ctx.globalAlpha = (0.10 + ((i * 7) % 11) * 0.047) * intensity
                ctx.fillStyle = (i % 4 === 0 || (outgoing && i % 3 === 0)) ? accent : ink
                ctx.fillRect(Math.round(t * width), Math.round(y), edge, edge)
            }
            ctx.restore()
        }
    }
    Ribbon { outgoing: false }
    Ribbon { outgoing: true }
}
