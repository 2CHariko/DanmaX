import QtQuick
import QtQuick.Controls.FluentWinUI3
import QtQuick.Layouts
import "../../theme"

Item {
    id: root
    objectName: "danmakuToolbar"
    required property QtObject backend
    property bool presentationAllowed: false
    // Disable input together with presentation, including held controls.
    enabled: presentationAllowed
    property bool pinned: false
    property bool autoExpanded: false
    property real maximumWidth: 1920
    readonly property bool popoverOpen: opacityPopup.visible || seekPopup.visible
    readonly property bool isHovered: backend.toolbarPointer.hovered
    readonly property bool interactionHeld: opacityPopup.interactionHeld || seekPopup.interactionHeld
        || contentLayout.buttonHeld
    readonly property bool expanded: presentationAllowed && (pinned || autoExpanded || isHovered || interactionHeld)
    readonly property bool transitionRunning: slideAnimation.running || fadeAnimation.running

    // 暴露所需的实际内容尺寸给宿主微型窗口
    readonly property real activationWidth: barCard.width
    readonly property int targetWidth: Math.max(barCard.width,
        seekPopup.visible ? seekPopup.width : opacityPopup.visible ? opacityPopup.width : 0) + 12
    readonly property int targetHeight: 4 + barCard.height +
        (seekPopup.visible ? seekPopup.height + 8 : opacityPopup.visible ? opacityPopup.height + 8 : 4)

    anchors.fill: parent

    function formatTime(value) {
        const seconds = Math.max(0, Math.floor(value || 0))
        const minutes = Math.floor(seconds / 60)
        return (seconds >= 3600 ? Math.floor(minutes / 60) + ":" + String(minutes % 60).padStart(2, "0")
                               : String(minutes).padStart(2, "0")) + ":" + String(seconds % 60).padStart(2, "0")
    }
    function seekStandalone(target) {
        const clamped = Math.max(0, Math.min(backend.duration, target))
        if (backend.nowPlaying.standalone) backend.nowPlaying.seek(clamped)
        else backend.seek(clamped)
    }
    function closePopovers() {
        seekPopup.cancelDraft()
        seekPopup.visible = false
        opacityPopup.visible = false
    }

    // All interaction changes use one exit policy, including pinned popovers.
    function updateCollapse() {
        collapseTimer.stop()
        if (!presentationAllowed) {
            autoExpanded = false
            closePopovers()
            return
        }
        if (isHovered) autoExpanded = true
        if (isHovered || interactionHeld) return
        if (popoverOpen || (!pinned && autoExpanded)) collapseTimer.start()
    }
    onPresentationAllowedChanged: updateCollapse()
    onIsHoveredChanged: updateCollapse()
    onInteractionHeldChanged: updateCollapse()
    onPinnedChanged: updateCollapse()
    onPopoverOpenChanged: updateCollapse()
    onAutoExpandedChanged: updateCollapse()

    Timer {
        id: collapseTimer
        interval: 1000 // 鼠标离开后 1 秒平滑自动收起
        repeat: false
        onTriggered: {
            if (!root.presentationAllowed || root.isHovered || root.interactionHeld) return
            root.closePopovers()
            if (!root.pinned) root.autoExpanded = false
            root.updateCollapse()
        }
    }

    // 主工具栏底板（WinUI 3 标准自然微圆角 8px，100% 实体面板色，高 42px）
    Rectangle {
        id: barCard
        anchors.top: parent.top
        anchors.topMargin: root.expanded ? 4 : -height - 8
        anchors.horizontalCenter: parent.horizontalCenter
        width: Math.min(contentLayout.naturalWidth + 20, Math.max(0, root.maximumWidth - 12))
        height: contentLayout.height + 8
        radius: Ui.layout.overlayRadius
        opacity: root.expanded ? 1.0 : 0.0

        color: Ui.palette.solidSurface
        border.width: 1
        border.color: Ui.palette.cardBorder

        Behavior on anchors.topMargin {
            enabled: Ui.motionEnabled
            NumberAnimation { id: slideAnimation; duration: Ui.motion.toolbarSlideDuration; easing.type: Easing.OutCubic }
        }
        Behavior on opacity {
            enabled: Ui.motionEnabled
            NumberAnimation { id: fadeAnimation; duration: Ui.motion.toolbarFadeDuration }
        }

        ToolbarActions {
            id: contentLayout
            settings: root.backend.settings
            playing: root.backend.playing
            completed: root.backend.completed
            manualMode: root.backend.manualMode
            embeddedVideo: root.backend.embeddedVideo
            ownsPlayer: root.backend.nowPlaying.ownsPlayer
            danmakuVisible: root.backend.danmakuVisible
            position: root.backend.position
            onTogglePlayback: {
                if (root.backend.nowPlaying.standalone) root.backend.nowPlaying.togglePlayback()
                else root.backend.togglePause()
            }
            onEndPlayback: {
                if (root.backend.nowPlaying.active) root.backend.nowPlaying.endPlayback()
                else root.backend.stop()
            }
            onToggleDanmaku: root.backend.danmakuVisible = !root.backend.danmakuVisible
            onStepTimeOffset: delta => root.backend.stepTimeOffset(delta)
            onStepFontSize: delta => root.backend.stepFontSize(delta)
            onClearActiveDanmaku: root.backend.clearActiveDanmaku()
            onShowMainWindow: root.backend.showMainWindow()
            pinned: root.pinned
            tipsEnabled: root.expanded && !root.popoverOpen && !root.interactionHeld
            formatTime: root.formatTime
            onSeekStandalone: target => root.seekStandalone(target)
            onTogglePin: root.pinned = !root.pinned
            onToggleSeek: {
                const open = !seekPopup.visible
                root.closePopovers()
                seekPopup.visible = open
            }
            onToggleOpacity: {
                const open = !opacityPopup.visible
                root.closePopovers()
                opacityPopup.visible = open
            }
        }
    }

    ToolbarOpacityPopup {
        id: opacityPopup
        anchors.top: barCard.bottom
        settings: root.backend.settings
        maximumWidth: root.maximumWidth
    }

    ToolbarSeekPopup {
        id: seekPopup
        anchors.top: barCard.bottom
        position: root.backend.position
        duration: root.backend.duration
        maximumWidth: root.maximumWidth
        presentationAllowed: root.presentationAllowed
        formatTime: root.formatTime
        onSeekRequested: target => root.seekStandalone(target)
    }
}
