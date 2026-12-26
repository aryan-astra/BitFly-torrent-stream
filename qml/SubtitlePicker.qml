pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import "SubtitleLanguages.js" as Languages

Popup {
    id: picker
    objectName: "subtitlePicker"
    required property var controller
    property string sessionId
    property int fileIndex: -1
    property string fileName
    property string attachedName

    parent: Overlay.overlay
    anchors.centerIn: parent
    modal: true
    focus: true
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
    width: Math.min(620, parent.width - 36)
    height: Math.min(parent.height - 36, implicitHeight)
    padding: 22
    font.family: Theme.fontFamily

    function present(id, index, name) {
        sessionId = id
        fileIndex = index
        fileName = name
        attachedName = controller.subtitleName(id, index)
        query.clear()
        language.currentIndex = Math.max(0, Languages.codes.indexOf(controller.subtitleLanguage))
        open()
    }

    function search() {
        if (controller.subtitleBusy) return
        controller.searchSubtitles(sessionId, fileIndex, query.text.trim(), Languages.codes[language.currentIndex])
    }

    function resetSearch() {
        if (results.count || controller.subtitleBusy || controller.subtitleMessage)
            controller.cancelSubtitleSearch()
    }

    function choose(index) {
        if (controller.subtitleBusy || index < 0 || index >= results.count) return
        Theme.playSound("select")
        controller.downloadSubtitle(sessionId, fileIndex, index)
    }

    onOpened: query.forceActiveFocus(Qt.PopupFocusReason)
    onClosed: {
        localFile.close()
        controller.cancelSubtitleSearch()
    }
    Connections {
        target: picker.controller
        function onSubtitlesChanged() {
            if (picker.visible)
                picker.attachedName = picker.controller.subtitleName(picker.sessionId, picker.fileIndex)
        }
    }
    FileDialog {
        id: localFile
        title: "Choose subtitles for this video"
        nameFilters: ["Subtitle files (*.srt *.vtt *.ass *.ssa)"]
        fileMode: FileDialog.OpenFile
        onAccepted: {
            if (picker.visible && picker.controller.setSubtitle(picker.sessionId, picker.fileIndex, selectedFile))
                Theme.playSound("confirm")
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
    }
    contentItem: ColumnLayout {
        spacing: 14
        RowLayout {
            spacing: 12
            ColumnLayout {
                Layout.fillWidth: true
                Layout.minimumWidth: 0
                spacing: 2
                Label {
                    text: "Subtitles"
                    color: Theme.ink
                    font.pixelSize: 22
                    font.weight: Font.DemiBold
                }
                MediaLabel {
                    Layout.fillWidth: true
                    Layout.minimumWidth: 0
                    text: picker.fileName
                    elide: Text.ElideMiddle
                }
            }
            IconButton {
                objectName: "closeSubtitles"
                iconName: "close"
                hint: "Close subtitles"
                onClicked: picker.close()
            }
        }

        Rectangle {
            Layout.fillWidth: true
            implicitHeight: 68
            radius: Theme.radius
            color: Theme.rail
            RowLayout {
                anchors.fill: parent
                anchors.margins: 12
                spacing: 8
                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.minimumWidth: 0
                    spacing: 2
                    MediaLabel {
                        objectName: "attachedSubtitle"
                        Layout.fillWidth: true
                        Layout.minimumWidth: 0
                        text: picker.attachedName || "No subtitles attached"
                        elide: Text.ElideMiddle
                        color: Theme.ink
                        font.pixelSize: 14
                        font.weight: Font.DemiBold
                    }
                    MediaLabel {
                        Layout.fillWidth: true
                        text: picker.attachedName ? "Saved for this video" : "SRT, VTT, ASS or SSA"
                    }
                }
                QuietButton {
                    objectName: "clearSubtitle"
                    visible: !!picker.attachedName
                    text: "Detach"
                    flat: true
                    enabled: !picker.controller.subtitleBusy
                    Accessible.description: "Keep the original subtitle file"
                    onClicked: picker.controller.clearSubtitle(picker.sessionId, picker.fileIndex)
                }
                QuietButton {
                    objectName: "browseSubtitle"
                    text: "Browse…"
                    iconName: "folder"
                    enabled: !picker.controller.subtitleBusy
                    Accessible.name: "Browse for a subtitle file"
                    onClicked: localFile.open()
                }
            }
        }

        ColumnLayout {
            spacing: 6
            Label {
                text: "Find online"
                color: Theme.ink
                font.pixelSize: 15
                font.weight: Font.DemiBold
            }
            RowLayout {
                spacing: 8
                TextField {
                    id: query
                    objectName: "subtitleSearchQuery"
                    Layout.fillWidth: true
                    Layout.minimumWidth: 0
                    Layout.preferredHeight: 34
                    placeholderText: "Use video title or type a title"
                    Accessible.name: "Subtitle search title"
                    Accessible.description: "Leave blank to use this video's title"
                    color: Theme.ink
                    placeholderTextColor: Theme.faint
                    leftPadding: 10
                    selectByMouse: true
                    maximumLength: 200
                    onTextEdited: picker.resetSearch()
                    onAccepted: if (!picker.controller.subtitleBusy) searchButton.click()
                    Keys.onDownPressed: if (results.count) results.forceActiveFocus(Qt.TabFocusReason)
                    background: Rectangle {
                        radius: Theme.radiusSmall
                        color: Theme.surface
                        border.color: query.activeFocus ? Theme.accent : Theme.controlEdge
                        border.width: query.activeFocus ? 2 : 1
                    }
                }
                PolishedCombo {
                    id: language
                    objectName: "subtitleSearchLanguage"
                    Accessible.name: "Subtitle language for this search"
                    model: Languages.names
                    onActivated: picker.resetSearch()
                }
                QuietButton {
                    id: searchButton
                    objectName: "searchSubtitles"
                    text: picker.controller.subtitleBusy ? "Cancel" : "Search"
                    iconName: picker.controller.subtitleBusy ? "close" : "search"
                    highlighted: true
                    onClicked: {
                        if (picker.controller.subtitleBusy) picker.controller.cancelSubtitleSearch()
                        else picker.search()
                    }
                }
            }
            MediaLabel {
                Layout.fillWidth: true
                text: "TheSubtitleDB receives the title, language and episode details."
                color: Theme.faint
            }
        }
        MediaLabel {
            objectName: "subtitleStatus"
            visible: !!text
            Layout.fillWidth: true
            text: picker.controller.subtitleMessage
            color: Theme.ink
            wrapMode: Text.Wrap
            maximumLineCount: 3
            Accessible.role: Accessible.StatusBar
        }
        ListView {
            id: results
            objectName: "subtitleResults"
            Layout.fillWidth: true
            Layout.preferredHeight: Math.min(4, count) * 54
            visible: count > 0
            enabled: !picker.controller.subtitleBusy
            activeFocusOnTab: true
            model: picker.controller.subtitleResults
            boundsBehavior: Flickable.StopAtBounds
            clip: true
            ScrollBar.vertical: ScrollBar {}
            Keys.onReturnPressed: picker.choose(currentIndex)
            Keys.onEnterPressed: picker.choose(currentIndex)
            Keys.onSpacePressed: picker.choose(currentIndex)
            delegate: AbstractButton {
                id: match
                required property var modelData
                required property int index
                width: results.width - 10
                height: 54
                hoverEnabled: true
                focusPolicy: Qt.NoFocus
                Accessible.name: "Download and attach " + modelData.name
                Accessible.description: details.text
                onClicked: picker.choose(index)
                background: Rectangle {
                    radius: Theme.radiusSmall
                    color: match.hovered ? Theme.raised : "transparent"
                    border.color: results.activeFocus && match.ListView.isCurrentItem ? Theme.accent : "transparent"
                }
                contentItem: RowLayout {
                    spacing: 12
                    ColumnLayout {
                        Layout.leftMargin: 10
                        Layout.fillWidth: true
                        Layout.minimumWidth: 0
                        spacing: 2
                        MediaLabel {
                            Layout.fillWidth: true
                            text: match.modelData.name
                            color: Theme.ink
                            font.weight: Font.DemiBold
                            font.pixelSize: 14
                            elide: Text.ElideMiddle
                        }
                        MediaLabel {
                            id: details
                            Layout.fillWidth: true
                            text: {
                                const item = match.modelData
                                const parts = [Languages.labels[item.language] || item.language]
                                if (item.cues > 0) parts.push(item.cues + " cues")
                                if (item.hearingImpaired) parts.push("Hearing impaired")
                                if (item.ai) parts.push("AI-generated")
                                return parts.join("   ·   ")
                            }
                        }
                    }
                    NavIcon {
                        Layout.rightMargin: 12
                        Layout.preferredWidth: 18
                        Layout.preferredHeight: 18
                        name: "download"
                        color: Theme.ink
                    }
                }
            }
        }
    }
}
