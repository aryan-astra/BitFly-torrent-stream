pragma ComponentBehavior: Bound
import QtQuick

Item {
    id: root
    required property Item target
    property Item logo
    readonly property bool busy: sweep.running
    readonly property int durationMs: 900
    property real progress: 0
    property bool toDark: false
    property bool returning: false
    property rect logoRect
    readonly property real inset: logoRect.width * 8 / 256
    readonly property real release: 1 - ramp(.66, 1)
    readonly property point origin: Qt.point(logoRect.x + logoRect.width / 2,
                                            logoRect.y + logoRect.height / 2)
    // qmllint disable unqualified
    property var sound: typeof themeChime !== "undefined" ? themeChime : null
    // qmllint enable unqualified
    signal switchRequested()

    enabled: false
    Accessible.ignored: true
    visible: busy
    clip: true

    function ramp(start: real, end: real): real {
        const t = Math.min(1, Math.max(0, (progress - start) / (end - start)))
        return t * t * (3 - 2 * t)
    }

    function applyTheme(dark: bool) {
        if (Theme.dark !== dark) switchRequested()
    }

    function finish() {
        sweep.stop()
        if (sound) sound.stop()
        applyTheme(returning ? !toDark : toDark)
    }

    function start(button: Item) {
        if (busy) {
            // Retrace the same frames. Even a reversal after the palette swap
            // passes through full coverage before changing the palette back.
            sweep.stop()
            returning = !returning
            if (sound) sound.stop()
        } else {
            toDark = !Theme.dark
            returning = false
            progress = 0
            if (Theme.reducedMotion || !target || !target.visible || width <= 0 || height <= 0) {
                if (sound) sound.play(toDark ? "dark" : "light")
                switchRequested()
                return
            }
            const anchor = logo && logo.visible ? logo : button
            logoRect = anchor.mapToItem(root, 0, 0, anchor.width, anchor.height)
            if (sound) sound.playReveal(toDark, durationMs)
        }
        sweep.from = progress
        sweep.to = returning ? 0 : 1
        sweep.duration = Math.round(durationMs * Math.abs(sweep.to - progress))
        sweep.start()
    }

    onWidthChanged: if (busy) finish()
    onHeightChanged: if (busy) finish()
    onLogoChanged: if (busy) finish()
    Connections {
        target: Theme
        function onReducedMotionChanged() {
            if (Theme.reducedMotion && root.busy) root.finish()
        }
    }
    NumberAnimation {
        id: sweep
        target: root
        property: "progress"
        onFinished: root.applyTheme(root.returning ? !root.toDark : root.toDark)
    }
    // Both covers are opaque from .62 through .66. The live UI stays in
    // place without capturing the window or allocating a full-size canvas.
    onProgressChanged: if (busy) applyTheme(progress >= .64 ? toDark : !toDark)

    Item {
        visible: root.toDark
        anchors.fill: parent

        // The original 256px artwork has 8px transparent margins and 48px
        // corner radii. Grow from its silhouette while the mark stays still.
        Rectangle {
            readonly property real spread: root.ramp(0, .62)
            x: (root.logoRect.x + root.inset) * (1 - spread)
            y: (root.logoRect.y + root.inset) * (1 - spread)
            width: (root.logoRect.width - 2 * root.inset) * (1 - spread) + root.width * spread
            height: (root.logoRect.height - 2 * root.inset) * (1 - spread) + root.height * spread
            radius: Math.min(width, height) * .2 * (1 - spread)
            color: Qt.tint("#1f2421", Qt.alpha("#101010", spread))
            opacity: root.release
        }
        Image {
            x: root.logoRect.x
            y: root.logoRect.y
            width: root.logoRect.width
            height: root.logoRect.height
            source: "assets/bitfly-mark.png"
            fillMode: Image.PreserveAspectFit
            mipmap: true
        }
    }

    Item {
        id: light
        visible: !root.toDark
        anchors.fill: parent
        readonly property real startX: root.logoRect.x + root.logoRect.width - root.inset
        readonly property real reach: (width - startX) * root.ramp(0, .29)
        readonly property real bloom: Math.pow(root.ramp(.12, .62), 2)

        // Match the live beam's axis and width. Extend from the header mark
        // on pages where the Home stream is hidden.
        Rectangle {
            x: light.startX
            y: root.origin.y - height / 2
            width: light.reach
            height: 2 * Math.max(3, Math.min(5, root.height / 175))
            color: "white"
            opacity: root.ramp(0, .16) * (1 - root.ramp(.24, .44))
        }

        // Paint one small, soft light texture. Only its transform and opacity
        // change as the beam spreads, including on high-DPI screens.
        Canvas {
            id: glow
            width: 256
            height: 256
            x: light.startX + light.reach * .5 - width / 2
            y: root.origin.y - height / 2
            visible: root.progress < .62
            opacity: root.ramp(0, .24)
            transform: Scale {
                origin.x: glow.width / 2
                origin.y: glow.height / 2
                xScale: (48 + 1.6 * light.reach + 3 * root.width * light.bloom) / glow.width
                yScale: (36 + 2.8 * root.height * light.bloom) / glow.height
            }
            onPaint: {
                const c = getContext("2d")
                const r = width / 2
                const halo = c.createRadialGradient(r, r, 0, r, r, r)
                for (let i = 0; i <= 16; ++i) {
                    const d = i / 16
                    const falloff = 1 - d * d * (3 - 2 * d)
                    halo.addColorStop(d, Qt.alpha("white", falloff * falloff))
                }
                c.clearRect(0, 0, width, height)
                c.fillStyle = halo
                c.fillRect(0, 0, width, height)
            }
        }
        Rectangle {
            anchors.fill: parent
            color: "white"
            opacity: root.ramp(.31, .62) * root.release
        }
    }
}
