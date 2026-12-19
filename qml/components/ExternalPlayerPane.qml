import QtQuick
import QtQuick.Controls.FluentWinUI3
import QtQuick.Layouts
import "../i18n"

SettingsSection {
    id: pane
    required property QtObject backend
    readonly property QtObject store: backend.players
    property QtObject editor: null
    title: I18n.externalPlayer.sectionTitle
    Component.onCompleted: editor = store.createEditor(pane)
    onVisibleChanged: if (!visible && manager.visible) manager.close()
    function manage() { manager.manage() }
    SettingsRow {
        title: I18n.externalPlayer.rowTitle
        description: pane.store.error.length > 0 ? pane.store.error
            : I18n.format(I18n.externalPlayer.summaryFormat,
                pane.store.profiles.length,
                pane.store.selected.name,
                pane.store.selected.synchronize ? I18n.externalPlayer.syncModeLabel : I18n.externalPlayer.openOnlyLabel)
        Button {
            id: manageButton
            objectName: "manageExternalPlayers"
            text: I18n.externalPlayer.manageBtn
            Accessible.name: text
            onClicked: pane.manage()
        }
    }
    ExternalPlayerDialog {
        id: manager
        editor: pane.editor
        hostWindow: pane.Window.window
        onClosed: if (pane.visible) manageButton.forceActiveFocus(Qt.TabFocusReason)
    }
}
