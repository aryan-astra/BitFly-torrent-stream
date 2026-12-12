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

    readonly property color window: "#f1f5fa"
    readonly property color rail: "#f5f7fb"
    readonly property color surface: "#fcfdff"
    readonly property color raised: "#e9eff5"
    readonly property color raisedHover: "#dce7f2"
    readonly property color ink: "#182a3c"
    readonly property color secondary: "#33495e"
    readonly property color faint: "#4f6073"
    readonly property color line: "#d2dde6"
    readonly property color accent: "#ac4434"
    readonly property color accentHover: "#93392f"
    readonly property color accentWash: "#fbe7e0"
    readonly property color accentInk: "#ffffff"
    readonly property color warning: "#866023"
    readonly property color danger: "#b43f3b"
    readonly property color dangerWash: "#fbeceb"
    readonly property color success: "#32755d"
    readonly property color sky: "#dcecf4"
    readonly property color mint: "#e0eee4"
    readonly property int radius: 12
    readonly property int radiusSmall: 8
    readonly property int radiusLarge: 18
    readonly property string fontFamily: "Segoe UI"
    readonly property string displayFamily: "Georgia"
    property bool reducedMotion: false
    readonly property int fastMotion: reducedMotion ? 0 : 140
    readonly property int motion: reducedMotion ? 0 : 230
    readonly property int coverMotion: reducedMotion ? 0 : 420
}
