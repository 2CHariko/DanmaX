import QtQuick
import QtQuick.Controls.FluentWinUI3
import QtQuick.Layouts
import "../../i18n"
import "../../theme"

RowLayout {
    id: row
    required property QtObject player
    required property bool watchingTheme
    required property var formatTime
    readonly property bool pressed: progress.pressed
    readonly property double contextId: player.contextId
    onContextIdChanged: cancelDraft()

    function cancelDraft() {
        progress.pendingCommit = false
        progress.hasMovement = false
        progress.draftActive = false
    }

    Layout.fillWidth: true
    Label {
        text: row.formatTime(progress.pressed ? progress.draftValue : row.player.seekPreviewPosition)
        color: row.watchingTheme ? Ui.palette.playbackSecondary : Ui.palette.secondaryText
        Accessible.name: I18n.format(I18n.nowPlaying.positionAccessibleFormat, text)
    }
    Slider {
        id: progress
        objectName: "nowPlayingSeek"
        Layout.fillWidth: true
        enabled: row.player.canSeek
        opacity: enabled ? 1.0 : 0.45
        from: 0; to: Math.max(1, row.player.duration)
        Binding on value { value: row.player.seekPreviewPosition; when: !progress.pressed }
        Accessible.name: enabled ? I18n.nowPlaying.seekAccessible : I18n.nowPlaying.seekReadOnlyAccessible
        property bool hasMovement: false
        property bool pendingCommit: false
        property real draftValue: value
        // Only commit a pointer draft to the host and task where it began.
        property bool draftActive: false
        onMoved: {
            if (!enabled || (pressed && !draftActive)) return
            draftValue = value
            if (pressed) hasMovement = true
            else row.player.seek(draftValue)
        }
        onPressedChanged: {
            if (pressed) {
                row.cancelDraft()
                draftActive = enabled
                draftValue = value
                return
            }
            pendingCommit = hasMovement && draftActive && enabled
            draftActive = false
            hasMovement = false
            // Reparenting can release the grab before the host change signal.
            // Allow that signal to cancel the release in the same event turn.
            if (pendingCommit) Qt.callLater(commitRelease)
        }
        function commitRelease() {
            if (!pendingCommit) return
            pendingCommit = false
            if (enabled && !pressed) row.player.seek(draftValue)
        }
        onEnabledChanged: if (!enabled) row.cancelDraft()
        ToolTip.visible: hovered && !enabled
        ToolTip.text: I18n.nowPlaying.seekUnsupportedTooltip
    }
    Label {
        text: row.formatTime(row.player.duration)
        color: row.watchingTheme ? Ui.palette.playbackSecondary : Ui.palette.secondaryText
        Accessible.name: I18n.format(I18n.nowPlaying.durationAccessibleFormat, text)
    }
}
