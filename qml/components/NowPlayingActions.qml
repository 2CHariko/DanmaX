import QtQuick
import QtQuick.Controls.FluentWinUI3
import QtQuick.Layouts
import "../theme"
import "../i18n"

Row {
    id: actions
    required property QtObject backend
    required property bool watchingTheme
    required property bool compactActions
    readonly property QtObject player: backend.nowPlaying
    readonly property QtObject presentation: backend.presentation
    readonly property bool menuVisible: danmakuMenu.visible || playerMenu.visible || moreMenu.visible
    signal openVideo()
    signal openStandalone()
    signal replaceXml()
    signal showSources()
    signal showSettings()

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

    spacing: 4
    ToolButton {
        id: danmakuButton
        objectName: "nowPlayingDanmaku"
        text: I18n.nowPlaying.danmakuMenuBtn
        icon.source: Ui.icon("logs", actions.watchingTheme || Ui.dark)
        display: actions.compactActions ? AbstractButton.IconOnly : AbstractButton.TextBesideIcon
        enabled: actions.player.canSelectSource
        onClicked: actions.openAnchoredMenu(danmakuMenu, danmakuButton)
        ToolTip.visible: hovered
        ToolTip.text: text
        Accessible.name: text
    }
    ToolButton {
        id: playerButton
        text: I18n.nowPlaying.playerMenuBtn
        visible: !actions.player.standalone && !actions.compactActions
        onClicked: actions.openAnchoredMenu(playerMenu, playerButton)
        ToolTip.visible: hovered
        ToolTip.text: text
        Accessible.name: text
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
    ToolButton {
        id: moreButton
        objectName: "nowPlayingMore"
        text: I18n.nowPlaying.moreMenuBtn
        icon.source: Ui.icon("chevron-down", actions.watchingTheme || Ui.dark)
        display: actions.compactActions ? AbstractButton.IconOnly : AbstractButton.TextBesideIcon
        onClicked: actions.openAnchoredMenu(moreMenu, moreButton)
        ToolTip.visible: hovered
        ToolTip.text: text
        Accessible.name: text
    }
    AppMenu {
        id: danmakuMenu
        watchingTheme: actions.watchingTheme
        palette: actions.palette
        objectName: "nowPlayingDanmakuMenu"
        focus: true
        onOpened: currentIndex = 1
        MenuItem {
            text: I18n.format(I18n.nowPlaying.currentSourceFormat, actions.player.source.length ? actions.player.source : I18n.nowPlaying.noSource)
            enabled: false
        }
        MenuItem {
            objectName: "nowPlayingVisibility"
            text: I18n.nowPlaying.showDanmaku
            checkable: true
            checked: actions.backend.danmakuVisible
            onTriggered: actions.backend.danmakuVisible = checked
        }
        MenuItem {
            objectName: "loadCurrentXml"
            text: actions.player.count > 0 ? I18n.nowPlaying.replaceXml : I18n.nowPlaying.loadXml
            enabled: actions.player.canSelectSource
            onTriggered: actions.replaceXml()
        }
        MenuItem {
            text: I18n.nowPlaying.searchDanmaku
            onTriggered: actions.player.searchDanmaku()
        }
        MenuItem {
            objectName: "selectCachedDanmaku"
            text: I18n.nowPlaying.selectCached
            onTriggered: actions.showSources()
        }
        MenuItem {
            text: I18n.nowPlaying.retryMatching
            visible: actions.player.video
            height: visible ? implicitHeight : 0
            onTriggered: actions.backend.media.retryMatching()
        }
        MenuSeparator {}
        MenuItem {
            objectName: "unloadDanmaku"
            text: I18n.nowPlaying.unloadDanmaku
            enabled: actions.player.count > 0
            onTriggered: actions.player.unloadDanmaku()
        }
    }
    AppMenu {
        id: playerMenu
        watchingTheme: actions.watchingTheme
        palette: actions.palette
        focus: true
        onOpened: currentIndex = 1
        MenuItem {
            text: I18n.format(I18n.nowPlaying.currentPlayerFormat, actions.backend.videoOpen.playerName)
            enabled: false
        }
        MenuItem {
            text: I18n.nowPlaying.playerSettings
            onTriggered: actions.showSettings()
        }
    }
    AppMenu {
        id: moreMenu
        watchingTheme: actions.watchingTheme
        palette: actions.palette
        objectName: "nowPlayingMoreMenu"
        focus: true
        onOpened: currentIndex = actions.compactActions && !actions.player.standalone ? 0 : 1
        MenuItem {
            text: I18n.nowPlaying.playerSettings
            visible: actions.compactActions && !actions.player.standalone
            height: visible ? implicitHeight : 0
            onTriggered: actions.showSettings()
        }
        MenuItem {
            text: I18n.nowPlaying.openVideo
            onTriggered: actions.openVideo()
        }
        MenuItem {
            objectName: "openStandaloneDanmaku"
            text: I18n.nowPlaying.openStandalone
            onTriggered: actions.openStandalone()
        }
        MenuSeparator {}
        MenuItem {
            objectName: "stopPlayback"
            text: actions.backend.embeddedVideo ? I18n.nowPlaying.endEmbedded : actions.player.ownsPlayer ? I18n.nowPlaying.endOwnedPlayer : actions.player.standalone ? I18n.nowPlaying.endStandalone : I18n.nowPlaying.endSession
            enabled: actions.player.active || actions.player.openingStandalone
            onTriggered: actions.player.endPlayback()
        }
    }
}
