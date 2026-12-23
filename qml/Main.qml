import QtQuick
import QtQuick.Controls.FluentWinUI3
import QtQuick.Layouts
import QWindowKit 1.0
import "components"
import "pages"
import "theme"
import "i18n"

ApplicationWindow {
    id: root
    required property QtObject backend
    property QtObject backdrop: null
    Binding { target: Ui; property: "embeddedVideoActive"; value: root.backend.embeddedVideo }
    Binding { target: root.backdrop; property: "compatibilityOpaque"; value: root.backend.videoViewport.active; when: root.backdrop !== null }
    Binding { target: Ui; property: "micaActive"; value: root.backdrop ? root.backdrop.effectiveMica : false }
    Binding { target: Ui; property: "systemAnimationsEnabled"; value: root.backend.uiPreferences.animationsEnabled }
    Binding { target: Ui; property: "autoHideScrollBars"; value: root.backend.uiPreferences.autoHideScrollBars }
    Binding { target: Ui; property: "transparencyEnabled"; value: root.backend.uiPreferences.transparencyEnabled }
    property alias selectedPage: pages.selectedPage
    readonly property bool navigationRunning: pages.transitionRunning || navPane.indicatorMoving
    readonly property bool navigationMotion: visible && visibility !== Window.Minimized
        && Ui.motionEnabled && !watching && !(backend.embeddedVideo && (selectedPage === 1 || pages.currentIndex === 1))
    property alias lastBrowsePage: pages.lastBrowsePage
    readonly property QtObject presentation: backend.presentation
    readonly property bool watching: presentation.watching
    onSelectedPageChanged: nowPlayingBar.closeMenus()
    Binding { target: root.presentation; property: "watching"; value: root.backend.embeddedVideo && root.selectedPage === 1 }
    Binding { target: root.presentation; property: "playing"; value: root.backend.nowPlaying.playing }
    Binding { target: root.presentation; property: "blocked"; value: root.backend.nowPlaying.busy || root.backend.nowPlaying.completed || root.backend.nowPlaying.seekPending || root.backend.nowPlaying.error.length > 0 || root.backend.videoViewport.releaseStatus.length > 0 || nowPlayingBar.interacting }
    Connections {
        target: root.presentation
        function onAboutToChangeHost() { nowPlayingBar.prepareHostChange() }
        function onKeyboardControlsRequested() { fullscreenControls.requestActivate(); nowPlayingBar.focusTransport() }
        function onPointerInteraction() { nowPlayingBar.keyboardFocus = false }
        function onKeyboardInteraction() { nowPlayingBar.keyboardFocus = true }
    }
    readonly property string currentPageName: pages.pageName
    readonly property bool compact: width < Ui.expandedNavigationWidth
    readonly property real pageContentInset: pages.contentInset
    visible: false
    width: 1080; height: 760
    readonly property QtObject sizingScreen: backend.screenForName(screen ? screen.name : "")
    readonly property rect sizingWorkArea: sizingScreen ? sizingScreen.availableGeometry : Qt.rect(0, 0, 832, 632)
    minimumWidth: Math.min(800, Math.max(1, sizingWorkArea.width - 32))
    minimumHeight: Math.min(600, Math.max(1, sizingWorkArea.height - 32))
    title: I18n.nav.appTitle
    WindowAgent { id: windowAgent }
    function syncTheme() {
        windowAgent.setWindowAttribute("dark-mode", Ui.dark)
        windowAgent.setWindowAttribute("mica", Ui.micaActive)
    }
    Connections {
        target: Ui
        function onDarkChanged() { root.syncTheme() }
        function onMicaActiveChanged() { root.syncTheme() }
    }
    Connections {
        target: root.backend
        function onCloseReady() { root.close() }
        function onRequestShowMainWindow() {
            root.visible = true
            if (root.visibility === Window.Minimized) root.showNormal()
            root.raise()
            root.requestActivate()
        }
    }
    // Keep the swapchain alpha-capable across live material preference changes.
    color: root.backdrop && root.backdrop.compatibilityOpaque ? Ui.windowSurface : "transparent"
    background: Rectangle {
        color: root.watching ? Ui.playbackSurface : Ui.windowSurface
    }
    function navigate(page) { pages.navigate(page) }

    Item {
        id: mainScene
        readonly property bool popupBackdropRoot: true
        objectName: "mainScene"
        anchors.fill: parent
        Rectangle {
            anchors.fill: workspace
            visible: !root.watching
            anchors.leftMargin: (root.compact ? Ui.navigationCompactWidth : Ui.navigationExpandedWidth) + 1
            color: Ui.contentAreaSurface
        }
    RowLayout {
        id: workspace
        objectName: "mainWorkspace"
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.bottomMargin: root.presentation.fullscreen ? 0 : nowPlayingBar.height
        spacing: 0

        // 1. 常驻侧边栏：宽屏展开，窄屏自动缩小为图标模式（最小宽度下始终显示图标）
        Item {
            objectName: "mainNavigation"
            visible: !root.watching
            Layout.preferredWidth: root.compact ? Ui.navigationCompactWidth : Ui.navigationExpandedWidth
            Layout.minimumWidth: Layout.preferredWidth
            Layout.maximumWidth: Layout.preferredWidth
            Layout.fillHeight: true

            NavigationPane {
                id: navPane
                anchors.fill: parent
                anchors.topMargin: 0
                anchors.bottomMargin: 12
                anchors.leftMargin: root.compact ? 4 : 8
                anchors.rightMargin: root.compact ? 4 : 8
                compact: root.compact
                selected: root.selectedPage
                motionEnabled: root.navigationMotion
                showBrandHeader: true
                onStartSystemMove: root.startSystemMove()
                onToggleMaximized: {
                    if (root.visibility === Window.Maximized) root.showNormal()
                    else root.showMaximized()
                }
                onNavigate: page => root.navigate(page)
            }
        }

        // 2. 左侧导航与右侧内容的分隔线
        Rectangle {
            visible: !root.watching
            Layout.fillHeight: true
            Layout.preferredWidth: 1
            color: Ui.cardBorder
        }

        // 3. 右侧主内容区域
        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0

            // 顶部沉浸式标题栏（拖拽区域与控制按钮）
            Item {
                id: titleBar
                objectName: "mainTitleBar"
                visible: !root.presentation.fullscreen
                Rectangle { anchors.fill: parent; visible: root.watching; color: Ui.playbackSurface }
                ToolButton {
                    id: watchingBack
                    objectName: "watchingBack"
                    visible: root.watching
                    anchors.left: parent.left; anchors.leftMargin: 8; anchors.verticalCenter: parent.verticalCenter
                    text: I18n.window.back; icon.source: Ui.icon("chevron-left", true)
                    palette.buttonText: Ui.playbackText; palette.button: Ui.playbackSurface
                    Accessible.name: I18n.window.backAccessible
                    onClicked: root.navigate(root.lastBrowsePage)
                }
                Layout.fillWidth: true
                // Keep every page heading aligned with the homepage search layout.
                Layout.preferredHeight: Math.max(44, homeSearch.height + 2 * Ui.titleBarVerticalPadding)
                Layout.minimumHeight: Layout.preferredHeight

                Item {
                    id: searchHost
                    anchors.left: parent.left
                    anchors.leftMargin: root.pageContentInset
                    anchors.right: captionButtons.left
                    anchors.rightMargin: 48
                    height: parent.height
                    AnimeSearchField {
                        id: homeSearch
                        metadata: root.backend.metadata
                        visible: root.selectedPage === 0
                        anchors.centerIn: parent
                        width: Math.max(0, Math.min(440, parent.width))
                        onFirstResultRequested: pages.focusFirstSearchResult()
                        onSubmitted: pages.resetHomeScroll()
                    }
                }

                WindowCaptionButtons {
                    id: captionButtons
                    objectName: "mainCaptionButtons"
                    watchingTheme: root.watching
                    anchors.right: parent.right
                    anchors.top: parent.top
                }
            }

            // 内容与错误横幅容器
            ColumnLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.leftMargin: 0
                Layout.rightMargin: 0
                Layout.bottomMargin: 0
                Layout.topMargin: root.watching ? 0 : Ui.pageHeaderGap
                spacing: 12

            RowLayout {
                id: errorBanner
                objectName: "errorBanner"
                readonly property bool general: root.backend.error.length > 0 && root.backend.error !== root.backend.media.error
                readonly property QtObject settings: root.backend.settings
                readonly property string message: general ? root.backend.error : settings.error
                visible: message.length > 0
                Layout.fillWidth: true
                Layout.leftMargin: root.pageContentInset
                Layout.rightMargin: root.pageContentInset
                Label {
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    color: root.watching ? Ui.playbackText : Ui.textColor
                    textFormat: Text.PlainText
                    text: errorBanner.message
                    Accessible.role: Accessible.AlertMessage
                    Accessible.name: I18n.common.errorPrefix + text
                }
                Button {
                    objectName: "errorBannerAction"
                    text: errorBanner.general || errorBanner.settings.inputRejected ? I18n.common.close
                        : errorBanner.settings.backupRequired ? I18n.common.backupAndSave : I18n.common.retrySave
                    onClicked: {
                        if (errorBanner.general) root.backend.clearError()
                        else if (errorBanner.settings.inputRejected) errorBanner.settings.dismissInputError()
                        else errorBanner.settings.retrySave()
                    }
                }
            }

            // 主页面堆栈
            Item {
                Layout.fillWidth: true
                Layout.fillHeight: true

                clip: true
                MainPageStack {
                    id: pages
                    motionEnabled: root.navigationMotion
                    anchors.fill: parent
                    backend: root.backend
                    backdrop: root.backdrop
                    searchField: homeSearch
                    onOpenVideo: pickers.openVideo()
                    onOpenStandalone: pickers.openStandalone()
                }
                // Keep the outgoing page visible, but do not let clicks reach its controls.
                MouseArea {
                    anchors.fill: parent
                    visible: pages.exiting
                    acceptedButtons: Qt.AllButtons
                    onWheel: event => event.accepted = true
                }
            }
            }
        }
    }
        NowPlayingBar {
            id: nowPlayingBar
            parent: root.presentation.fullscreen ? fullscreenControls.contentItem : mainScene
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            backend: root.backend
            onOpenVideo: pickers.openVideo()
            onOpenStandalone: pickers.openStandalone()
            onReplaceXml: pickers.replaceXml()
            onShowSources: cachedDanmakuDialog.choose()
            onShowSettings: root.navigate(3)
            onShowPlaying: root.navigate(1)
        }
    }

    Window {
        id: fullscreenControls
        objectName: "fullscreenControlsWindow"
        transientParent: root
        flags: Qt.Tool | Qt.FramelessWindowHint
        color: Ui.playbackSurface
        width: root.width
        height: nowPlayingBar.implicitHeight
        visible: false
    }

    VideoDropOverlay {
        id: dropFeedback
        anchors.fill: parent
        z: 10
        backend: root.backend
        backgroundSource: mainScene
        paintFeedback: !root.backend.embeddedVideo
        // This is a sibling of the captured UI, outside the popup overlay.
        enabled: root.visible && root.visibility !== Window.Minimized
            // The shared tooltip can open during a resize. Its popup item is
            // passive, while menus and dialogs must still block file drops.
            && !root.Overlay.overlay.children.some(item => item.visible
                && item !== dropFeedback.ToolTip.toolTip.contentItem?.parent)
            && !(matchingWindow.item && matchingWindow.item.visible)
            && !pickers.choosingPlayer
    }

    Window {
        id: embeddedDropWindow
        transientParent: root
        flags: Qt.FramelessWindowHint | Qt.Tool | Qt.WindowTransparentForInput | Qt.WindowDoesNotAcceptFocus
        color: "transparent"
        x: root.x; y: root.y; width: root.width; height: root.height
        visible: root.backend.embeddedVideo && root.visible && root.visibility !== Window.Minimized
            && (dropFeedback.dragActive || root.backend.videoViewport.dragging)
        VideoDropOverlay {
            anchors.fill: parent
            backend: root.backend
            backgroundSource: mainScene
            opaqueFeedback: true
            presentationOnly: true
            engaged: dropFeedback.dragActive || root.backend.videoViewport.dragging
            fileName: root.backend.videoViewport.dragging ? root.backend.videoViewport.dragName : dropFeedback.fileName
        }
    }

    MatchingRecoveryDialog {
        objectName: "mediaMatchingRecoveryDialog"
        allowLocalXml: true
        backend: root.backend.media
        onOpenSettings: root.navigate(3)
        onManualSourceLoaded: root.navigate(1)
    }
    Loader {
        id: matchingWindow
        // Defer the independent window and its dialogs until an external task needs them.
        active: false
        sourceComponent: Component {
            MatchingRecoveryWindow {
                backend: root.backend
                onOpenSettings: { root.backend.showMainWindow(); root.navigate(3) }
            }
        }
        Connections {
            target: root.backend.media.automatic.recovery
            function onShowRequested() {
                if (root.backend.embeddedVideo) return
                matchingWindow.active = true
                if (matchingWindow.item) matchingWindow.item.present()
            }
        }
    }
    DanmakuSearchDialog { backend: root.backend.standalone; onOpenSettings: root.navigate(3) }
    CachedDanmakuDialog { id: cachedDanmakuDialog; player: root.backend.nowPlaying }
    PlaybackFileDialogs {
        id: pickers
        backend: root.backend
        onPlayerPageRequested: root.navigate(1)
    }
    OverlayWindow { id: overlay; backend: root.backend; visible: root.backend.overlayVisible }
    ToolbarWindow { id: toolbarWindow; backend: root.backend; overlayWindow: overlay }
    Component.onCompleted: {
        windowAgent.setup(root)
        windowAgent.setTitleBar(titleBar)
        windowAgent.setSystemButton(WindowAgent.Minimize, captionButtons.minBtn)
        windowAgent.setSystemButton(WindowAgent.Maximize, captionButtons.maxBtn)
        windowAgent.setSystemButton(WindowAgent.Close, captionButtons.closeBtn)
        windowAgent.setHitTestVisible(navPane, true)
        windowAgent.setHitTestVisible(homeSearch, true)
        windowAgent.setHitTestVisible(watchingBack, true)
        root.syncTheme()
        root.backend.attach(overlay.renderer, overlay, toolbarWindow, root)
        root.presentation.attach(root, fullscreenControls, overlay)
    }
    onClosing: function(event) { if (!root.backend.requestClose()) event.accepted = false }
}
