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
    objectName: "standaloneDanmakuSearchDialog"
    required property QtObject session
    property double task: -1
    signal openSettings()
    title: I18n.matching.standaloneSearchTitle
    width: parent ? Math.min(parent.width - 24, 720 * Ui.textScale) : 720
    height: parent ? Math.min(parent.height - 24, 640 * Ui.textScale) : 640
    leftPadding: Ui.scroll.inset(verticalBar.implicitWidth, padding)
    rightPadding: leftPadding
    topPadding: leftPadding
    bottomPadding: leftPadding
    function cancel() { if (session.taskId === task) session.library.cancel(); close() }
    onRejected: cancel()
    onOpened: if (!searchPane.focusSearch()) cancelButton.forceActiveFocus()
    footer: DialogButtonBox {
        alignment: Qt.AlignRight
        Button { id: cancelButton; objectName: "cancelStandaloneSearch"; text: I18n.common.cancel; DialogButtonBox.buttonRole: DialogButtonBox.RejectRole }
    }
    Connections {
        target: dialog.session
        function onRequestOnlineDanmakuSearch() {
            if (!dialog.session.active) return
            dialog.task = dialog.session.taskId
            dialog.open()
        }
        function onStateChanged() { if (dialog.visible && (!dialog.session.active || dialog.session.taskId !== dialog.task)) dialog.close() }
        function onSourceCommitted() { if (dialog.visible) dialog.close() }
    }
    contentItem: ScrollView {
        id: scroll
        readonly property bool popupBackdropRoot: true
        objectName: "standaloneSearchScroll"
        clip: true
        contentWidth: availableWidth
        ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
        ScrollBar.vertical: AppScrollBar {
            id: verticalBar
            objectName: "standaloneSearchVerticalScrollBar"
            viewport: scroll
            scrollTarget: scroll.contentItem
            wheelRegion: scroll.parent
            wheelBottom: dialog.footer.y
            Accessible.name: I18n.matching.standaloneSearchScrollAccessible
        }
        OnlineDanmakuPane {
            id: searchPane
            width: scroll.availableWidth
            library: dialog.session.library
            loadActionText: I18n.matching.loadStandaloneBtn
            onCancelled: dialog.cancel()
            onOpenSettings: { dialog.cancel(); dialog.openSettings() }
        }
    }
}
