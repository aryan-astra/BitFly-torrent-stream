pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Control {
    id: root
    required property var entries
    property int currentIndex: 0
    readonly property int count: entries ? entries.length : 0
    readonly property var currentEntry: count ? entries[currentIndex] || ({}) : ({})
    readonly property string itemId: String(currentEntry.id || "")
    readonly property bool available: currentEntry.available === true
    signal playRequested(string id)
    signal removeRequested(string id)
    signal revealRequested(string id)
    signal artworkRequested(string id)
    signal artworkModeRequested(string id, string mode)
    signal resetCoverRequested(string id)

    implicitHeight: 450
    focus: true
    activeFocusOnTab: count > 0
    Accessible.role: Accessible.Grouping
    Accessible.name: count ? titleOf(currentEntry) + ", " + counter.text : "Saved streams"
    readonly property bool compact: height < 350
    readonly property real posterWidth: Math.max(1, Math.round(Math.min(deck.height * 0.76, width * 0.31)))
    readonly property real stride: Math.min(width * 0.178, posterWidth * 0.62)
    property real position: 0
    property int destination: 0

    function titleOf(entry) {
        return String(entry.name || entry.fileName || "Untitled torrent")
    }
    function wrapped(index) {
        return count ? ((index % count) + count) % count : 0
    }
    function ordinalFor(slot) {
        const slots = Math.min(count, 7)
        return slots < 3 ? slot : slot + slots * Math.round((position - slot) / slots)
    }
    function moveTo(index, fromInput = false) {
        const changed = wrapped(index) !== currentIndex
        const forward = index > destination
        slide.stop()
        details.close()
        destination = count < 3 ? wrapped(index) : index
        currentIndex = wrapped(destination)
        // Ignore model refreshes, cancelled drags and programmatic selection.
        // qmllint disable unqualified
        if (fromInput && changed && Theme.soundEnabled && typeof themeChime !== "undefined")
            themeChime.step(forward)
        // qmllint enable unqualified
        if (Theme.reducedMotion || Math.abs(position - destination) > 3) {
            position = destination
        } else {
            slide.to = destination
            slide.start()
        }
    }
    function previous() { if (count > 1) moveTo(destination - 1, true) }
    function next() { if (count > 1) moveTo(destination + 1, true) }

    onCurrentIndexChanged: {
        if (count && currentIndex !== wrapped(destination))
            moveTo(currentIndex)
    }
    onCountChanged: {
        slide.stop()
        details.close()
        destination = Math.max(0, Math.min(currentIndex, count - 1))
        currentIndex = destination
        position = destination
    }
    Keys.onLeftPressed: previous()
    Keys.onRightPressed: next()
    Keys.onReturnPressed: if (itemId) playRequested(itemId)
    Keys.onEnterPressed: if (itemId) playRequested(itemId)

    NumberAnimation {
        id: slide
        target: root
        property: "position"
        duration: 460
        easing.type: Easing.OutCubic
    }

    Label {
        id: counter
        anchors.horizontalCenter: parent.horizontalCenter
        visible: root.count > 0
        text: (root.currentIndex + 1) + " of " + root.count
        font.family: Theme.fontFamily
        font.pixelSize: 13
        font.weight: Font.DemiBold
        color: Theme.dark ? Theme.ink : Theme.secondary
    }

    Item {
        id: deck
        anchors.top: counter.bottom
        anchors.topMargin: root.compact ? 6 : 11
        anchors.bottom: metadata.top
        anchors.bottomMargin: root.compact ? 6 : 13
        width: parent.width

        Repeater {
            id: cards
            model: Math.min(root.count, 7)
            delegate: Item {
                id: card
                required property int index
                // A slot changes its source only after it has left the fan.
                readonly property int ordinal: root.ordinalFor(index)
                readonly property var entry: root.count ? root.entries[root.wrapped(ordinal)] || ({}) : ({})
                readonly property real offset: ordinal - root.position
                readonly property real depth: Math.abs(offset)
                readonly property real side: Math.sign(offset)
                readonly property real fadeEdge: cards.count < 3 ? 2 : Math.min(2.65, cards.count / 2)
                readonly property real emphasis: Math.max(0, 1 - depth * 1.75)
                // Separate the two front faces before they trade stacking order.
                readonly property real shift: depth < 1 ? 1 - Math.pow(1 - depth, 2.35)
                                                         : 1 + (depth - 1) * 0.82

                objectName: "libraryCard_" + (entry.id || "")
                width: root.posterWidth
                height: deck.height
                x: (deck.width - width) / 2 + side * root.stride * shift
                y: depth * height * 0.019
                z: 4 - depth
                opacity: Math.min(1, Math.max(0, (fadeEdge - depth) * 2.5))
                visible: opacity > 0
                scale: 1 - depth * 0.092
                transform: Rotation {
                    origin.x: card.width / 2
                    origin.y: card.height / 2
                    axis { x: 0; y: 1; z: 0 }
                    angle: -card.side * Math.min(26, card.depth * 17)
                }

                // Blur a small static silhouette once. The shadow follows the
                // same transforms as the cover, even on the software backend.
                Canvas {
                    anchors.centerIn: parent
                    width: 80
                    height: 100
                    scale: card.width / 62
                    smooth: true
                    opacity: Theme.dark ? 0.6 : 0.26
                    onPaint: {
                        const ctx = getContext("2d")
                        ctx.shadowBlur = 5
                        ctx.shadowOffsetY = 2
                        ctx.shadowColor = "#131610"
                        ctx.fillStyle = "#131610"
                        ctx.beginPath()
                        ctx.roundedRect(9, 9, 62, 82, 4, 4)
                        ctx.fill()
                    }
                }

                MediaCover {
                    id: cover
                    objectName: "cover_" + (card.entry.id || "")
                    anchors.fill: parent
                    source: String(card.entry.thumbnail || "")
                    placeholderTitle: root.titleOf(card.entry)
                    shelfOffset: card.offset
                }
                Rectangle {
                    anchors.fill: parent
                    radius: cover.currentCornerRadius
                    color: Qt.rgba(0.04, 0.05, 0.03, Math.min(0.22, card.depth * 0.095))
                    border.color: root.visualFocus && card.emphasis > 0.95 ? Theme.accent : "#20ffffff"
                    border.width: root.visualFocus && card.emphasis > 0.95 ? 2 : 1
                }
                Rectangle {
                    anchors.fill: parent
                    radius: cover.currentCornerRadius
                    opacity: cover.ready && card.entry.thumbnailKind !== "poster" ? card.emphasis : 0
                    gradient: Gradient {
                        GradientStop { position: 0.46; color: "#0010130d" }
                        GradientStop { position: 0.75; color: "#bd10130d" }
                        GradientStop { position: 1; color: "#eb10130d" }
                    }
                    Label {
                        anchors.horizontalCenter: parent.horizontalCenter
                        anchors.bottom: parent.bottom
                        anchors.bottomMargin: Math.round(card.height * 0.075)
                        width: parent.width - 22
                        textFormat: Text.PlainText
                        text: root.titleOf(card.entry)
                        font.family: "Georgia"
                        font.weight: Font.Bold
                        font.pixelSize: Math.max(15, Math.round(card.width * 0.089))
                        color: "white"
                        wrapMode: Text.Wrap
                        elide: Text.ElideRight
                        maximumLineCount: 2
                        horizontalAlignment: Text.AlignHCenter
                    }
                }
            }
        }

        MouseArea {
            id: gestures
            anchors.fill: parent
            z: 8
            enabled: root.count > 0
            cursorShape: dragging ? Qt.ClosedHandCursor : Qt.PointingHandCursor
            // A parent Flickable otherwise takes the first horizontal movement
            // before the drag threshold has been crossed.
            preventStealing: root.count > 1
            property real startX
            property real startY
            property real origin
            property bool dragging: false
            property real wheelDistance: 0
            onPressed: mouse => {
                root.forceActiveFocus(Qt.MouseFocusReason)
                startX = mouse.x
                startY = mouse.y
                origin = root.position
                dragging = false
            }
            onPositionChanged: mouse => {
                if (!pressed || root.count < 2) return
                if (!dragging && Math.abs(mouse.x - startX) > Math.max(7, Math.abs(mouse.y - startY))) {
                    dragging = true
                    slide.stop()
                }
                if (!dragging) return
                const distance = Math.max(-2, Math.min(2, (startX - mouse.x) / root.stride))
                root.position = root.count === 2 ? Math.min(1, Math.max(0, origin + distance))
                                                 : origin + distance
            }
            onReleased: mouse => {
                if (dragging) {
                    dragging = false
                    root.moveTo(Math.round(root.position), true)
                    return
                }
                if (Math.abs(mouse.y - startY) > 7) return
                let hit = -1
                let front = 0
                for (let i = 0; i < cards.count; ++i) {
                    const card = cards.itemAt(i)
                    if (card && card.visible && card.z > front
                            && card.contains(card.mapFromItem(gestures, mouse.x, mouse.y))) {
                        hit = i
                        front = card.z
                    }
                }
                if (hit < 0) return
                const ordinal = root.ordinalFor(hit)
                if (ordinal !== root.destination)
                    root.moveTo(ordinal, true)
                else if (!slide.running)
                    root.playRequested(root.itemId)
            }
            onCanceled: {
                if (dragging) root.moveTo(root.destination)
                dragging = false
            }
            onWheel: wheel => {
                wheel.accepted = root.count > 1 && !dragging
                if (!wheel.accepted || wheelGate.running) return
                const pixels = wheel.pixelDelta.x || wheel.pixelDelta.y
                const delta = pixels ? wheel.pixelDelta : wheel.angleDelta
                const value = Math.abs(delta.x) > Math.abs(delta.y) ? delta.x : delta.y
                if (value * wheelDistance < 0) wheelDistance = 0
                wheelDistance += value / (pixels ? 65 : 120)
                wheelReset.restart()
                if (Math.abs(wheelDistance) < 0.99) return
                root.moveTo(root.destination - Math.sign(wheelDistance), true)
                wheelDistance = 0
                wheelGate.restart()
            }
            Timer { id: wheelGate; interval: 145 }
            Timer { id: wheelReset; interval: 180; onTriggered: gestures.wheelDistance = 0 }
        }
    }

    MediaLabel {
        id: metadata
        anchors.bottom: actions.top
        anchors.bottomMargin: root.compact ? 6 : 11
        anchors.horizontalCenter: parent.horizontalCenter
        width: parent.width - 40
        horizontalAlignment: Text.AlignHCenter
        color: Theme.dark ? Theme.ink : Theme.secondary
        font.pixelSize: 14
        visible: root.count > 0
        text: {
            const parts = []
            // A real poster already has its own typography. Keep our caption off the artwork.
            if (root.currentEntry.thumbnailKind === "poster")
                parts.push(root.titleOf(root.currentEntry))
            parts.push(root.available ? "On device" : "Link only")
            if (root.currentEntry.total > 0) parts.push(Theme.humanSize(root.currentEntry.total))
            const file = String(root.currentEntry.fileName || root.currentEntry.name || "")
            const extension = file.match(/\.(mp4|mkv|webm|avi|mov|m4v|mp3|flac|m4a|ogg)$/i)
            if (extension) parts.push(extension[1].toUpperCase())
            return parts.join("   ·   ")
        }
        details: root.titleOf(root.currentEntry) + (root.currentEntry.fileName ? "\n" + root.currentEntry.fileName : "")
    }

    component RoundAction: IconButton {
        id: button
        property real turn: 0
        implicitWidth: root.compact ? 34 : 40
        implicitHeight: implicitWidth
        contentItem: Item {
            NavIcon {
                anchors.centerIn: parent
                name: button.iconName
                width: 18
                height: 18
                rotation: button.turn
                color: Theme.ink
            }
        }
        background: Rectangle {
            radius: width / 2
            color: Qt.alpha(Theme.ink, button.hovered ? 0.16 : Theme.glass ? 0.09 : 0.07)
            border.color: button.visualFocus ? Theme.accent : Qt.alpha(Theme.ink, 0.2)
        }
    }

    Row {
        id: actions
        visible: root.count > 0
        anchors.bottom: parent.bottom
        anchors.horizontalCenter: parent.horizontalCenter
        spacing: root.compact ? 12 : 18

        RoundAction {
            objectName: "driftPrevious"
            enabled: root.count > 1
            hint: "Previous title"
            iconName: "down"
            turn: 90
            onClicked: root.previous()
        }
        QuietButton {
            id: play
            objectName: "driftPlay"
            text: "Play"
            iconName: "play"
            Accessible.name: "Play " + root.titleOf(root.currentEntry)
            implicitHeight: root.compact ? 34 : 40
            implicitWidth: 120
            leftPadding: (width - contentItem.implicitWidth) / 2
            rightPadding: leftPadding
            foreground: Theme.window
            onClicked: root.playRequested(root.itemId)
            background: Rectangle {
                radius: height / 2
                color: play.hovered ? Theme.secondary : Theme.ink
                border.width: play.visualFocus ? 2 : 0
                border.color: Theme.accent
            }
        }
        RoundAction {
            objectName: "driftNext"
            enabled: root.count > 1
            hint: "Next title"
            iconName: "down"
            turn: -90
            onClicked: root.next()
        }
        RoundAction {
            id: info
            objectName: "driftDetails"
            hint: "Title details and artwork"
            contentItem: Item {
                Rectangle {
                    anchors.centerIn: parent
                    width: 16
                    height: 16
                    radius: 8
                    color: "transparent"
                    border.color: Theme.ink
                    Label {
                        anchors.centerIn: parent
                        font.family: Theme.fontFamily
                        font.pixelSize: 11
                        font.weight: Font.Bold
                        color: Theme.ink
                        text: "i"
                    }
                }
            }
            onClicked: details.open()
        }
    }

    Popup {
        id: details
        parent: root
        x: (parent.width - width) / 2
        y: actions.y - height - 10
        width: Math.min(360, root.width - 24)
        padding: 16
        background: Rectangle { radius: Theme.radiusLarge; color: Theme.surface; border.color: Theme.line }
        contentItem: ColumnLayout {
            spacing: 7
            MediaLabel {
                Layout.fillWidth: true
                text: root.titleOf(root.currentEntry)
                color: Theme.ink
                font.pixelSize: 16
                font.weight: Font.DemiBold
                wrapMode: Text.Wrap
                maximumLineCount: 2
            }
            MediaLabel {
                Layout.fillWidth: true
                visible: !!root.currentEntry.fileName
                text: root.currentEntry.fileName || ""
                elide: Text.ElideMiddle
            }
            RowLayout {
                Layout.fillWidth: true
                ArtworkButton {
                    entry: root.currentEntry
                    onChooseFile: { details.close(); root.artworkRequested(root.itemId) }
                    onSelectMode: mode => root.artworkModeRequested(root.itemId, mode)
                    onResetCover: root.resetCoverRequested(root.itemId)
                }
                IconButton {
                    iconName: "folder"
                    enabled: root.available
                    hint: "Open containing folder"
                    onClicked: { details.close(); root.revealRequested(root.itemId) }
                }
                Item { Layout.fillWidth: true }
                IconButton {
                    objectName: "removeSaved_" + root.itemId
                    iconName: "trash"
                    hint: "Remove from library"
                    destructive: true
                    onClicked: { details.close(); root.removeRequested(root.itemId) }
                }
            }
        }
    }
}
