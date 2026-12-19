pragma ComponentBehavior: Bound
import QtQuick

Item {
    id: root
    property var libraryEntry
    property string artworkView
    readonly property bool wide: artworkView === "frame" || artworkView === "title"
    // Saved items can have both a cover and a capture, independently of playback artwork.
    property url source: {
        if (!libraryEntry || artworkView === "title") return ""
        const frame = libraryEntry.thumbnailKind === "frame"
        if (artworkView === "frame")
            return libraryEntry.frameUrl || (frame && libraryEntry.thumbnail) || ""
        return libraryEntry.coverUrl || (!frame && libraryEntry.thumbnail) || ""
    }
    property bool animateReveal: false
    property string fileName
    property string placeholderTitle
    property real shelfOffset: 0
    readonly property string mediaFormat: {
        const extension = fileName.match(/\.(mp4|mkv|webm|avi|mov|m4v|mp3|flac|m4a|ogg)$/i)
        return extension ? extension[1].toUpperCase() : ""
    }

    readonly property bool ready: artwork.status === Image.Ready
    readonly property bool missing: artwork.status === Image.Null || artwork.status === Image.Error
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
        gradient: Gradient {
            GradientStop { position: 0; color: Theme.dark ? Theme.raised : Theme.surface }
            GradientStop { position: 1; color: Theme.dark ? Theme.surface : Theme.raised }
        }
        border.color: Qt.alpha(Theme.ink, 0.11)
        visible: picture.opacity < 1

        // Keep the same line breaks as the title slides into the exposed
        // portion of an overlapping card.
        Column {
            id: placeholder
            visible: root.missing
            readonly property real side: Math.max(-1, Math.min(1, root.shelfOffset))
            readonly property real outer: Math.max(0, Math.min(1, Math.abs(root.shelfOffset) - 1))
            width: parent.width * 0.8
            anchors.verticalCenter: parent.verticalCenter
            x: (parent.width - width) / 2 + side * parent.width * (root.wide ? 0.33 + outer * 0.04 : 0.24)
            scale: 1 - Math.abs(side) * (root.wide ? 0.66 + outer * 0.06 : 0.45)
            spacing: Math.max(6, Math.round(root.height * 0.03))
            NavIcon {
                visible: !root.wide
                anchors.horizontalCenter: parent.horizontalCenter
                name: "film"
                width: Math.min(36, parent.width * 0.33)
                height: width
                color: Theme.secondary
            }
            Text {
                visible: !!text
                width: parent.width
                horizontalAlignment: Text.AlignHCenter
                textFormat: Text.PlainText
                text: root.placeholderTitle
                font.family: "Georgia"
                font.pixelSize: Math.max(18, Math.round(Math.min(root.height * 0.14, root.width * 0.092)))
                font.weight: Font.Bold
                color: Theme.ink
                wrapMode: Text.Wrap
                elide: Text.ElideRight
                maximumLineCount: root.artworkView === "frame" ? 3 : 4
            }
            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                visible: !!text && root.height > 80 && root.artworkView !== "title"
                opacity: 1 - Math.abs(placeholder.side)
                text: root.artworkView === "frame" ? "No frame yet" : root.mediaFormat
                font.family: Theme.fontFamily
                font.pixelSize: root.artworkView === "frame" ? 13 : 12
                font.letterSpacing: root.artworkView === "frame" ? 0 : 1.6
                font.weight: Font.DemiBold
                color: Theme.secondary
            }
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
        opacity: root.ready ? 1 : 0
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
