pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls

Item {
    id: dock
    required property AmbientField sky
    required property bool library
    readonly property string query: search.text.trim().toLowerCase()
    readonly property bool expanded: !library && (dockHover.hovered || input.activeFocus
                                    || file.activeFocus || input.length > 0 || error.length > 0)
    property real fraction: library ? 1 : 0
    // One animated footprint keeps the glass and its hit area together, even
    // when switching to Library halfway through a hover transition.
    readonly property int compactWidth: Math.ceil(prompt.advanceWidth) + 71
    property size footprint: library ? Qt.size(470, 52)
                           : expanded ? Qt.size(556, 58) : Qt.size(compactWidth, 44)
    readonly property real reveal: Math.max(0, Math.min(1, (footprint.width - compactWidth) / 160))
    property string error: ""
    signal submit(string value)
    signal browse()
    signal criteriaChanged()
    width: Math.min(footprint.width, parent.width - 58)
    height: footprint.height
    Behavior on footprint {
        enabled: !Theme.reducedMotion
        PropertyAnimation {
            readonly property bool switching: dock.library || dock.fraction > 0
            duration: switching ? Theme.coverMotion : Theme.motion
            easing.type: switching ? Easing.InOutCubic : Easing.OutCubic
        }
    }
    Behavior on fraction {
        enabled: !Theme.reducedMotion
        NumberAnimation { duration: Theme.coverMotion; easing.type: Easing.InOutCubic }
    }
    function activate() {
        input.forceActiveFocus(Qt.ShortcutFocusReason)
        input.selectAll()
    }
    function focusSearch() {
        search.forceActiveFocus()
        search.selectAll()
    }
    function resetSearch() {
        search.clear()
        focusSearch()
    }
    function cancel() {
        validate.stop()
        error = ""
        input.focus = false
        file.focus = false
    }
    onVisibleChanged: if (!visible) cancel()
    onLibraryChanged: {
        cancel()
        search.focus = false
    }

    function valid(value: string): bool {
        if (!value || value.length > 16384 || /[\r\n\t]/.test(value)) return false
        const hash = /^(?:[a-f0-9]{40}|[a-z2-7]{32})$/i
        if (hash.test(value)) return true
        if (!/^magnet:\?/i.test(value) || /%(?![0-9a-f]{2})/i.test(value)) return false
        for (const pair of value.slice(8).split("&")) {
            if (!/^xt=/i.test(pair)) continue
            try {
                const urn = decodeURIComponent(pair.slice(3))
                if (/^urn:btih:/i.test(urn) && hash.test(urn.slice(9))) return true
                if (/^urn:btmh:1220[a-f0-9]{64}$/i.test(urn)) return true
            } catch (_) { return false }
        }
        return false
    }
    function accept() {
        validate.stop()
        if (!expanded || !visible) return
        const value = input.text.trim()
        if (!valid(value)) {
            error = "Paste a complete magnet link or info hash."
            Theme.playSound("error")
            return
        }
        input.clear()
        cancel()
        Theme.playSound("confirm")
        submit(/^magnet:/i.test(value) ? value : "magnet:?xt=urn:btih:" + value)
    }

    Timer { id: validate; interval: 260; onTriggered: dock.accept() }
    TextMetrics {
        id: prompt
        font: input.font
        text: input.placeholderText
    }
    Rectangle {
        visible: dock.error.length > 0 && dock.expanded
        anchors.bottom: parent.top
        anchors.bottomMargin: 8
        anchors.horizontalCenter: parent.horizontalCenter
        width: hint.implicitWidth + 28
        height: 32
        radius: 16
        color: Theme.dangerWash
        Label {
            id: hint
            anchors.centerIn: parent
            text: dock.error
            color: Theme.danger
            font.pixelSize: 13
        }
    }
    GlassPill {
        anchors.fill: parent
        sky: dock.sky
        frosting: 0.75
        pressure: input.activeFocus || search.activeFocus || dockHover.hovered ? 1 : 0
        fallback: Theme.surface
        HoverHandler {
            id: dockHover
            blocking: false
            onHoveredChanged: {
                if (!hovered && input.focusReason === Qt.MouseFocusReason &&
                    !input.length && !input.inputMethodComposing && !dock.error)
                    input.focus = false
            }
        }
        Rectangle {
            anchors.fill: parent
            radius: height / 2
            color: "transparent"
            border.color: Theme.accent
            opacity: input.activeFocus || search.activeFocus ? 0.66 : 0
            Behavior on opacity { NumberAnimation { duration: Theme.fastMotion } }
        }
        Item {
            anchors.fill: parent
            opacity: Math.max(0, 1 - dock.fraction * 1.8)
            enabled: !dock.library
            visible: enabled || opacity > 0
            transform: Translate { y: -10 * dock.fraction }
            // The glyph and padding are part of the target on touch screens.
            Item {
                anchors.fill: parent
                TapHandler {
                    onTapped: point => input.forceActiveFocus(
                        point.device.type === PointerDevice.TouchScreen ? Qt.OtherFocusReason : Qt.MouseFocusReason)
                }
            }
            NavIcon {
                name: "magnet"
                color: Theme.accent
                anchors.left: parent.left
                anchors.leftMargin: 17 + 4 * dock.reveal
                anchors.verticalCenter: parent.verticalCenter
                width: 21
                height: width
            }
            TextField {
                id: input
                objectName: "magnetInput"
                anchors.fill: parent
                anchors.leftMargin: 39 + 13 * dock.reveal
                anchors.rightMargin: 12 + 53 * dock.reveal
                font.family: Theme.fontFamily
                font.pixelSize: 16
                color: Theme.ink
                placeholderText: "Paste a magnet link"
                placeholderTextColor: Theme.faint
                Accessible.name: "Magnet link or info hash"
                selectByMouse: true
                background: null
                TapHandler {
                    acceptedDevices: PointerDevice.TouchScreen
                    onTapped: input.forceActiveFocus()
                }
                property string previous: ""
                onTextEdited: {
                    dock.error = ""
                    validate.stop()
                    // Avoid submitting a partially typed magnet before its trackers are entered.
                    if (text.length - previous.length > 1 ||
                        (text.length > 1 && !previous.includes(text) && !text.includes(previous)))
                        validate.restart()
                    previous = text
                }
                onTextChanged: if (!text.length) previous = ""
                onAccepted: dock.accept()
                Keys.onEscapePressed: { clear(); dock.cancel() }
            }
            Rectangle {
                anchors.verticalCenter: parent.verticalCenter
                anchors.right: file.left
                anchors.rightMargin: 7
                width: 1
                height: 20
                color: Theme.line
                opacity: file.opacity
            }
            IconButton {
                id: file
                anchors.verticalCenter: parent.verticalCenter
                anchors.right: parent.right
                anchors.rightMargin: 12
                width: 36
                height: width
                iconName: "folder"
                iconSize: 21
                opacity: dock.reveal
                enabled: dock.expanded && dock.reveal > 0.5
                visible: enabled || opacity > 0
                hint: "Open a torrent file"
                objectName: "openTorrentFile"
                onClicked: { dock.cancel(); dock.browse() }
            }
        }
        Item {
            anchors.fill: parent
            enabled: dock.library
            opacity: Math.max(0, (dock.fraction - 0.42) / 0.58)
            visible: enabled || opacity > 0
            transform: Translate { y: 10 * (1 - dock.fraction) }
            NavIcon {
                anchors.left: parent.left
                anchors.leftMargin: 19
                anchors.verticalCenter: parent.verticalCenter
                width: 20
                height: width
                name: "search"
                color: Theme.accent
            }
            TextField {
                id: search
                objectName: "libraryQuery"
                anchors.fill: parent
                anchors.leftMargin: 48
                anchors.rightMargin: 68
                font.pixelSize: 16
                color: Theme.ink
                placeholderTextColor: Theme.faint
                placeholderText: "Find a title or file"
                Accessible.name: "Find saved streams by title or filename"
                selectByMouse: true
                background: null
                Keys.onEscapePressed: dock.resetSearch()
                onTextEdited: dock.criteriaChanged()
            }
            Label {
                anchors.right: parent.right
                anchors.rightMargin: 21
                anchors.verticalCenter: parent.verticalCenter
                visible: !search.activeFocus && !search.text.length
                text: "Ctrl+F"
                font.pixelSize: 13
                color: Theme.faint
            }
            IconButton {
                anchors.right: parent.right
                anchors.rightMargin: 11
                anchors.verticalCenter: parent.verticalCenter
                visible: search.text.length > 0
                iconName: "close"
                hint: "Clear search"
                onClicked: { dock.resetSearch(); dock.criteriaChanged() }
            }
        }
    }
}
