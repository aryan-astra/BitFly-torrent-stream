pragma ComponentBehavior: Bound
import QtQuick

Item {
    id: field
    required property bool lightMode
    required property point pointer
    required property bool tracking
    readonly property var texture: sky.item
    readonly property point gaze: Qt.point(horizontal, vertical)
    property real horizontal: tracking ? Math.max(0, Math.min(1, pointer.x / Math.max(1, width))) : 0.5
    property real vertical: tracking ? Math.max(0, Math.min(1, pointer.y / Math.max(1, height))) : 0.5
    Behavior on horizontal { enabled: !Theme.reducedMotion; SmoothedAnimation { velocity: 1.15; duration: 420 } }
    Behavior on vertical { enabled: !Theme.reducedMotion; SmoothedAnimation { velocity: 1.15; duration: 420 } }
    Accessible.ignored: true

    // Software fallback, also visible while the shader initializes.
    Rectangle {
        anchors.fill: parent
        visible: !sky.item || (sky.item as ShaderEffect).status !== ShaderEffect.Compiled
        gradient: Gradient {
            GradientStop { position: 0; color: Theme.dark ? "#111d33" : "#bbd9f1" }
            GradientStop { position: 0.68; color: Theme.dark ? "#243850" : "#f6f7f8" }
            GradientStop { position: 1; color: Theme.dark ? "#151c2e" : "#e7e3e1" }
        }
        Rectangle {
            x: field.width * (0.76 + field.horizontal * .1) - width / 2
            y: field.height * (0.29 + field.vertical * .14) - height / 2
            width: Math.min(52,field.height * .078)
            height: width
            radius: width / 2
            color: Theme.dark ? "#ced9ed" : "#fff9e9"
            opacity: 0.81
        }
    }
    Loader {
        id: sky
        anchors.fill: parent
        active: !field.lightMode
        sourceComponent: ShaderEffect {
            property real night: Theme.dark ? 1 : 0
            property real aspect: width / Math.max(1,height)
            property point gaze: field.gaze
            // One bounded texture feeds every glass control, updated only on change.
            layer.enabled: true
            layer.smooth: true
            layer.textureSize: Qt.size(Math.min(1280, Math.ceil(width)), Math.min(800, Math.ceil(height)))
            fragmentShader: "qrc:/shaders/sky.frag.qsb"
            onStatusChanged: if (status === ShaderEffect.Error) console.warn(log)
        }
    }
}
