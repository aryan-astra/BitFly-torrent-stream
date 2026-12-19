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
    readonly property color window: dark ? "#10131c" : "#f3f5fc"
    readonly property color rail: dark ? "#181e2b" : "#eceff7"
    readonly property color surface: dark ? "#202634" : "#ffffff"
    readonly property color raised: dark ? "#30394b" : "#e8ecf5"
    readonly property color raisedHover: dark ? "#404b63" : "#dbe2f1"
    readonly property color ink: dark ? "#fafbff" : "#161c31"
    readonly property color secondary: dark ? "#e2e7f5" : "#364260"
    readonly property color faint: dark ? "#c0cade" : "#465573"
    readonly property color line: dark ? "#404b62" : "#d5dcea"
    readonly property color accent: dark ? "#acc0ff" : "#3a4dbd"
    readonly property color accentHover: dark ? "#c9d6ff" : "#283eab"
    readonly property color accentWash: dark ? "#2d395b" : "#e6ebff"
    readonly property color accentInk: dark ? "#0f1a3c" : "#ffffff"
    readonly property color warning: dark ? "#fde39d" : "#866023"
    readonly property color danger: dark ? "#ff9b93" : "#ad3838"
    readonly property color dangerWash: dark ? "#472b31" : "#fbeceb"
    readonly property color success: dark ? "#81e3b5" : "#257251"
    readonly property color sky: dark ? "#24364d" : "#dcecf4"
    readonly property color mint: dark ? "#203b35" : "#e0eee4"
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
