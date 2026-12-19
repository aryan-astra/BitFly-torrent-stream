pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: dock
    required property AmbientField sky
    property bool expanded: true
    property string error: ""
    signal submit(string value)
    signal browse()
    width: expanded ? Math.min(494, parent.width - 48) : 54
    height: 54
    Behavior on width {
        NumberAnimation { duration: Theme.reducedMotion ? 0 : 525; easing.type: Easing.InOutCubic }
    }
    function activate() {
        expanded = true
        if (input.visible) input.forceActiveFocus()
        else dock.forceActiveFocus()
        input.selectAll()
    }
    function collapse() {
        validate.stop()
        error = ""
        input.focus = false
        expanded = false
    }
    onVisibleChanged: if (!visible) validate.stop()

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
        collapse()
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
        frosting: dock.expanded ? 0.86 : 0.45
        pressure: input.activeFocus || dockHover.hovered ? 1 : 0
        fallback: Theme.surface
        HoverHandler { id: dockHover; blocking: false }
        Rectangle {
            anchors.fill: parent
            radius: height / 2
            color: "transparent"
            border.width: 1
            border.color: Theme.accent
            opacity: input.activeFocus ? 0.78 : 0
            Behavior on opacity { NumberAnimation { duration: Theme.fastMotion } }
        }
        // Keep clicks on the space around the controls away from the shelf beneath.
        MouseArea {
            anchors.fill: parent
            onClicked: dock.activate()
        }
        RowLayout {
            anchors.fill: parent
            anchors.margins: 7
            spacing: 4
            visible: dock.width > 284
            opacity: Math.max(0,Math.min(1,(dock.width - 284) / 194))
            enabled: dock.expanded
            NavIcon {
                name: "magnet"
                color: Theme.accent
                Layout.leftMargin: 11
                Layout.rightMargin: 6
                Layout.preferredHeight: 21
                Layout.preferredWidth: 21
            }
            TextField {
                id: input
                objectName: "magnetInput"
                Layout.fillWidth: true
                Layout.fillHeight: true
                font.pixelSize: 15
                color: Theme.ink
                placeholderText: "Paste a magnet link"
                placeholderTextColor: Theme.faint
                Accessible.name: "Magnet link or info hash"
                background: null
                property string previous: ""
                onVisibleChanged: if (visible && dock.expanded && dock.activeFocus) forceActiveFocus()
                onTextEdited: {
                    dock.error = ""
                    validate.stop()
                    // Submit a paste, never a link still being typed one character at a time.
                    if (text.length - previous.length > 1 ||
                        (text.length > 1 && !previous.includes(text) && !text.includes(previous)))
                        validate.restart()
                    previous = text
                }
                onTextChanged: if (!text.length) previous = ""
                onAccepted: dock.accept()
                Keys.onEscapePressed: dock.collapse()
            }
            IconButton {
                iconName: "folder"
                iconSize: 20
                hint: "Open a torrent file"
                objectName: "openTorrentFile"
                onClicked: { validate.stop(); dock.browse() }
            }
            IconButton { iconName: "close"; hint: "Collapse"; onClicked: dock.collapse() }
        }
        AbstractButton {
            id: expandButton
            anchors.fill: parent
            visible: dock.width < 300
            opacity: Math.max(0,Math.min(1,(300 - dock.width) / 230))
            enabled: !dock.expanded
            objectName: "expandMagnet"
            Accessible.name: "Add a magnet link or torrent file"
            hoverEnabled: true
            ToolTip.visible: hovered || visualFocus
            ToolTip.delay: 360
            ToolTip.text: "Add a stream  ·  Ctrl+L"
            background: Rectangle {
                color: "transparent"
                radius: height / 2
                border.color: Theme.accent
                border.width: expandButton.visualFocus ? 2 : 0
            }
            contentItem: Item {
                NavIcon { anchors.centerIn: parent; name: "add"; color: Theme.ink; width: 24; height: 24 }
            }
            onClicked: dock.activate()
        }
    }
}
