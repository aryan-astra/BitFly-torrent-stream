pragma Singleton
import QtQuick

QtObject {
    function humanSize(bytes, empty = "0 B") {
        if (!(bytes > 0)) return empty
        const units = ["B", "KiB", "MiB", "GiB", "TiB"]
        let value = bytes, unit = 0
        while (value >= 1024 && unit < units.length - 1) { value /= 1024; ++unit }
        return (unit === 0 ? Math.round(value) : value.toFixed(1)) + " " + units[unit]
    }

    property bool dark: false
    property bool glass: false
    property bool soundEnabled: true
    readonly property color window: dark ? "#141714" : "#f5f6f1"
    readonly property color rail: dark ? "#1c201c" : "#eef0e9"
    readonly property color surface: dark ? "#232723" : "#ffffff"
    readonly property color raised: dark ? "#333a33" : "#e9ede4"
    readonly property color raisedHover: dark ? "#434c41" : "#dce4d6"
    readonly property color ink: dark ? "#f0f3f0" : "#1f2421"
    readonly property color secondary: dark ? "#dbe0d7" : "#3f493e"
    readonly property color faint: dark ? "#bec6ba" : "#505b4e"
    readonly property color line: dark ? "#495145" : "#d6dccf"
    readonly property color accent: dark ? "#c1df99" : "#395c29"
    readonly property color accentHover: dark ? "#dbefbb" : "#26441c"
    readonly property color accentWash: dark ? "#34442c" : "#e3efd4"
    readonly property color accentInk: dark ? "#192511" : "#ffffff"
    readonly property color warning: dark ? "#ffdf96" : "#79510a"
    readonly property color danger: dark ? "#ffafa4" : "#a12b2a"
    readonly property color dangerWash: dark ? "#482823" : "#fbe9e5"
    readonly property color success: dark ? "#a9df98" : "#25612f"
    readonly property color dotStart: dark ? "#f0bc68" : "#ab6309"
    readonly property color dotEnd: dark ? "#bddd86" : "#4b762b"
    readonly property color panel: glass ? Qt.alpha(surface, dark ? 0.88 : 0.81) : surface
    readonly property color edge: glass && !dark ? "#dfffffff" : line
    readonly property int radius: 12
    readonly property int radiusSmall: 8
    readonly property int radiusLarge: 18
    readonly property string fontFamily: "Segoe UI"
    readonly property string displayFamily: fontFamily
    property bool reducedMotion: false
    readonly property int fastMotion: reducedMotion ? 0 : 185
    readonly property int motion: reducedMotion ? 0 : 355
    readonly property int coverMotion: reducedMotion ? 0 : 540
}
