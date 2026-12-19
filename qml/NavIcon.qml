import QtQuick
import QtQuick.Shapes

Item {
    id: root
    required property string name
    property color color: Theme.faint
    implicitWidth: 22
    implicitHeight: 22
    Accessible.ignored: true

    Shape {
        anchors.centerIn: parent
        width: 24
        height: 24
        scale: Math.min(root.width, root.height) / 24
        preferredRendererType: Shape.CurveRenderer
        ShapePath {
            fillColor: "transparent"
            strokeColor: root.color
            strokeWidth: 2
            capStyle: ShapePath.RoundCap
            joinStyle: ShapePath.RoundJoin
            PathSvg {
                path: {
                    switch (root.name) {
                    case "library":
                        return "M3 5 Q3 4 4 4 H7 V20 H4 Q3 20 3 19 Z M11 4 V20 M15 5 L18 4 L21 19 L18 20 Z"
                    case "queue":
                        return "M3 5 H20 M3 11 H12 M3 17 H10 M15 11 L21 15.5 L15 20 Z"
                    case "search":
                        return "M17 10 A7 7 0 1 1 3 10 A7 7 0 1 1 17 10 Z M15 15 L21 21"
                    case "settings":
                        return "M3 7 H6 M12 7 H21 M3 17 H12 M18 17 H21 "
                            + "M12 7 A3 3 0 1 1 6 7 A3 3 0 1 1 12 7 Z M18 17 A3 3 0 1 1 12 17 A3 3 0 1 1 18 17 Z"
                    }
                    return ""
                }
            }
        }
    }
}
