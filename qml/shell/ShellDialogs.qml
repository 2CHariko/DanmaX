import QtQuick
import "../features/danmaku"
import "../features/playback"
import "../windows"

// One owner for the modal surfaces shared across routes and playback hosts.
Item {
    id: dialogs
    required property QtObject backend
    signal navigate(int page)
    readonly property bool blocksDrop: !!matchingWindow.item?.visible || pickers.choosingPlayer
    function openVideo() { pickers.openVideo() }
    function openStandalone() { pickers.openStandalone() }
    function replaceXml() { pickers.replaceXml() }
    function showSources() { cachedDanmakuDialog.choose() }

    MatchingRecoveryDialog {
        objectName: "mediaMatchingRecoveryDialog"
        allowLocalXml: true
        session: dialogs.backend.media
        onOpenSettings: dialogs.navigate(3)
        onManualSourceLoaded: dialogs.navigate(1)
    }
    Loader {
        id: matchingWindow
        // Defer the independent window and its dialogs until an external task needs them.
        active: false
        sourceComponent: Component {
            MatchingRecoveryWindow {
                backend: dialogs.backend
                onOpenSettings: { dialogs.backend.showMainWindow(); dialogs.navigate(3) }
            }
        }
        Connections {
            target: dialogs.backend.media.automatic.recovery
            function onShowRequested() {
                if (dialogs.backend.embeddedVideo) return
                matchingWindow.active = true
                if (matchingWindow.item) matchingWindow.item.present()
            }
        }
    }
    DanmakuSearchDialog { session: dialogs.backend.standalone; onOpenSettings: dialogs.navigate(3) }
    CachedDanmakuDialog { id: cachedDanmakuDialog; player: dialogs.backend.nowPlaying }
    PlaybackFileDialogs {
        id: pickers
        player: dialogs.backend.nowPlaying
        media: dialogs.backend.media
        videoOpen: dialogs.backend.videoOpen
        onPlayerPageRequested: dialogs.navigate(1)
    }
}
