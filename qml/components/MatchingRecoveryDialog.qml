import QtQuick
import QtQuick.Controls.FluentWinUI3
import "../theme"
import "../i18n"

AppDialog {
    popupType: Ui.embeddedVideoActive ? Popup.Window : Popup.Item
    id: dialog
    objectName: "matchingRecoveryDialog"
    required property QtObject backend
    readonly property QtObject automatic: backend.automatic
    readonly property QtObject recovery: automatic.recovery
    property bool manualSearch: false
    property bool allowLocalXml: false
    property bool manualBoundToPlayer: false
    property double task: -1
    signal openSettings()
    signal manualSourceLoaded()
    function cancelMatching() {
        if (backend.taskId !== task) { close(); return }
        if (manualSearch) { backend.cancelOnlineSearch(); close() }
        else backend.cancelMatching()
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
            dialog.task = dialog.backend.taskId
            dialog.manualSearch = false
            dialog.open()
        }
        function onChanged() { if (!dialog.manualSearch && !dialog.recovery.active) dialog.close() }
    }
    Connections {
        target: dialog.backend
        function onRequestOnlineDanmakuSearch() {
            dialog.manualSearch = true
            dialog.task = dialog.backend.taskId
            dialog.manualBoundToPlayer = dialog.backend.targetSessionConnected
            dialog.open()
        }
        function onStateChanged() {
            if (dialog.visible && (!dialog.backend.active || dialog.backend.taskId !== dialog.task)) { dialog.close(); return }
            if (dialog.visible && dialog.manualSearch && dialog.manualBoundToPlayer && !dialog.backend.targetSessionConnected)
                dialog.cancelMatching()
        }
    }
    Connections {
        target: dialog.backend
        function onSourceCommitted() {
            if (dialog.manualSearch && dialog.visible) {
                dialog.close()
                dialog.manualSourceLoaded()
            }
        }
    }
    Component.onCompleted: if (Ui.embeddedVideoActive && recovery.active) { task = backend.taskId; open() }
    contentItem: MatchingRecoveryPane {
        id: recoveryPane
        backend: dialog.backend
        manualSearch: dialog.manualSearch
        allowLocalXml: dialog.allowLocalXml
        presented: dialog.visible
        minimumInset: dialog.padding
        onCancelMatching: dialog.cancelMatching()
        onOpenSettings: dialog.openSettings()
    }
}
