pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Shapes

Item {
    id: root
    required property Item navigation
    signal chooseFolder()
    signal choosePlayer()

    readonly property Item panel: preferences.panelItem
    readonly property int catchTime: 260
    readonly property real fall: Math.min(1, elapsed / catchTime)
    readonly property real rebound: Math.max(0, elapsed - catchTime) / 1000
    readonly property real clearance: pagePosition.y - navPosition.y - navigation.height
    readonly property real drop: Math.min(124, Math.max(28, preferences.y + panel.y + clearance - 5))
    property real elapsed: entrance.duration

    // Match the velocity at the end of free fall to a damped spring's initial velocity.
    readonly property real offset: elapsed === entrance.duration ? 0
        : fall < 1 ? drop * (fall * fall - 1)
        : (2 * drop / (catchTime / 1000)) / 25 * Math.sin(25 * rebound) * Math.exp(-9 * rebound)
    readonly property real sway: elapsed === entrance.duration ? 0
        : fall < 1 ? -7 * (1 - fall)
        : 7 * Math.sin(16 * rebound) * Math.exp(-6 * rebound)
    readonly property real tilt: elapsed === entrance.duration ? 0
        : fall < 1 ? -1.45 + 1.1 * fall
        : -0.35 * Math.cos(22 * rebound) * Math.exp(-6 * rebound)

    NumberAnimation {
        id: entrance
        target: root
        property: "elapsed"
        from: 0
        to: duration
        duration: 1000
    }
    function enter() {
        if (visible && !Theme.reducedMotion)
            entrance.restart()
        else
            entrance.complete()
    }
    Component.onCompleted: enter()
    onVisibleChanged: enter()
    Connections {
        target: Theme
        function onReducedMotionChanged() {
            if (Theme.reducedMotion)
                entrance.complete()
        }
    }

    PreferencesPage {
        id: preferences
        anchors.fill: parent
        anchors.topMargin: 22
        opacity: Math.min(1, root.fall * 2.2)
        transform: [
            Rotation {
                origin.x: preferences.width / 2
                origin.y: root.panel.y
                angle: root.tilt
            },
            Translate { x: root.sway; y: root.offset }
        ]
        onChooseFolder: root.chooseFolder()
        onChoosePlayer: root.choosePlayer()
    }

    // The nav and the loader live in separate layouts. Track ancestor moves too,
    // including a notice being inserted above the stack without a window resize.
    function origin(item: Item): point {
        let x = 0, y = 0
        while (item) {
            x += item.x
            y += item.y
            item = item.parent
        }
        return Qt.point(x, y)
    }
    readonly property point navPosition: origin(navigation)
    readonly property point pagePosition: origin(root)

    Repeater {
        model: 2
        delegate: Item {
            id: cord
            required property int index
            readonly property int side: index === 0 ? -1 : 1
            readonly property string bits: index === 0 ? "01000010" : "01000110" // B, F
            readonly property real span: root.panel.width / 2 - 38
            readonly property real dx: root.panel.x + root.panel.width / 2 + side * span - x
            readonly property real dy: preferences.y + root.panel.y - y
            readonly property real angle: root.tilt * Math.PI / 180
            readonly property real endX: dx + root.sway + side * span * (Math.cos(angle) - 1)
            readonly property real endY: dy + root.offset + side * span * Math.sin(angle)
            readonly property real bow: Math.max(0, 5 - root.offset * 0.17)
            function curve(t: real): real {
                return (endX + side * bow * 4 * (1 - t)) * t
            }
            x: root.navPosition.x - root.pagePosition.x + (index === 0 ? 7 : root.navigation.width - 7)
            y: root.navPosition.y - root.pagePosition.y + root.navigation.height - 7
            Accessible.ignored: true

            Rectangle {
                x: -3; y: -3
                width: 6; height: 6
                radius: 3
                color: Theme.dotStart
            }
            Repeater {
                id: digits
                // Keep the same glyphs through a bounce. Feed them out only as
                // space opens between the navigation and the moving panel.
                model: Math.max(4, Math.round(Math.hypot(cord.dx, cord.dy) / 9) - 1)
                readonly property real step: Math.max(1 / (count + 1),
                    7 / Math.max(1, Math.hypot(cord.endX, cord.endY)))
                delegate: Text {
                    required property int index
                    readonly property real travel: Math.max(0, root.fall - (digits.count - index) * digits.step)
                    x: cord.curve(travel) - width / 2
                    y: cord.endY * travel - height / 2
                    text: cord.bits[index % cord.bits.length]
                    color: index % 3 === 0 ? Theme.dotStart : Theme.dotEnd
                    opacity: Math.min(1, travel / digits.step)
                    font.family: "Consolas"
                    font.bold: true
                    font.pixelSize: 10
                    Accessible.ignored: true
                }
            }
            Shape {
                x: cord.curve(root.fall) - 6
                y: cord.endY * root.fall - 5
                width: 12
                height: 14
                opacity: Math.max(0, root.fall * 5 - 4)
                preferredRendererType: Shape.CurveRenderer
                ShapePath {
                    strokeColor: Theme.dotEnd
                    strokeWidth: 2
                    capStyle: ShapePath.RoundCap
                    fillColor: "transparent"
                    PathSvg {
                        path: cord.index === 0 ? "M6 1 V8 C6 13 11 13 11 8" : "M6 1 V8 C6 13 1 13 1 8"
                    }
                }
            }
        }
    }
}
