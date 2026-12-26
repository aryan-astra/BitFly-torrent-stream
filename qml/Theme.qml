pragma Singleton
import QtQuick

QtObject {
    // A blank cue lets actions with validation play feedback only after it succeeds or fails.
    function playSound(cue: string) {
        // qmllint disable unqualified
        if (cue && typeof themeChime !== "undefined") themeChime.play(cue)
        // qmllint enable unqualified
    }

    function libraryStep(forward: bool) {
        // qmllint disable unqualified
        if (typeof themeChime !== "undefined") themeChime.step(forward)
        // qmllint enable unqualified
    }

    function humanSize(bytes, empty = "0 B") {
        if (!(bytes > 0)) return empty
        const units = ["B", "KiB", "MiB", "GiB", "TiB"]
        let value = bytes, unit = 0
        while (value >= 1024 && unit < units.length - 1) { value /= 1024; ++unit }
        return (unit === 0 ? Math.round(value) : value.toFixed(1)) + " " + units[unit]
    }

    property bool dark: false
    property bool glass: false
    // Use the same neutral ramp in the glass, native caption and opaque path.
    readonly property color window: dark ? "#101010" : "#fafafa"
    readonly property color rail: dark ? "#181818" : "#f5f5f5"
    readonly property color surface: dark ? "#1b1b1b" : "#ffffff"
    readonly property color raised: dark ? "#282828" : "#eeeeee"
    readonly property color raisedHover: dark ? "#393939" : "#e2e2e2"
    readonly property color ink: dark ? "#f7f7f7" : "#161616"
    readonly property color secondary: dark ? "#d2d2d2" : "#414141"
    readonly property color faint: dark ? "#b0b0b0" : "#5c5c5c"
    readonly property color line: dark ? "#3b3b3b" : "#dddddd"
    // Interactive outlines stay distinct even against a hovered control.
    readonly property color controlEdge: dark ? "#8d8d8d" : "#7c7c7c"
    readonly property color accent: dark ? "#ffffff" : "#080808"
    readonly property color accentHover: dark ? "#e2e2e2" : "#303030"
    readonly property color accentWash: dark ? "#313131" : "#e8e8e8"
    readonly property color accentInk: dark ? "#0a0a0a" : "#ffffff"
    readonly property color warning: ink
    readonly property color danger: accent
    readonly property color dangerWash: dark ? "#373737" : "#e5e5e5"
    readonly property color success: ink
    readonly property color panel: glass ? Qt.alpha(surface, dark ? 0.9 : 0.86) : surface
    readonly property color edge: line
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
