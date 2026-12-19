pragma ComponentBehavior: Bound
import QtQuick

Item {
    id: pill
    required property AmbientField sky
    property real frosting: 0.48
    property real pressure: 0
    property color fallback: Theme.surface
    // Observe ancestor movement as well as resizing of the pill itself.
    readonly property point center: {
        let item = pill
        let px = width / 2
        let py = height / 2
        while (item && item !== sky.parent) {
            px += item.x
            py += item.y
            item = item.parent
        }
        return Qt.point(px - sky.x, py - sky.y)
    }
    Behavior on pressure { enabled: !Theme.reducedMotion; NumberAnimation { duration: 250; easing.type: Easing.OutCubic } }
    Rectangle {
        anchors.fill: parent
        radius: height / 2
        color: Qt.alpha(pill.fallback, 0.84)
        border.color: Theme.line
        visible: !material.item || (material.item as ShaderEffect).status !== ShaderEffect.Compiled
    }
    Loader {
        id: material
        anchors.fill: parent
        anchors.margins: -12
        active: Theme.glass && !!pill.sky.texture
        sourceComponent: ShaderEffect {
            property var backdrop: pill.sky.texture
            property real night: Theme.dark ? 1 : 0
            property color glassColor: Theme.dark ? Theme.raised : Theme.surface
            property color rimColor: Theme.dark ? Theme.faint : Theme.secondary
            property real pressure: pill.pressure
            property real frosting: pill.frosting
            property point extent: Qt.point(pill.width, pill.height)
            property vector4d region: Qt.vector4d((pill.center.x-pill.width/2) / Math.max(1,pill.sky.width),
                                                 (pill.center.y-pill.height/2) / Math.max(1,pill.sky.height),
                                                 pill.width / Math.max(1,pill.sky.width),
                                                 pill.height / Math.max(1,pill.sky.height))
            fragmentShader: "qrc:/shaders/glass.frag.qsb"
            onStatusChanged: if (status === ShaderEffect.Error) console.warn(log)
        }
    }
}
