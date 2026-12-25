pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls

AbstractButton {
    id: root
    objectName: "donateButton"
    implicitWidth: 130
    implicitHeight: 34
    padding: 0
    text: "Donate"
    hoverEnabled: true
    Accessible.description: "Optional support for BitFly. Opens Buy Me a Coffee in your browser."
    readonly property string supportUrl: "https://buymeacoffee.com/ryanlovescaffeine"
    onClicked: {
        if (!Qt.openUrlExternally(supportUrl))
            ToolTip.show("Couldn’t open the browser. Visit " + supportUrl, 6000)
    }
    ToolTip.visible: (hovered || visualFocus) && !down
    ToolTip.delay: 550
    ToolTip.text: Accessible.description

    scale: down && !Theme.reducedMotion ? 0.97 : 1
    Behavior on scale { NumberAnimation { duration: Theme.fastMotion } }

    background: Rectangle {
        radius: height / 2
        color: root.hovered || root.down ? Theme.accentHover : Theme.accent
        Rectangle {
            anchors.fill: parent
            anchors.margins: -4
            radius: height / 2
            visible: root.visualFocus
            border.color: Theme.accent
            border.width: 2
            color: "transparent"
        }
    }
    contentItem: Item {
        Canvas {
            id: sky
            anchors.fill: parent
            Accessible.ignored: true
            readonly property color ink: Theme.accentInk
            readonly property bool animate: visible && !Theme.reducedMotion && (root.hovered || root.visualFocus)
            property real phase
            NumberAnimation on phase {
                running: sky.animate
                from: 0
                to: 2 * Math.PI
                duration: 1470
            }
            onAnimateChanged: requestPaint()
            onPhaseChanged: requestPaint()
            onInkChanged: requestPaint()
            onPaint: {
                const c = getContext("2d")
                c.clearRect(0, 0, width, height)
                c.fillStyle = ink
                const angle = animate ? phase : 0
                const lift = (1 - Math.cos(angle)) / 2
                for (let i = 0; i < 34; ++i) {
                    const x = 9 + Math.round((width - 18) * ((0.618 * i) % 1))
                    const y = 4 + Math.round((height - 8) * ((0.415 * i) % 1))
                    if (x > 36 && x < width - 22 && y > 7 && y < height - 8)
                        continue
                    c.globalAlpha = 0.32 + 0.2 * Math.sin(i + angle)
                    c.fillRect(x, y, 1, 1)
                }
                for (let i = 0; i < 9; ++i) {
                    c.globalAlpha = i % 2 ? 0.55 : 0.3
                    c.fillRect(width - 18 + (i % 4) * 3,
                               height - 15 + Math.floor(i / 4) * 3 - Math.round(lift * 6), 2, 2)
                }

                // Leafset’s two-pixel planet, shaded with BitFly’s neutral palette.
                const planet = ["....333...", "..333321..", ".33332211.", ".332111111",
                                "3222112111", "32111111.1", ".111111.1.", "..11111..."]
                const cy = Math.round(height / 2 - 2 * lift)
                for (let row = 0; row < planet.length; ++row) {
                    for (let col = 0; col < planet[row].length; ++col) {
                        const pixel = planet[row][col]
                        if (pixel === ".") continue
                        c.globalAlpha = Number(pixel) / 3
                        c.fillRect(12 + col * 2, cy - 8 + row * 2, 2, 2)
                    }
                }
                for (let i = 0; i < 32; ++i) {
                    const a = i * Math.PI / 16 + angle
                    const x = (14 + lift * 6) * Math.cos(a)
                    const y = (4 + lift * 2) * Math.sin(a)
                    const size = y > 0 ? 2 : 1
                    c.globalAlpha = y > 0 ? 1 : 0.55
                    c.fillRect(21 + Math.round(x * 0.89 + y * 0.46),
                               cy + Math.round(y * 0.89 - x * 0.46), size, size)
                }
                c.globalAlpha = 1
            }
        }
        Text {
            anchors.fill: parent
            leftPadding: 36
            rightPadding: 12
            text: root.text
            color: Theme.accentInk
            font.family: Theme.fontFamily
            font.pixelSize: 14
            font.weight: Font.DemiBold
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
        }
    }
}
