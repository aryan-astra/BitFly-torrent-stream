pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "MediaFiles.js" as MediaFiles

Popup {
    id: picker
    objectName: "filePicker"
    parent: Overlay.overlay
    anchors.centerIn: parent
    modal: true
    focus: true
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
    width: Math.min(1020, parent.width - 36)
    height: Math.min(680, parent.height - 36)
    padding: width < 800 ? 16 : 24
    font.family: Theme.fontFamily

    signal submitted(string sessionId, var indices, bool playNow)
    property string sessionId
    property string sessionName
    property string errorMessage
    property var files: []
    property var selection: ({ indices: [], ranks: {}, bytes: 0 })
    readonly property var indices: selection.indices
    readonly property int queueLimit: 200
    readonly property bool compact: height < 540
    readonly property var matches: {
        const query = search.text.trim().toLowerCase()
        const season = seasons.currentValue
        return files.filter(file => (!query || file.search.includes(query) || file.title.toLowerCase().includes(query))
                            && (!(season >= 0) || file.season === season))
    }
    readonly property var mainFiles: matches.filter(file => !file.extra)
    readonly property bool canAdd: mainFiles.some(file => !selection.ranks[file.index])

    // Read a snapshot once. Peer and progress updates must not reset search or order.
    function present(session) {
        clearSelection()
        search.clear()
        sessionId = session.id
        sessionName = session.name || ""
        const rows = []
        const numbers = new Set()
        for (const file of session.files || []) {
            if (!file.playable) continue
            const row = describe(file, session.selected)
            if (row.season >= 0) numbers.add(row.season)
            rows.push(row)
        }
        rows.sort(compareFiles)
        files = rows
        const choices = [{ label: "All seasons", number: -1 }]
        for (const number of Array.from(numbers).sort((a, b) => a - b))
            choices.push({ label: "Season " + number, number })
        seasons.model = choices
        seasons.currentIndex = 0
        open()
    }

    function describe(file, current) {
        const path = file.name.replace(/\\/g, "/")
        const parts = path.split("/")
        const title = parts.pop()
        const tag = MediaFiles.episodeTag(title)
        const folder = /(?:^|[\W_])s(?:eason)?[ ._-]*(\d{1,3})(?!\d)/i.exec(path)
        const season = tag ? Number(tag[1] || tag[2]) : folder ? Number(folder[1]) : -1
        const episode = tag ? Number(tag[3]) : -1
        const bonus = /(?:^|[\W_])(samples?|extras?|trailers?|bonus|featurettes?)(?:$|[\W_])/i.exec(title)
                   || /(?:^|\/)(samples?|extras?|trailers?|bonus|featurettes?)\//i.exec(path)
        const extra = !bonus ? "" : /^sample/i.test(bonus[1]) ? "Sample" : "Extra"
        const info = []
        if (extra) info.push(extra)
        if (tag) info.push("S" + String(season).padStart(2, "0") + " E" + String(episode).padStart(2, "0"))
        else if (season >= 0) info.push("Season " + season)
        info.push(Theme.humanSize(file.size, "—"))
        if (file.index === current) info.push("Current")
        if (!tag && season < 0 && parts.length > 1) info.push(parts.pop())
        // Keep the actual episode title visible between a long series name and release tags.
        // The original path remains available on hover and to screen readers.
        let caption = title
        if (tag) {
            const tail = title.slice(tag.index + tag[0].length).replace(/\.[^.]+$/, "")
            const name = tail.replace(/[._]+/g, " ").replace(/^[ -]+/, "")
                             .split(/\b(?:480p|720p|1080[pi]|2160p|4k|blu-?ray|web[- ]?(?:dl|rip)|hdtv|[hx]26[45]|hevc)\b/i)[0]
                             .replace(/[ \[(+-]+$/, "")
            if (name) caption = name
        }
        const key = path.toLowerCase()
        return { index: file.index, title: caption, path, search: key, season, episode, extra,
                 size: Number(file.size || 0), details: info.join("   ·   "),
                 parts: key.match(/\d+|\D+/g) || [] }
    }

    function compareFiles(a, b) {
        if (!!a.extra !== !!b.extra) return a.extra ? 1 : -1
        if (a.season !== b.season) return a.season - b.season
        if (a.episode !== b.episode) return a.episode - b.episode
        for (let i = 0; i < Math.min(a.parts.length, b.parts.length); ++i) {
            const left = a.parts[i], right = b.parts[i]
            if (left === right) continue
            const delta = Number(left) - Number(right)
            if (isNaN(delta)) return left < right ? -1 : 1
            if (delta) return delta
        }
        return a.parts.length - b.parts.length || a.index - b.index
    }

    ListModel { id: chosen }

    // Update the visible numbers and totals only once per operation, even for a full season.
    function updateSelection() {
        const rows = [], ranks = {}
        let bytes = 0
        for (let i = 0; i < chosen.count; ++i) {
            const file = chosen.get(i)
            rows.push(file.fileIndex)
            ranks[file.fileIndex] = i + 1
            bytes += file.size
        }
        selection = { indices: rows, ranks, bytes }
        errorMessage = ""
    }

    function clearSelection() {
        chosen.clear()
        updateSelection()
    }

    function addFiles(entries) {
        const additions = entries.filter(file => !selection.ranks[file.index])
        if (chosen.count + additions.length > queueLimit + 1) {
            showError("The queue holds " + queueLimit + " files. Narrow your search or select fewer files.")
            return
        }
        for (const file of additions)
            chosen.append({ fileIndex: file.index, size: file.size, title: file.title,
                            path: file.path, details: file.details })
        updateSelection()
        if (additions.length) Theme.playSound("select")
    }

    function removeAt(position) {
        if (position < 0 || position >= chosen.count) return
        chosen.remove(position)
        updateSelection()
        Theme.playSound("back")
        if (!chosen.count && order.activeFocus) available.forceActiveFocus(Qt.TabFocusReason)
    }

    function toggle(file) {
        if (!file) return
        const rank = selection.ranks[file.index]
        if (rank) removeAt(rank - 1)
        else addFiles([file])
    }

    function reorder(from, to) {
        if (from < 0 || to < 0 || to >= chosen.count) return
        chosen.move(from, to, 1)
        updateSelection()
        Theme.playSound("tick")
        order.currentIndex = to
        order.positionViewAtIndex(to, ListView.Contain)
    }

    function showError(message) {
        errorMessage = message
        Theme.playSound("error")
    }

    onOpened: {
        available.currentIndex = matches.length ? 0 : -1
        available.positionViewAtBeginning()
        available.forceActiveFocus(Qt.PopupFocusReason)
    }
    onMatchesChanged: {
        errorMessage = ""
        available.currentIndex = matches.length ? 0 : -1
        available.positionViewAtBeginning()
    }

    Shortcut {
        sequences: [StandardKey.Find]
        enabled: picker.visible
        onActivated: {
            search.forceActiveFocus(Qt.ShortcutFocusReason)
            search.selectAll()
        }
    }

    background: Rectangle {
        color: Theme.surface
        radius: Theme.radiusLarge
        border.color: Theme.line
    }
    Overlay.modal: Rectangle { color: Qt.rgba(0, 0, 0, Theme.dark ? 0.56 : 0.32) }
    enter: Transition {
        NumberAnimation { property: "opacity"; from: 0; to: 1; duration: Theme.fastMotion }
        NumberAnimation { property: "scale"; from: 0.98; to: 1; duration: Theme.fastMotion; easing.type: Easing.OutCubic }
    }
    exit: Transition {
        NumberAnimation { property: "opacity"; to: 0; duration: Theme.fastMotion / 2 }
    }

    component FileName: ColumnLayout {
        id: label
        required property var file
        Layout.fillWidth: true
        Layout.minimumWidth: 0
        spacing: 2
        MediaLabel {
            Layout.fillWidth: true
            color: Theme.ink
            font.pixelSize: 14
            font.weight: Font.DemiBold
            text: label.file.title
            elide: Text.ElideMiddle
            details: label.file.path
        }
        MediaLabel {
            Layout.fillWidth: true
            color: Theme.faint
            font.pixelSize: 12
            text: label.file.details
        }
    }

    contentItem: ColumnLayout {
        spacing: picker.compact ? 10 : 16

        RowLayout {
            spacing: 12
            ColumnLayout {
                Layout.fillWidth: true
                Layout.minimumWidth: 0
                spacing: 2
                Label {
                    text: "Choose files"
                    color: Theme.ink
                    font.family: Theme.displayFamily
                    font.pixelSize: 22
                    font.weight: Font.DemiBold
                }
                MediaLabel {
                    Layout.fillWidth: true
                    elide: Text.ElideMiddle
                    text: picker.sessionName
                }
            }
            IconButton {
                objectName: "fileCancel"
                hint: "Close"
                iconName: "close"
                onClicked: picker.close()
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: picker.padding

            ColumnLayout {
                Layout.fillWidth: true
                Layout.minimumWidth: 0
                Layout.fillHeight: true
                spacing: 5
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 6
                    TextField {
                        id: search
                        objectName: "fileSearch"
                        Layout.fillWidth: true
                        Layout.minimumWidth: 0
                        Layout.preferredHeight: 36
                        placeholderText: "Find a file"
                        Accessible.name: "Find a file"
                        placeholderTextColor: Theme.faint
                        color: Theme.ink
                        font.pixelSize: 14
                        leftPadding: 36
                        rightPadding: 34
                        selectByMouse: true
                        Keys.onDownPressed: available.forceActiveFocus(Qt.TabFocusReason)
                        onAccepted: available.forceActiveFocus(Qt.TabFocusReason)
                        background: Rectangle {
                            color: Theme.rail
                            radius: Theme.radiusSmall
                            border.color: search.activeFocus ? Theme.accent : Theme.line
                        }
                        NavIcon {
                            x: 10
                            anchors.verticalCenter: parent.verticalCenter
                            width: 17
                            height: 17
                            name: "search"
                        }
                        IconButton {
                            anchors.right: parent.right
                            anchors.rightMargin: 3
                            anchors.verticalCenter: parent.verticalCenter
                            visible: search.text.length > 0
                            iconName: "close"
                            hint: "Clear search"
                            onClicked: { search.clear(); search.forceActiveFocus() }
                        }
                    }
                    PolishedCombo {
                        id: seasons
                        objectName: "fileSeason"
                        Accessible.name: "Filter by season"
                        visible: count > 2
                        compact: true
                        textRole: "label"
                        valueRole: "number"
                        Layout.preferredWidth: 115
                    }
                }
                RowLayout {
                    Layout.fillWidth: true
                    MediaLabel {
                        Layout.fillWidth: true
                        Layout.leftMargin: 5
                        text: available.count === 1 ? "1 file" : available.count + " files"
                        color: Theme.faint
                    }
                    LinkButton {
                        objectName: "fileSelectAll"
                        enabled: picker.canAdd
                        text: picker.mainFiles.length < available.count
                              ? "Select main files" : "Select all"
                        Accessible.description: "Add the matching files in order, skipping samples and extras"
                        soundCue: ""
                        onClicked: picker.addFiles(picker.mainFiles)
                    }
                }
                ListView {
                    id: available
                    objectName: "fileList"
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    model: picker.matches
                    clip: true
                    spacing: 2
                    activeFocusOnTab: count > 0
                    Accessible.name: "Available files"
                    Accessible.description: "Space selects a file. Enter plays the selection or the focused file."
                    boundsBehavior: Flickable.StopAtBounds
                    highlightMoveDuration: Theme.fastMotion
                    ScrollBar.vertical: ScrollBar {}
                    WheelGlide { view: available }
                    Keys.onSpacePressed: picker.toggle(picker.matches[currentIndex])
                    Keys.onReturnPressed: playCurrent()
                    Keys.onEnterPressed: playCurrent()
                    Keys.onPressed: event => {
                        if (event.matches(StandardKey.SelectAll)) {
                            picker.addFiles(picker.mainFiles)
                            event.accepted = true
                        }
                    }
                    function playCurrent() {
                        if (picker.indices.length)
                            picker.submitted(picker.sessionId, picker.indices, true)
                        else if (currentIndex >= 0)
                            picker.submitted(picker.sessionId, [picker.matches[currentIndex].index], true)
                    }

                    MediaLabel {
                        anchors.centerIn: parent
                        visible: !available.count
                        text: picker.files.length ? "No matching files" : "No playable files"
                    }

                    delegate: AbstractButton {
                        id: option
                        required property int index
                        required property var modelData
                        readonly property int rank: picker.selection.ranks[modelData.index] || 0
                        objectName: "filePick_" + modelData.index
                        width: available.width - (available.contentHeight > available.height ? 12 : 0)
                        height: picker.compact ? 50 : 56
                        focusPolicy: Qt.NoFocus
                        hoverEnabled: true
                        horizontalPadding: 9
                        Accessible.role: Accessible.CheckBox
                        Accessible.checked: rank > 0
                        Accessible.name: modelData.path
                        Accessible.description: modelData.details + (rank ? ", position " + rank : "")
                        onClicked: {
                            available.currentIndex = index
                            available.forceActiveFocus(Qt.MouseFocusReason)
                            picker.toggle(modelData)
                        }
                        Keys.onReturnPressed: available.playCurrent()
                        Keys.onEnterPressed: available.playCurrent()
                        background: Rectangle {
                            color: option.rank ? Theme.accentWash : option.hovered ? Theme.rail : "transparent"
                            radius: Theme.radiusSmall
                            border.color: available.activeFocus && option.ListView.isCurrentItem
                                          ? Theme.accent : "transparent"
                        }
                        contentItem: RowLayout {
                            spacing: 11
                            Rectangle {
                                implicitWidth: Math.max(24, rankText.implicitWidth + 9)
                                implicitHeight: 24
                                radius: 12
                                color: option.rank ? Theme.accent : "transparent"
                                border.color: option.rank || option.hovered ? Theme.accent : Theme.faint
                                scale: option.down && !Theme.reducedMotion ? 0.88 : 1
                                Behavior on scale { NumberAnimation { duration: Theme.fastMotion; easing.type: Easing.OutCubic } }
                                Text {
                                    id: rankText
                                    anchors.centerIn: parent
                                    text: option.rank ? option.rank : ""
                                    color: Theme.accentInk
                                    font.pixelSize: 12
                                    font.weight: Font.DemiBold
                                }
                            }
                            FileName { file: option.modelData }
                            IconButton {
                                objectName: "filePlay_" + option.modelData.index
                                focusPolicy: Qt.NoFocus
                                visible: !picker.indices.length
                                enabled: visible
                                hint: "Play only this file"
                                soundCue: ""
                                iconName: "play"
                                iconSize: 15
                                onClicked: picker.submitted(picker.sessionId, [option.modelData.index], true)
                            }
                        }
                    }
                }
            }

            Rectangle {
                Layout.preferredWidth: Math.round(picker.availableWidth * 0.44)
                Layout.fillHeight: true
                color: Theme.rail
                radius: Theme.radius
                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 9
                    spacing: 6
                    RowLayout {
                        Layout.fillWidth: true
                        Layout.leftMargin: 7
                        Label {
                            Layout.fillWidth: true
                            text: "Play order"
                            font.pixelSize: 16
                            font.weight: Font.DemiBold
                            color: Theme.ink
                        }
                        LinkButton {
                            objectName: "fileClear"
                            visible: order.count > 0
                            text: "Clear"
                            soundCue: "back"
                            onClicked: picker.clearSelection()
                        }
                    }
                    ListView {
                        id: order
                        objectName: "fileOrder"
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        model: chosen
                        clip: true
                        spacing: 2
                        boundsBehavior: Flickable.StopAtBounds
                        activeFocusOnTab: count > 0
                        Accessible.name: "Play order"
                        Accessible.description: "Alt and arrow keys move a file. Delete removes it."
                        ScrollBar.vertical: ScrollBar {}
                        WheelGlide { view: order }
                        highlightMoveDuration: Theme.fastMotion
                        move: Transition {
                            NumberAnimation { property: "y"; duration: Theme.fastMotion; easing.type: Easing.OutCubic }
                        }
                        displaced: Transition {
                            NumberAnimation { property: "y"; duration: Theme.fastMotion; easing.type: Easing.OutCubic }
                        }
                        Keys.onDeletePressed: picker.removeAt(currentIndex)
                        Keys.onPressed: event => {
                            if (event.modifiers & Qt.AltModifier && (event.key === Qt.Key_Up || event.key === Qt.Key_Down)) {
                                picker.reorder(currentIndex, currentIndex + (event.key === Qt.Key_Up ? -1 : 1))
                                event.accepted = true
                            }
                        }

                        ColumnLayout {
                            visible: !order.count
                            anchors.centerIn: parent
                            width: Math.min(230, parent.width - 18)
                            spacing: 10
                            NavIcon {
                                Layout.alignment: Qt.AlignHCenter
                                name: "queue"
                                implicitWidth: 32
                                implicitHeight: 32
                            }
                            Label {
                                Layout.fillWidth: true
                                text: "Select files in the order you want to play them."
                                color: Theme.secondary
                                horizontalAlignment: Text.AlignHCenter
                                wrapMode: Text.Wrap
                                font.pixelSize: 14
                            }
                        }

                        delegate: Rectangle {
                            id: entry
                            required property int index
                            required property string title
                            required property string details
                            required property string path
                            width: order.width - (order.contentHeight > order.height ? 12 : 0)
                            height: picker.compact ? 50 : 56
                            radius: Theme.radiusSmall
                            color: hover.hovered || index === 0 ? Theme.surface : "transparent"
                            border.color: order.activeFocus && ListView.isCurrentItem ? Theme.accent : "transparent"
                            Accessible.name: (index + 1) + ". " + path
                            Accessible.role: Accessible.ListItem
                            HoverHandler { id: hover }
                            TapHandler {
                                onTapped: {
                                    order.currentIndex = entry.index
                                    order.forceActiveFocus(Qt.MouseFocusReason)
                                }
                            }
                            RowLayout {
                                anchors.fill: parent
                                anchors.leftMargin: 7
                                anchors.rightMargin: 3
                                spacing: 0
                                Label {
                                    Layout.minimumWidth: 18
                                    Layout.rightMargin: 7
                                    text: entry.index + 1
                                    font.pixelSize: 13
                                    font.weight: Font.DemiBold
                                    color: entry.index ? Theme.faint : Theme.accent
                                    horizontalAlignment: Text.AlignHCenter
                                }
                                FileName { file: entry }
                                IconButton {
                                    objectName: "fileUp_" + entry.index
                                    focusPolicy: Qt.NoFocus
                                    iconName: "arrow-up"
                                    hint: "Move up"
                                    soundCue: ""
                                    enabled: entry.index > 0
                                    onClicked: picker.reorder(entry.index, entry.index - 1)
                                }
                                IconButton {
                                    objectName: "fileDown_" + entry.index
                                    focusPolicy: Qt.NoFocus
                                    iconName: "arrow-down"
                                    hint: "Move down"
                                    soundCue: ""
                                    enabled: entry.index + 1 < order.count
                                    onClicked: picker.reorder(entry.index, entry.index + 1)
                                }
                                IconButton {
                                    objectName: "fileRemove_" + entry.index
                                    focusPolicy: Qt.NoFocus
                                    iconName: "close"
                                    hint: "Remove from selection"
                                    soundCue: ""
                                    onClicked: picker.removeAt(entry.index)
                                }
                            }
                        }
                    }
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 10
            ColumnLayout {
                Layout.fillWidth: true
                Layout.minimumWidth: 0
                spacing: 1
                MediaLabel {
                    Layout.fillWidth: true
                    text: picker.indices.length + " selected" + (picker.indices.length ? "   ·   " + Theme.humanSize(picker.selection.bytes) : "")
                    font.pixelSize: 14
                    font.weight: Font.DemiBold
                    color: Theme.ink
                }
                MediaLabel {
                    objectName: "fileError"
                    Layout.fillWidth: true
                    color: picker.errorMessage ? Theme.danger : Theme.secondary
                    wrapMode: Text.Wrap
                    maximumLineCount: 3
                    text: picker.errorMessage || (picker.indices.length > picker.queueLimit
                        ? "Play one now and queue " + picker.queueLimit + ", or remove a file to queue all."
                        : order.activeFocus ? "Alt + ↑ / ↓ to move, Delete to remove"
                        : picker.indices.length > 1 ? "Play now starts the first file and queues the rest."
                        : picker.indices.length ? "Select another file to play it next."
                        : "Use the play icon to start a single file.")
                }
            }
            QuietButton {
                objectName: "fileQueue"
                soundCue: ""
                text: "Add to queue"
                iconName: "playlist-plus"
                enabled: picker.indices.length > 0 && picker.indices.length <= picker.queueLimit
                onClicked: picker.submitted(picker.sessionId, picker.indices, false)
            }
            QuietButton {
                objectName: "filePlayNow"
                soundCue: ""
                text: "Play now"
                iconName: "play"
                highlighted: true
                enabled: picker.indices.length > 0
                onClicked: picker.submitted(picker.sessionId, picker.indices, true)
            }
        }
    }
}
