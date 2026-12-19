pragma ComponentBehavior: Bound
import QtQuick

// Paint each light once at a fixed resolution. Only transforms change on hover.
Rectangle {
    id: field
    required property bool lightMode
    required property point pointer
    required property bool tracking
    readonly property real dx: tracking ? (pointer.x - width / 2) : 0
    readonly property real dy: tracking ? (pointer.y - height / 2) : 0
    gradient: Gradient {
        GradientStop { position: 0; color: Theme.dark ? "#101824" : "#edf2f8" }
        GradientStop { position: 0.62; color: Theme.dark ? "#10151e" : "#f4f6f9" }
        GradientStop { position: 1; color: Theme.dark ? "#191920" : "#f7f3f1" }
    }

    component Light: Canvas {
        required property string tint
        width: 192
        height: 192
        smooth: true
        Accessible.ignored: true
        onPaint: {
            const ctx = getContext("2d")
            const glow = ctx.createRadialGradient(96, 96, 0, 96, 96, 96)
            glow.addColorStop(0, tint)
            glow.addColorStop(1, "transparent")
            ctx.fillStyle = glow
            ctx.fillRect(0, 0, 192, 192)
        }
    }

    Loader {
        anchors.fill: parent
        active: !field.lightMode
        sourceComponent: Item {
            id: layer
            property real driftX: field.dx * 0.15
            property real driftY: field.dy * 0.18
            Behavior on driftX { enabled: !Theme.reducedMotion; SmoothedAnimation { velocity: 260; duration: 340 } }
            Behavior on driftY { enabled: !Theme.reducedMotion; SmoothedAnimation { velocity: 260; duration: 340 } }
            Light {
                tint: "#9ac8f6"
                opacity: Theme.dark ? 0.12 : 0.37
                x: field.width * 0.14 - width / 2 + layer.driftX
                y: field.height * 0.27 - height / 2 + layer.driftY
                scale: Math.max(field.width, field.height) * 0.0064
            }
            Light {
                tint: "#f7b69f"
                opacity: Theme.dark ? 0.09 : 0.28
                x: field.width * 0.91 - width / 2 - layer.driftX
                y: field.height * 0.71 - height / 2 - layer.driftY
                scale: Math.max(field.width, field.height) * 0.0056
            }
            Light {
                tint: "#beb1f3"
                opacity: Theme.dark ? 0.09 : 0.22
                x: field.width * 0.35 - width / 2 - layer.driftX
                y: field.height * 1.06 - height / 2 + layer.driftY
                scale: Math.max(field.width, field.height) * 0.006
            }
        }
    }
    Light {
        objectName: "pointerGlow"
        tint: "#ffffff"
        x: field.pointer.x - width / 2
        y: field.pointer.y - height / 2
        scale: field.lightMode ? 1.7 : 3.6
        opacity: field.tracking ? (Theme.dark ? 0.07 : 0.66) : 0
        Behavior on opacity { NumberAnimation { duration: Theme.fastMotion } }
    }
}
