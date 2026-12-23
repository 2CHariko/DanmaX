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
    readonly property bool compactActions: width < Ui.playbackBarCompactWidth
    readonly property bool hasError: player.error.length > 0
    readonly property bool interacting: seekRow.pressed || actions.menuVisible || keyboardFocus
    property bool keyboardFocus: false
    function focusTransport() { keyboardFocus = true; center.focusTransport() }
    function closeMenus() { actions.closeMenus() }
    function prepareHostChange() {
        closeMenus()
        seekRow.cancelDraft()
        keyboardFocus = false
    }
    function time(value) {
        const seconds = Math.max(0, Math.floor(value || 0))
        const rest = String(seconds % 60).padStart(2, "0")
        return seconds >= 3600 ? Math.floor(seconds / 3600) + ":" + String(Math.floor(seconds / 60) % 60).padStart(2, "0") + ":" + rest
            : Math.floor(seconds / 60) + ":" + rest
    }
    Keys.onPressed: function(event) { keyboardFocus = true; presentation.interact(); event.accepted = false }
    // Popup and host changes can synthesize hover exits. Only an explicit
    // pointer interaction or a host change ends keyboard interaction.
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
        NowPlayingSeekRow {
            id: seekRow
            player: bar.player
            watchingTheme: bar.watchingTheme
            formatTime: bar.time
        }
        Label {
            visible: bar.hasError && !textInfo.visible
            Layout.fillWidth: true
            text: bar.player.error
            textFormat: Text.PlainText
            elide: Text.ElideRight
            color: bar.watchingTheme ? Ui.playbackCaution : Ui.errorText
            Accessible.role: Accessible.AlertMessage
            activeFocusOnTab: visible
            ToolTip.visible: activeFocus || errorHover.hovered
            ToolTip.text: text
            HoverHandler { id: errorHover }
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
                    Accessible.description: bar.player.error
                    onClicked: bar.showPlaying()
                    ToolTip.visible: hovered || (visualFocus && bar.hasError)
                    ToolTip.text: bar.hasError ? bar.player.error : bar.player.title
                }
                Label {
                    objectName: "nowPlayingStatus"
                    width: parent.width; visible: bar.hasError || !bar.compactActions
                    text: bar.player.error.length ? bar.player.error : bar.player.status
                    textFormat: Text.PlainText; elide: Text.ElideRight; maximumLineCount: 1
                    color: bar.hasError ? (bar.watchingTheme ? Ui.playbackCaution : Ui.errorText)
                        : (bar.watchingTheme ? Ui.playbackSecondary : Ui.secondaryText)
                    Accessible.role: bar.hasError ? Accessible.AlertMessage : Accessible.StaticText
                    ToolTip.visible: bar.hasError && statusHover.hovered
                    ToolTip.text: text
                    HoverHandler { id: statusHover }
                    font.pixelSize: Ui.captionSize
                }
            }
            NowPlayingTransport {
                id: center
                x: (parent.width - width) / 2
                y: transport.stacked ? 0 : (parent.height - height) / 2
                player: bar.player
                compactActions: bar.compactActions
                watchingTheme: bar.watchingTheme
            }
            NowPlayingActions {
                id: actions
                x: transport.stacked ? (parent.width - width) / 2 : parent.width - width
                y: transport.stacked ? center.height + 8 : (parent.height - height) / 2
                backend: bar.backend
                watchingTheme: bar.watchingTheme
                compactActions: bar.compactActions
                onOpenVideo: bar.openVideo()
                onOpenStandalone: bar.openStandalone()
                onReplaceXml: bar.replaceXml()
                onShowSources: bar.showSources()
                onShowSettings: bar.showSettings()
            }
        }
    }
}
