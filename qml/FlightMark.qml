import QtQuick
import QtQuick.Shapes

Item {
    id: root
    implicitWidth: 42
    implicitHeight: 42
    Accessible.ignored: true

    // The desktop icon's 5 × 7 B, with its upper-right pixels folded into a wing.
    property real unfold: 1
    Rectangle {
        anchors.centerIn: parent
        width: 42
        height: 42
        scale: Math.min(root.width, root.height) / 42
        radius: 10 + 11 * (1 - root.unfold)
        color: Theme.ink
        antialiasing: true

        Shape {
            anchors.fill: parent
            preferredRendererType: Shape.CurveRenderer
            opacity: Math.min(1, root.unfold * 2)
            transform: Scale {
                origin.x: 11
                xScale: 0.4 + 0.6 * root.unfold
            }
            ShapePath {
                strokeWidth: -1
                fillColor: Theme.surface
                PathSvg { path: "M11 7 H27 V11 H19 V19 H27 V23 H31 V31 H27 V35 H11 Z M19 23 V31 H23 V23 Z" }
            }
        }
        Shape {
            width: 14
            height: 8
            x: 14 + 9 * root.unfold
            y: 17 - 6 * root.unfold
            scale: 1.5 - 0.5 * root.unfold
            rotation: -24 * (1 - root.unfold)
            preferredRendererType: Shape.CurveRenderer
            ShapePath {
                strokeWidth: -1
                fillColor: Qt.lighter(Theme.accent, 1.5)
                PathSvg { path: "M0 0 H14 L11 3 H5 L10 4 L6 8 H0 Z" }
            }
        }
    }
}
