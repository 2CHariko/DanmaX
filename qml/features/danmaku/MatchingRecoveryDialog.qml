import QtQuick
import QtQuick.Controls.FluentWinUI3
import "../../controls/popups"
import "../../i18n"
import "../../theme"

AppDialog {
    popupType: Ui.embeddedVideoActive ? Popup.Window : Popup.Item
    id: dialog
    objectName: "matchingRecoveryDialog"
    required property QtObject session
    readonly property QtObject automatic: session.automatic
    readonly property QtObject recovery: automatic.recovery
    property bool manualSearch: false
    property bool allowLocalXml: false
    property bool manualBoundToPlayer: false
    property double task: -1
    signal openSettings()
    signal manualSourceLoaded()
    function cancelMatching() {
        if (session.taskId !== task) { close(); return }
        if (manualSearch) { session.cancelOnlineSearch(); close() }
        else session.cancelMatching()
    }
    width: parent ? Math.min(parent.width - 24, Math.round(700 * Ui.textScale)) : 700
    height: parent ? Math.min(parent.height - 24, Math.round((manualSearch ? 420 : 600) * Ui.textScale)) : (manualSearch ? 420 : 600)
    title: manualSearch ? I18n.matching.manualSearchTitle : I18n.matching.recoveryTitle
    closePolicy: recoveryPane.choosingXml ? Popup.NoAutoClose : Popup.CloseOnEscape
    leftPadding: 0
    rightPadding: 0
    topPadding: 0
    bottomPadding: 0
    onRejected: cancelMatching()
    footer: DialogButtonBox {
        alignment: Qt.AlignRight
        Button {
            objectName: "cancelMatchingRecovery"
            text: I18n.matching.cancelBtn
            DialogButtonBox.buttonRole: DialogButtonBox.RejectRole
        }
    }
    Connections {
        target: dialog.recovery
        function onShowRequested() {
            if (!Ui.embeddedVideoActive) {
                if (dialog.manualSearch) dialog.close()
                return
            }
            dialog.task = dialog.session.taskId
            dialog.manualSearch = false
            dialog.open()
        }
        function onChanged() { if (!dialog.manualSearch && !dialog.recovery.active) dialog.close() }
    }
    Connections {
        target: dialog.session
        function onRequestOnlineDanmakuSearch() {
            dialog.manualSearch = true
            dialog.task = dialog.session.taskId
            dialog.manualBoundToPlayer = dialog.session.targetSessionConnected
            dialog.open()
        }
        function onStateChanged() {
            if (dialog.visible && (!dialog.session.active || dialog.session.taskId !== dialog.task)) { dialog.close(); return }
            if (dialog.visible && dialog.manualSearch && dialog.manualBoundToPlayer && !dialog.session.targetSessionConnected)
                dialog.cancelMatching()
        }
    }
    Connections {
        target: dialog.session
        function onSourceCommitted() {
            if (dialog.manualSearch && dialog.visible) {
                dialog.close()
                dialog.manualSourceLoaded()
            }
        }
    }
    Component.onCompleted: if (Ui.embeddedVideoActive && recovery.active) { task = session.taskId; open() }
    contentItem: MatchingRecoveryPane {
        id: recoveryPane
        session: dialog.session
        manualSearch: dialog.manualSearch
        allowLocalXml: dialog.allowLocalXml
        presented: dialog.visible
        minimumInset: dialog.padding
        onCancelMatching: dialog.cancelMatching()
        onOpenSettings: dialog.openSettings()
    }
}
