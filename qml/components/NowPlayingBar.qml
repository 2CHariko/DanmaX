import QtQuick
import QtQuick.Controls.FluentWinUI3
import QtQuick.Layouts
import "../theme"
import "../i18n"

Control {
    id: bar
    objectName: "nowPlayingBar"
    required property QtObject backend
    readonly property QtObject player: backend.nowPlaying
    signal openVideo()
    signal openStandalone()
    signal replaceXml()
    signal showSources()
    signal showSettings()
    signal showPlaying()
    readonly property QtObject presentation: backend.presentation
    property bool watchingTheme: presentation.watching
    readonly property bool compactActions: width < 1008 * Ui.textScale
    readonly property bool interacting: progress.pressed || danmakuMenu.visible || playerMenu.visible || moreMenu.visible || keyboardFocus
    property bool keyboardFocus: false
    property int hostGeneration: 0
    function focusTransport() { keyboardFocus = true; toggleButton.forceActiveFocus(Qt.TabFocusReason) }
    function closeMenus() {
        danmakuMenu.close(); playerMenu.close(); moreMenu.close()
    }
    function openAnchoredMenu(menu, anchor) {
        closeMenus()
        if (!anchor) { menu.popup(); return }
        const w = menu.implicitWidth > 0 ? menu.implicitWidth : menu.width
        const h = menu.implicitHeight > 0 ? menu.implicitHeight : menu.height
        menu.popup(anchor, Math.min(0, anchor.width - w), -h - 4)
    }
    function prepareHostChange() {
        closeMenus()
        progress.moved = false; hostGeneration++; keyboardFocus = false
    }
    function time(value) {
        const seconds = Math.max(0, Math.floor(value || 0))
        const rest = String(seconds % 60).padStart(2, "0")
        return seconds >= 3600 ? Math.floor(seconds / 3600) + ":" + String(Math.floor(seconds / 60) % 60).padStart(2, "0") + ":" + rest
            : Math.floor(seconds / 60) + ":" + rest
    }
    Keys.onPressed: function(event) { keyboardFocus = true; presentation.interact(); event.accepted = false }
    HoverHandler { onHoveredChanged: if (!hovered) bar.keyboardFocus = false }
    padding: 12
    implicitHeight: contentItem.implicitHeight + topPadding + bottomPadding
    palette.window: watchingTheme ? Ui.playbackSurface : Ui.colors.window
    palette.base: watchingTheme ? Ui.playbackSurface : Ui.colors.base
    palette.text: watchingTheme ? Ui.playbackText : Ui.colors.text
    palette.buttonText: watchingTheme ? Ui.playbackText : Ui.colors.buttonText
    palette.button: watchingTheme ? Ui.playbackSurface : Ui.colors.button
    palette.accent: watchingTheme ? Ui.playbackAccent : Ui.colors.highlight
    palette.highlight: watchingTheme ? Ui.playbackAccent : Ui.colors.highlight
    palette.highlightedText: watchingTheme ? Ui.playbackHighlightText : Ui.colors.highlightedText
    palette.disabled.buttonText: watchingTheme ? Ui.playbackDisabled : Ui.colors.mid
    palette.disabled.text: watchingTheme ? Ui.playbackDisabled : Ui.colors.mid
    palette.disabled.windowText: watchingTheme ? Ui.playbackDisabled : Ui.colors.mid
    background: Rectangle { color: bar.watchingTheme ? Ui.playbackSurface : Ui.cardBackground; border.width: bar.watchingTheme ? 0 : 1; border.color: Ui.cardBorder }
    contentItem: ColumnLayout {
        spacing: 4
        RowLayout {
            Layout.fillWidth: true
            Label { text: bar.time(progress.pressed ? progress.draftValue : bar.player.seekPreviewPosition); color: bar.watchingTheme ? Ui.playbackSecondary : Ui.secondaryText; Accessible.name: I18n.format(I18n.nowPlaying.positionAccessibleFormat, text) }
            Slider {
                id: progress
                objectName: "nowPlayingSeek"
                Layout.fillWidth: true
                enabled: bar.player.canSeek
                opacity: enabled ? 1.0 : 0.45
                from: 0; to: Math.max(1, bar.player.duration)
                Binding on value { value: bar.player.seekPreviewPosition; when: !progress.pressed }
                Accessible.name: enabled ? I18n.nowPlaying.seekAccessible : I18n.nowPlaying.seekReadOnlyAccessible
                property bool moved: false
                property real draftValue: value
                property int draftGeneration: -1
                onMoved: { draftValue = value; moved = true; if (!pressed) { moved = false; bar.player.seek(draftValue) } }
                onPressedChanged: {
                    if (pressed) draftGeneration = bar.hostGeneration
                    else if (moved) { moved = false; if (draftGeneration === bar.hostGeneration) bar.player.seek(draftValue) }
                }
                onEnabledChanged: if (!enabled) moved = false
                ToolTip.visible: hovered && !enabled
                ToolTip.text: I18n.nowPlaying.seekUnsupportedTooltip
            }
            Label { text: bar.time(bar.player.duration); color: bar.watchingTheme ? Ui.playbackSecondary : Ui.secondaryText; Accessible.name: I18n.format(I18n.nowPlaying.durationAccessibleFormat, text) }
        }
        Item {
            id: transport
            Layout.fillWidth: true
            readonly property bool stacked: width < center.implicitWidth + 2 * actions.implicitWidth + 24
            implicitHeight: Math.max(center.implicitHeight, textInfo.implicitHeight) + (stacked ? actions.implicitHeight + 8 : 0)
            Column {
                id: textInfo
                x: 0; anchors.verticalCenter: parent.verticalCenter
                width: Math.max(0, (parent.width - center.width) / 2 - 12)
                visible: !transport.stacked && width >= 80 * Ui.textScale
                spacing: 2
                ItemDelegate {
                    objectName: "nowPlayingTitleLink"
                    width: parent.width
                    leftPadding: 0
                    rightPadding: 6
                    topPadding: 2
                    bottomPadding: 2
                    implicitHeight: Math.max(Math.round(24 * Ui.textScale), contentItem.implicitHeight + topPadding + bottomPadding)
                    text: bar.player.title
                    display: AbstractButton.TextOnly
                    Accessible.role: Accessible.Button
                    Accessible.name: I18n.format(I18n.nowPlaying.titleAccessibleFormat, text)
                    onClicked: bar.showPlaying()
                    ToolTip.visible: hovered
                    ToolTip.text: bar.player.title
                }
                Label {
                    width: parent.width; visible: !bar.compactActions
                    text: bar.player.error.length ? bar.player.error : bar.player.status
                    textFormat: Text.PlainText; elide: Text.ElideRight; maximumLineCount: 1
                    color: bar.watchingTheme ? Ui.playbackSecondary : Ui.secondaryText
                    font.pixelSize: Ui.captionSize
                }
            }
            Row {
                id: center
                objectName: "nowPlayingTransport"
                x: (parent.width - width) / 2
                y: transport.stacked ? 0 : (parent.height - height) / 2
                spacing: 4
                ToolButton {
                    id: backwardButton
                    anchors.verticalCenter: parent.verticalCenter
                    width: Math.max(implicitWidth, forwardButton.implicitWidth)
                    objectName: "nowPlayingBackward"
                    text: I18n.nowPlaying.seekBack; icon.source: Ui.icon("chevron-left", bar.watchingTheme || Ui.dark)
                    enabled: bar.player.canSeek; onClicked: bar.player.seekRelative(-10)
                    ToolTip.visible: hovered; ToolTip.text: text
                    display: bar.compactActions ? AbstractButton.IconOnly : AbstractButton.TextBesideIcon
                    Accessible.name: text
                }
                ToolButton {
                    id: toggleButton
                    anchors.verticalCenter: parent.verticalCenter
                    objectName: "nowPlayingToggle"
                    text: bar.player.completed ? I18n.nowPlaying.replay : bar.player.playing ? I18n.nowPlaying.pause : I18n.nowPlaying.play
                    icon.source: Ui.icon(bar.player.playing ? "pause" : "play", bar.watchingTheme || Ui.dark)
                    icon.width: 28 * Ui.textScale; icon.height: 28 * Ui.textScale
                    width: 56 * Ui.textScale; height: Math.max(48 * Ui.textScale, implicitHeight)
                    display: AbstractButton.IconOnly
                    enabled: bar.player.canPlay
                    Accessible.name: text
                    Accessible.description: bar.player.controlHint
                    ToolTip.visible: hovered; ToolTip.text: text + " · " + bar.player.controlHint
                    onClicked: bar.player.togglePlayback()
                }
                ToolButton {
                    id: forwardButton
                    anchors.verticalCenter: parent.verticalCenter
                    width: Math.max(implicitWidth, backwardButton.implicitWidth)
                    objectName: "nowPlayingForward"
                    text: I18n.nowPlaying.seekForward; icon.source: Ui.icon("chevron-right", bar.watchingTheme || Ui.dark)
                    enabled: bar.player.canSeek; onClicked: bar.player.seekRelative(30)
                    ToolTip.visible: hovered; ToolTip.text: text
                    display: bar.compactActions ? AbstractButton.IconOnly : AbstractButton.TextBesideIcon
                    Accessible.name: text
                }
            }
            Row {
                id: actions
                x: transport.stacked ? (parent.width - width) / 2 : parent.width - width
                y: transport.stacked ? center.height + 8 : (parent.height - height) / 2
                spacing: 4
                ToolButton { id: danmakuButton; objectName: "nowPlayingDanmaku"; text: I18n.nowPlaying.danmakuMenuBtn; icon.source: Ui.icon("logs", bar.watchingTheme || Ui.dark); display: bar.compactActions ? AbstractButton.IconOnly : AbstractButton.TextBesideIcon; enabled: bar.player.canSelectSource; onClicked: bar.openAnchoredMenu(danmakuMenu, danmakuButton); ToolTip.visible: hovered; ToolTip.text: text; Accessible.name: text }
                ToolButton { id: playerButton; text: I18n.nowPlaying.playerMenuBtn; visible: !bar.player.standalone && !bar.compactActions; onClicked: bar.openAnchoredMenu(playerMenu, playerButton); ToolTip.visible: hovered; ToolTip.text: text; Accessible.name: text }
                ToolButton { objectName: "nowPlayingFullscreen"; text: bar.presentation.fullscreen ? I18n.nowPlaying.exitFullscreen : I18n.nowPlaying.fullscreen; visible: bar.presentation.watching; icon.source: Ui.icon(bar.presentation.fullscreen ? "full-screen-exit" : "full-screen", bar.watchingTheme || Ui.dark); display: AbstractButton.IconOnly; onClicked: bar.presentation.toggleFullscreen("button"); Accessible.name: text; ToolTip.visible: hovered; ToolTip.text: I18n.format(I18n.nowPlaying.fullscreenTooltipFormat, text) }
                ToolButton { id: moreButton; objectName: "nowPlayingMore"; text: I18n.nowPlaying.moreMenuBtn; icon.source: Ui.icon("chevron-down", bar.watchingTheme || Ui.dark); display: bar.compactActions ? AbstractButton.IconOnly : AbstractButton.TextBesideIcon; onClicked: bar.openAnchoredMenu(moreMenu, moreButton); ToolTip.visible: hovered; ToolTip.text: text; Accessible.name: text }
            }
        }
    }
    AppMenu {
        id: danmakuMenu
        watchingTheme: bar.watchingTheme
        palette: bar.palette
        objectName: "nowPlayingDanmakuMenu"
        focus: true
        onOpened: currentIndex = 1
        MenuItem { text: I18n.format(I18n.nowPlaying.currentSourceFormat, bar.player.source.length ? bar.player.source : I18n.nowPlaying.noSource); enabled: false }
        MenuItem { objectName: "nowPlayingVisibility"; text: I18n.nowPlaying.showDanmaku; checkable: true; checked: bar.backend.danmakuVisible; onTriggered: bar.backend.danmakuVisible = checked }
        MenuItem { objectName: "loadCurrentXml"; text: bar.player.count > 0 ? I18n.nowPlaying.replaceXml : I18n.nowPlaying.loadXml; enabled: bar.player.canSelectSource; onTriggered: bar.replaceXml() }
        MenuItem { text: I18n.nowPlaying.searchDanmaku; onTriggered: bar.player.searchDanmaku() }
        MenuItem { objectName: "selectCachedDanmaku"; text: I18n.nowPlaying.selectCached; onTriggered: bar.showSources() }
        MenuItem { text: I18n.nowPlaying.retryMatching; visible: bar.player.video; height: visible ? implicitHeight : 0; onTriggered: bar.backend.media.retryMatching() }
        MenuSeparator {}
        MenuItem { objectName: "unloadDanmaku"; text: I18n.nowPlaying.unloadDanmaku; enabled: bar.player.count > 0; onTriggered: bar.player.unloadDanmaku() }
    }
    AppMenu {
        id: playerMenu
        watchingTheme: bar.watchingTheme
        palette: bar.palette
        focus: true
        onOpened: currentIndex = 1
        MenuItem { text: I18n.format(I18n.nowPlaying.currentPlayerFormat, bar.backend.videoOpen.playerName); enabled: false }
        MenuItem { text: I18n.nowPlaying.playerSettings; onTriggered: bar.showSettings() }
    }
    AppMenu {
        id: moreMenu
        watchingTheme: bar.watchingTheme
        palette: bar.palette
        objectName: "nowPlayingMoreMenu"
        focus: true
        onOpened: currentIndex = bar.compactActions && !bar.player.standalone ? 0 : 1
        MenuItem { text: I18n.nowPlaying.playerSettings; visible: bar.compactActions && !bar.player.standalone; height: visible ? implicitHeight : 0; onTriggered: bar.showSettings() }
        MenuItem { text: I18n.nowPlaying.openVideo; onTriggered: bar.openVideo() }
        MenuItem { objectName: "openStandaloneDanmaku"; text: I18n.nowPlaying.openStandalone; onTriggered: bar.openStandalone() }
        MenuSeparator {}
        MenuItem { objectName: "stopPlayback"; text: bar.backend.embeddedVideo ? I18n.nowPlaying.endEmbedded : bar.player.ownsPlayer ? I18n.nowPlaying.endOwnedPlayer : bar.player.standalone ? I18n.nowPlaying.endStandalone : I18n.nowPlaying.endSession; enabled: bar.player.active || bar.player.openingStandalone; onTriggered: bar.player.endPlayback() }
    }
}
