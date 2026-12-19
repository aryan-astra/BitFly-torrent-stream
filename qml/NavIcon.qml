import QtQuick
import QtQuick.Shapes

Item {
    id: root
    required property string name
    property color color: Theme.faint
    implicitWidth: 22
    implicitHeight: 22
    Accessible.ignored: true
    // Software-rendered Shape paths can escape an ancestor's scroll clip.
    layer.enabled: GraphicsInfo.api === GraphicsInfo.Software
    // On scaled displays Qt 6.8 shifts the software layer up by the difference
    // between its pixel and logical heights. Compensate in logical coordinates.
    layer.sourceRect: Qt.rect(0, height / Screen.devicePixelRatio - height, width, height)

    Shape {
        anchors.centerIn: parent
        width: 24
        height: 24
        scale: Math.min(root.width, root.height) / 24
        preferredRendererType: Shape.CurveRenderer
        ShapePath {
            readonly property bool solid: root.name === "play" || root.name === "pause" || root.name === "more"
            fillColor: solid ? root.color : "transparent"
            strokeColor: solid ? "transparent" : root.color
            strokeWidth: 1.9
            capStyle: ShapePath.RoundCap
            joinStyle: ShapePath.RoundJoin
            PathSvg {
                path: {
                    switch (root.name) {
                    case "home":
                        return "M3 10 Q3 9 4 8 L11 2.9 Q12 2.2 13 2.9 L20 8 Q21 9 21 10 V19 Q21 21 19 21 H15 V15 Q15 14 14 14 H10 Q9 14 9 15 V21 H5 Q3 21 3 19 Z"
                    case "grid":
                        return "M3 3 H9 V9 H3 Z M15 3 H21 V9 H15 Z M3 15 H9 V21 H3 Z M15 15 H21 V21 H15 Z"
                    case "cards":
                        return "M8 4 H16 V20 H8 Z M5 7 L2 8 L4 18 H5 M19 7 L22 8 L20 18 H19"
                    case "library":
                        return "M3 5 Q3 4 4 4 H7 V20 H4 Q3 20 3 19 Z M11 4 V20 M15 5 L18 4 L21 19 L18 20 Z"
                    case "queue":
                        return "M3 5 H20 M3 11 H12 M3 17 H10 M15 11 L21 15.5 L15 20 Z"
                    case "search":
                        return "M17 10 A7 7 0 1 1 3 10 A7 7 0 1 1 17 10 Z M15 15 L21 21"
                    case "settings":
                        return "M3 7 H6 M12 7 H21 M3 17 H12 M18 17 H21 "
                            + "M12 7 A3 3 0 1 1 6 7 A3 3 0 1 1 12 7 Z M18 17 A3 3 0 1 1 12 17 A3 3 0 1 1 18 17 Z"
                    case "folder":
                        return "M2 7 Q2 4 5 4 H9 L12 7 H19 Q22 7 22 10 V17 Q22 20 19 20 H5 Q2 20 2 17 Z M2 10 H22"
                    case "magnet":
                        return "M12 2 L15.5 5.5 L9 12 A2.12 2.12 0 0 0 12 15 L18.5 8.5 L22 12 L15.5 18.5 "
                            + "A7.07 7.07 0 0 1 5.5 8.5 Z M9.5 4.5 L13 8 M16 11 L19.5 14.5"
                    case "add":
                        return "M4 12 H20 M12 4 V20"
                    case "minus":
                        return "M4 12 H20"
                    case "close":
                        return "M6 6 L18 18 M18 6 L6 18"
                    case "sun":
                        return "M17 12 A5 5 0 1 1 7 12 A5 5 0 1 1 17 12 Z M12 2 V4 M12 20 V22 M2 12 H4 M20 12 H22 "
                            + "M5 5 L6.4 6.4 M17.6 17.6 L19 19 M5 19 L6.4 17.6 M17.6 6.4 L19 5"
                    case "moon":
                        return "M21 14 A9.2 9.2 0 1 1 10 3 A8 8 0 0 0 21 14 Z"
                    case "download":
                        return "M12 3 V15 M7 10 L12 15 L17 10 M3 15 V18 Q3 21 6 21 H18 Q21 21 21 18 V15"
                    case "play":
                        return "M6 5 Q6 2.2 8.5 3.6 L20 10.5 Q22.5 12 20 13.5 L8.5 20.4 Q6 21.8 6 19 Z"
                    case "pause":
                        return "M5 5 Q5 4 6 4 H9 Q10 4 10 5 V19 Q10 20 9 20 H6 Q5 20 5 19 Z "
                            + "M14 5 Q14 4 15 4 H18 Q19 4 19 5 V19 Q19 20 18 20 H15 Q14 20 14 19 Z"
                    case "more":
                        return "M7 12 A2 2 0 1 1 3 12 A2 2 0 1 1 7 12 Z M14 12 A2 2 0 1 1 10 12 A2 2 0 1 1 14 12 Z "
                            + "M21 12 A2 2 0 1 1 17 12 A2 2 0 1 1 21 12 Z"
                    case "up":
                        return "M5 15 L12 8 L19 15"
                    case "down":
                        return "M5 9 L12 16 L19 9"
                    case "filter":
                        return "M3 6 H21 M6 12 H18 M9 18 H15"
                    case "sort":
                        return "M7 20 V4 M3 8 L7 4 L11 8 M17 4 V20 M13 16 L17 20 L21 16"
                    case "trash":
                        return "M3 6 H21 M9 6 V3 H15 V6 M5 6 L6 19 Q6 21 8 21 H16 Q18 21 18 19 L19 6 M10 10 V17 M14 10 V17"
                    case "retry":
                        return "M3 4 V10 H9 M3 10 A9 9 0 1 1 4 16"
                    case "image":
                        return "M3 6 Q3 3 6 3 H18 Q21 3 21 6 V18 Q21 21 18 21 H6 Q3 21 3 18 Z "
                            + "M3 17 L8 12 L12 16 L16 12 L21 17 M16 8 A1.5 1.5 0 1 1 13 8 A1.5 1.5 0 1 1 16 8 Z"
                    case "film":
                        return "M2 6 Q2 4 4 4 H20 Q22 4 22 6 V18 Q22 20 20 20 H4 Q2 20 2 18 Z "
                            + "M7 4 V20 M17 4 V20 M2 9 H7 M2 15 H7 M17 9 H22 M17 15 H22"
                    case "playlist-plus":
                        return "M3 5 H18 M3 11 H11 M3 17 H9 M13 16 H21 M17 12 V20"
                    case "network":
                        return "M2 9 Q12 0 22 9 M5.5 12.5 Q12 6.5 18.5 12.5 M9 16 Q12 13 15 16 "
                            + "M12.5 19.5 A.5 .5 0 1 1 11.5 19.5 A.5 .5 0 1 1 12.5 19.5 Z"
                    case "activity":
                        return "M2 12 H6 L10 3 L14 21 L18 12 H22"
                    case "check":
                        return "M4 12 L9.5 17.5 L20 6.5"
                    case "back":
                        return "M19 12 H4 M11 5 L4 12 L11 19"
                    case "arrow":
                        return "M4 12 H20 M13 5 L20 12 L13 19"
                    case "arrow-up":
                        return "M12 20 V4 M5 11 L12 4 L19 11"
                    case "arrow-down":
                        return "M12 4 V20 M5 13 L12 20 L19 13"
                    case "external":
                        return "M10 5 H6 Q3 5 3 8 V18 Q3 21 6 21 H16 Q19 21 19 18 V14 M13 3 H21 V11 M10 14 L21 3"
                    }
                    return ""
                }
            }
        }
    }
}
