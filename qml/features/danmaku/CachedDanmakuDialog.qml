import QtQuick
import QtQuick.Controls.FluentWinUI3
import QtQuick.Layouts
import "../../controls/popups"
import "../../controls/scrolling"
import "../../i18n"
import "../../theme"

AppDialog {
    popupType: Ui.embeddedVideoActive ? Popup.Window : Popup.Item
    id: dialog
    objectName: "cachedDanmakuDialog"
    required property QtObject player
    property QtObject media: null
    property double task: -1
    title: I18n.matching.cachedDialogTitle
    width: parent ? Math.min(parent.width - 24, 720 * Ui.textScale) : 720
    height: parent ? Math.min(parent.height - 24, 560 * Ui.textScale) : 560
    function choose() {
        const target = player.sourceSession
        if (!target || !target.canSelectSource) return
        media = target
        task = media.taskId
        media.library.refreshCache()
        open()
    }
    leftPadding: Ui.scroll.inset(verticalBar.implicitWidth, padding)
    rightPadding: leftPadding
    topPadding: leftPadding
    bottomPadding: leftPadding
    footer: DialogButtonBox {
        alignment: Qt.AlignRight
        Button {
            objectName: "closeCachedDanmaku"
            text: I18n.common.close
            DialogButtonBox.buttonRole: DialogButtonBox.RejectRole
        }
    }
    onClosed: if (media && media.taskId === task) media.library.cancel()
    Connections {
        target: dialog.media
        function onStateChanged() { if (dialog.visible && (!dialog.media || !dialog.media.active || dialog.media.taskId !== dialog.task)) dialog.close() }
        function onSourceCommitted() { if (dialog.visible && dialog.media.taskId === dialog.task) dialog.close() }
    }
    contentItem: ScrollView {
        id: scroll
        objectName: "cachedDialogScroll"
        clip: true
        contentWidth: availableWidth
        ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
        ScrollBar.vertical: AppScrollBar {
            id: verticalBar
            objectName: "cachedDialogVerticalScrollBar"
            viewport: scroll
            scrollTarget: scroll.contentItem
            wheelRegion: scroll.parent
            wheelBottom: dialog.footer.y
            Accessible.name: I18n.matching.cachedDialogScrollAccessible
        }
        CachedDanmakuPane {
            width: scroll.availableWidth
            library: dialog.media ? dialog.media.library : dialog.player.sourceSession.library
            selectionAllowed: dialog.media && dialog.media.canSelectSource && dialog.media.taskId === dialog.task
            onLoadRequested: key => dialog.media.loadCached(key)
        }
    }
}
