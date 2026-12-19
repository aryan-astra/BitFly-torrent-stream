pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls

Item {
    id: dock
    required property AmbientField sky
    required property bool library
    readonly property string query: search.text.trim().toLowerCase()
    readonly property bool expanded: !library
    property real fraction: library ? 1 : 0
    property string error: ""
    signal submit(string value)
    signal browse()
    signal criteriaChanged()
    width: Math.min(556 - 86 * fraction, parent.width - 58)
    height: 58 - 6 * fraction
    Behavior on fraction {
        enabled: !Theme.reducedMotion
        NumberAnimation { duration: 540; easing.type: Easing.InOutCubic }
    }
    function activate() {
        input.forceActiveFocus()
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
            return
        }
        input.clear()
        cancel()
        submit(/^magnet:/i.test(value) ? value : "magnet:?xt=urn:btih:" + value)
    }

    Timer { id: validate; interval: 260; onTriggered: dock.accept() }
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
        HoverHandler { id: dockHover; blocking: false }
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
            NavIcon {
                name: "magnet"
                color: Theme.accent
                anchors.left: parent.left
                anchors.leftMargin: 21
                anchors.verticalCenter: parent.verticalCenter
                width: 21
                height: width
            }
            TextField {
                id: input
                objectName: "magnetInput"
                anchors.fill: parent
                anchors.leftMargin: 52
                anchors.rightMargin: 65
                font.pixelSize: 16
                color: Theme.ink
                placeholderText: "Paste a magnet link"
                placeholderTextColor: Theme.faint
                Accessible.name: "Magnet link or info hash"
                selectByMouse: true
                background: null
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
