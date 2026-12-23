import QtQuick
import QtQuick.Controls.FluentWinUI3
import QtQuick.Layouts
import "../../controls/popups"
import "../../i18n"
import "../../theme"

Row {
    id: actions
    required property QtObject player
    required property QtObject presentation
    required property string playerName
    required property bool danmakuVisible
    required property bool embeddedVideo
    required property bool watchingTheme
    required property bool compactActions
    signal setDanmakuVisible(bool value)
    signal retryMatching()
    readonly property bool menuVisible: danmakuMenu.visible || playerFlyout.visible || moreMenu.visible
    signal openVideo()
    signal openStandalone()
    signal replaceXml()
    signal showSources()
    signal showSettings()

    function closeMenus() {
        danmakuMenu.close(); playerFlyout.close(); moreMenu.close()
    }
    component PopupButton: ToolButton {
        required property var panel
        function togglePanel(keyboard) {
            const wasOpen = panel.visible
            actions.closeMenus()
            if (wasOpen) return
            panel.keyboardOpen = keyboard
            panel.open()
        }
        onClicked: togglePanel(false)
        Keys.onPressed: event => {
            if ([Qt.Key_Space, Qt.Key_Return, Qt.Key_Enter, Qt.Key_Down].includes(event.key)) {
                event.accepted = true
                if (!event.isAutoRepeat) togglePanel(true)
            }
        }
        onVisibleChanged: if (!visible && panel) panel.close()
        ToolTip.visible: hovered && !actions.menuVisible
        ToolTip.text: text
        Accessible.name: text
    }

    spacing: 4
    PopupButton {
        id: danmakuButton
        panel: danmakuMenu
        objectName: "nowPlayingDanmaku"
        text: I18n.nowPlaying.danmakuMenuBtn
        icon.source: Ui.icon("comment-multiple", actions.watchingTheme || Ui.dark)
        readonly property color commandColor: Ui.palette.commandColor(enabled, actions.watchingTheme)
        palette.buttonText: commandColor
        icon.color: commandColor
        display: actions.compactActions ? AbstractButton.IconOnly : AbstractButton.TextBesideIcon
        enabled: actions.player.canSelectSource
    }
    PopupButton {
        id: playerButton
        objectName: "nowPlayingPlayer"
        panel: playerFlyout
        text: I18n.nowPlaying.playerMenuBtn
        visible: !actions.player.standalone && !actions.compactActions
    }
    ToolButton {
        objectName: "nowPlayingFullscreen"
        text: actions.presentation.fullscreen ? I18n.nowPlaying.exitFullscreen : I18n.nowPlaying.fullscreen
        visible: actions.presentation.watching
        icon.source: Ui.icon(actions.presentation.fullscreen ? "full-screen-exit" : "full-screen", actions.watchingTheme || Ui.dark)
        display: AbstractButton.IconOnly
        onClicked: actions.presentation.toggleFullscreen("button")
        Accessible.name: text
        ToolTip.visible: hovered
        ToolTip.text: I18n.format(I18n.nowPlaying.fullscreenTooltipFormat, text)
    }
    PopupButton {
        id: moreButton
        panel: moreMenu
        objectName: "nowPlayingMore"
        text: I18n.nowPlaying.moreMenuBtn
        icon.source: Ui.icon("more-horizontal", actions.watchingTheme || Ui.dark)
        display: actions.compactActions ? AbstractButton.IconOnly : AbstractButton.TextBesideIcon
    }
    AppMenu {
        id: danmakuMenu
        anchorItem: danmakuButton
        parent: anchorItem
        watchingTheme: actions.watchingTheme
        palette: actions.palette
        objectName: "nowPlayingDanmakuMenu"
        focus: true
        headerText: I18n.format(I18n.nowPlaying.currentSourceFormat, actions.player.source.length ? actions.player.source : I18n.nowPlaying.noSource)
        AppMenuItem {
            objectName: "nowPlayingVisibility"
            text: I18n.nowPlaying.showDanmaku
            checkable: true
            checked: actions.danmakuVisible
            onTriggered: actions.setDanmakuVisible(checked)
        }
        AppMenuItem {
            objectName: "loadCurrentXml"
            text: actions.player.count > 0 ? I18n.nowPlaying.replaceXml : I18n.nowPlaying.loadXml
            enabled: actions.player.canSelectSource
            onTriggered: actions.replaceXml()
        }
        AppMenuItem {
            text: I18n.nowPlaying.searchDanmaku
            onTriggered: actions.player.searchDanmaku()
        }
        AppMenuItem {
            objectName: "selectCachedDanmaku"
            text: I18n.nowPlaying.selectCached
            onTriggered: actions.showSources()
        }
        AppMenuItem {
            text: I18n.nowPlaying.retryMatching
            visible: actions.player.video
            height: visible ? implicitHeight : 0
            onTriggered: actions.retryMatching()
        }
        AppMenuSeparator { watchingTheme: actions.watchingTheme }
        AppMenuItem {
            objectName: "unloadDanmaku"
            text: I18n.nowPlaying.unloadDanmaku
            enabled: actions.player.count > 0
            onTriggered: actions.player.unloadDanmaku()
        }
    }
    AppFlyout {
        id: playerFlyout
        objectName: "nowPlayingPlayerFlyout"
        anchorItem: playerButton
        watchingTheme: actions.watchingTheme
        palette: actions.palette
        onOpened: if (keyboardOpen) playerSettings.forceActiveFocus(Qt.TabFocusReason)
        body: ColumnLayout {
            width: parent ? parent.width : implicitWidth
            spacing: 4
            Label {
                text: I18n.nowPlaying.currentPlayer
                font.pixelSize: Ui.layout.captionSize
                color: actions.watchingTheme ? Ui.palette.playbackSecondary : Ui.palette.secondaryText
            }
            Label {
                Layout.fillWidth: true
                text: actions.playerName
                textFormat: Text.PlainText
                font.pixelSize: Ui.layout.bodySize
                font.weight: Font.DemiBold
                elide: Text.ElideRight
                color: actions.watchingTheme ? Ui.palette.playbackText : Ui.palette.textColor
            }
            Button {
                id: playerSettings
                objectName: "nowPlayingPlayerSettings"
                onActiveFocusChanged: if (activeFocus) Qt.callLater(playerFlyout.reveal, playerSettings)
                Layout.topMargin: 8
                Layout.alignment: Qt.AlignRight
                text: I18n.nowPlaying.playerSettings
                onClicked: {
                    playerFlyout.close()
                    actions.showSettings()
                }
            }
        }
    }
    AppMenu {
        id: moreMenu
        anchorItem: moreButton
        parent: anchorItem
        watchingTheme: actions.watchingTheme
        palette: actions.palette
        objectName: "nowPlayingMoreMenu"
        focus: true
        AppMenuItem {
            text: I18n.nowPlaying.playerSettings
            visible: actions.compactActions && !actions.player.standalone
            height: visible ? implicitHeight : 0
            onTriggered: actions.showSettings()
        }
        AppMenuItem {
            text: I18n.nowPlaying.openVideo
            onTriggered: actions.openVideo()
        }
        AppMenuItem {
            objectName: "openStandaloneDanmaku"
            text: I18n.nowPlaying.openStandalone
            onTriggered: actions.openStandalone()
        }
        AppMenuSeparator { watchingTheme: actions.watchingTheme }
        AppMenuItem {
            objectName: "stopPlayback"
            text: actions.embeddedVideo ? I18n.nowPlaying.endEmbedded : actions.player.ownsPlayer ? I18n.nowPlaying.endOwnedPlayer : actions.player.standalone ? I18n.nowPlaying.endStandalone : I18n.nowPlaying.endSession
            enabled: actions.player.active || actions.player.openingStandalone
            onTriggered: actions.player.endPlayback()
        }
    }
}
