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
    readonly property color window: dark ? "#111722" : "#f4f6f9"
    readonly property color rail: dark ? "#19212e" : "#f1f3f7"
    readonly property color surface: dark ? "#202a38" : "#ffffff"
    readonly property color raised: dark ? "#303d4f" : "#edf1f6"
    readonly property color raisedHover: dark ? "#3c4a5e" : "#e1e8f0"
    readonly property color ink: dark ? "#f6f8fc" : "#182639"
    readonly property color secondary: dark ? "#c7d1de" : "#405268"
    readonly property color faint: dark ? "#a9b7c9" : "#58687d"
    readonly property color line: dark ? "#3d485b" : "#dbe2eb"
    readonly property color accent: dark ? "#ffa58d" : "#b34831"
    readonly property color accentHover: dark ? "#ffbba7" : "#993925"
    readonly property color accentWash: dark ? "#472f30" : "#fce9e3"
    readonly property color accentInk: dark ? "#361814" : "#ffffff"
    readonly property color warning: dark ? "#fde39d" : "#866023"
    readonly property color danger: dark ? "#ff9b93" : "#ad3838"
    readonly property color dangerWash: dark ? "#472b31" : "#fbeceb"
    readonly property color success: dark ? "#81e3b5" : "#257251"
    readonly property color sky: dark ? "#24364d" : "#dcecf4"
    readonly property color mint: dark ? "#203b35" : "#e0eee4"
    readonly property color panel: glass ? Qt.alpha(surface, dark ? 0.76 : 0.70) : surface
    readonly property color edge: glass && !dark ? "#dfffffff" : line
    readonly property int radius: 12
    readonly property int radiusSmall: 8
    readonly property int radiusLarge: 18
    readonly property string fontFamily: "Segoe UI"
    readonly property string displayFamily: "Segoe UI Semibold"
    property bool reducedMotion: false
    readonly property int fastMotion: reducedMotion ? 0 : 140
    readonly property int motion: reducedMotion ? 0 : 230
    readonly property int coverMotion: reducedMotion ? 0 : 420
}
