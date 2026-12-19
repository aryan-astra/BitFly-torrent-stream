import QtQuick

Item {
    id: root
    property url source
    property bool dimmed: false
    property bool animateReveal: false

    readonly property bool ready: artwork.status === Image.Ready
    readonly property real currentCornerRadius: Math.min(12, Theme.radius, width / 2, height / 2)
    readonly property real currentCoverWidth: width * picture.scale
    readonly property real imageRatio: artwork.implicitHeight > 0
        ? artwork.implicitWidth / artwork.implicitHeight : 1

    implicitWidth: 180
    implicitHeight: width * 1.5
    clip: true

    Rectangle {
        anchors.fill: parent
        radius: root.currentCornerRadius
        color: Theme.raised
        visible: picture.opacity < 1
        NavIcon {
            anchors.centerIn: parent
            name: "film"
            width: Math.min(38, parent.width * 0.3)
            height: width
            color: Theme.faint
            opacity: 0.6
            visible: !root.ready
        }
    }

    Image {
        id: artwork
        visible: false
        source: root.source
        asynchronous: true
        cache: true
        onStatusChanged: if (status === Image.Ready) picture.requestPaint()
    }

    // Clip to transparent corners on both the GPU and the software renderer.
    // Recycled shelf items must release the previous URL from the canvas cache.
    Canvas {
        id: picture
        anchors.fill: parent
        property url paintedSource
        property real reveal: root.ready ? 1 : 0
        visible: root.ready
        scale: root.animateReveal
            ? 1 - (1 - reveal) * Math.max(0, 1 - 72 / Math.max(1, width)) : 1
        opacity: root.ready ? (root.dimmed ? 0.9 : 1) : 0
        Behavior on reveal {
            enabled: root.animateReveal
            NumberAnimation { duration: Theme.coverMotion; easing.type: Easing.OutCubic }
        }
        Behavior on opacity { NumberAnimation { duration: Theme.fastMotion } }
        onImageLoaded: requestPaint()
        onWidthChanged: requestPaint()
        onHeightChanged: requestPaint()
        onPaint: {
            if (!root.ready || width <= 0 || height <= 0) return
            if (paintedSource !== root.source) {
                if (paintedSource.toString()) unloadImage(paintedSource)
                paintedSource = root.source
            }
            const ctx = getContext("2d")
            const r = root.currentCornerRadius
            const w = Math.max(width, height * root.imageRatio)
            const h = w / root.imageRatio
            ctx.clearRect(0, 0, width, height)
            ctx.save()
            ctx.beginPath()
            ctx.roundedRect(0, 0, width, height, r, r)
            ctx.clip()
            ctx.drawImage(artwork, (width - w) / 2, (height - h) / 2, w, h)
            ctx.restore()
        }
    }
}
