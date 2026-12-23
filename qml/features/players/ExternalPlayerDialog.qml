import QtQuick
import QtQuick.Controls.FluentWinUI3
import QtQuick.Layouts
import QtQuick.Dialogs
import "../../controls/popups"
import "../../controls/scrolling"
import "../../i18n"
import "../../theme"

AppDialog {
    popupType: Ui.embeddedVideoActive ? Popup.Window : Popup.Item
    id: manager
    required property QtObject editor
    required property Window hostWindow
    property Item pendingCard: null

    function manage() {
        if (!editor) return
        editor.begin()
        open()
    }
    function chooseProgram(profileId) {
        editor.edit(profileId)
        programDialog.profileId = profileId
        programDialog.open()
    }
    function ensureVisible(item) {
        const flick = playerScroll.contentItem
        if (!flick || !item) return
        const y = item.mapToItem(playerCards, 0, 0).y
        const target = y < flick.contentY ? y : Math.max(flick.contentY, y + item.height - flick.height)
        flick.contentY = Math.max(0, Math.min(Math.max(0, flick.contentHeight - flick.height), target))
    }
    function focusIssue() {
        Qt.callLater(() => {
            if (!manager.visible || !manager.editor) return
            for (let i = 0; i < playerRows.count; ++i) {
                const row = playerRows.itemAt(i)
                if (row && row.profile.id === editor.issueProfileId) { row.focusIssue(); return }
            }
            generalIssue.forceActiveFocus()
        })
    }
    Connections {
        target: manager.hostWindow
        function onActiveFocusItemChanged() {
            const focused = manager.hostWindow.activeFocusItem
            let ancestor = focused
            while (ancestor) {
                if (ancestor === playerCards) {
                    Qt.callLater(() => { if (manager.visible && focused) manager.ensureVisible(focused) })
                    return
                }
                ancestor = ancestor.parent
            }
        }
    }
    objectName: "externalPlayerDialog"
    width: Math.min(680, Math.max(0, parent.width - 32))
    height: Math.min(implicitHeight, Math.max(0, parent.height - 32))
    title: I18n.externalPlayer.dialogTitle
    leftPadding: Ui.scroll.inset(playerBar.implicitWidth, padding)
    rightPadding: leftPadding
    standardButtons: Dialog.NoButton
    onClosed: {
        manager.pendingCard = null
        programDialog.profileId = ""
        programDialog.close()
        if (manager.editor) manager.editor.begin()
    }
    footer: DialogButtonBox {
        alignment: Qt.AlignRight
        Button {
            objectName: "saveExternalPlayers"
            text: I18n.common.save
            enabled: manager.editor !== null
            highlighted: enabled
            onClicked: {
                if (manager.pendingCard) manager.pendingCard.submit()
                if (manager.editor.save()) manager.close()
                else manager.focusIssue()
            }
        }
        Button {
            objectName: "cancelExternalPlayers"
            text: I18n.common.cancel
            onClicked: manager.close()
        }
    }
    contentItem: ColumnLayout {
        readonly property bool popupBackdropRoot: true
        width: manager.availableWidth
        implicitWidth: 600
        spacing: 12
        Label {
            text: I18n.externalPlayer.dialogDesc
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            color: Ui.palette.secondaryText
            font.pixelSize: Ui.layout.captionSize
        }
        Label {
            id: generalIssue
            objectName: "externalPlayerGeneralIssue"
            visible: manager.editor && manager.editor.issue.length > 0 && manager.editor.issueProfileId.length === 0
            text: manager.editor ? manager.editor.issue : ""
            Layout.fillWidth: true
            wrapMode: Text.WrapAnywhere
            textFormat: Text.PlainText
            color: Ui.palette.cautionText
            activeFocusOnTab: true
            Accessible.name: text
        }
        ScrollView {
            id: playerScroll
            objectName: "externalPlayerScrollView"
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.minimumHeight: 0
            Layout.preferredHeight: Math.min(playerCards.implicitHeight, 480 * Ui.textScale)
            contentWidth: availableWidth
            padding: 0
            clip: true
            ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
            ScrollBar.vertical: AppScrollBar {
                id: playerBar
                objectName: "externalPlayerScrollBar"
                viewport: playerScroll
                scrollTarget: playerScroll.contentItem
                wheelRegion: manager.contentItem.parent
                wheelTop: manager.contentItem.y + playerScroll.y
                wheelBottom: wheelTop + playerScroll.height
                parent: manager.contentItem.parent
                y: manager.contentItem.y + playerScroll.y
                Accessible.name: I18n.externalPlayer.scrollBarAccessible
            }
            ColumnLayout {
                id: playerCards
                width: playerScroll.availableWidth
                spacing: 4
                Repeater {
                    id: playerRows
                    model: manager.editor
                    delegate: ExternalPlayerCard {
                        id: profileCard
                        editor: manager.editor
                        defaults: defaultGroup
                        editing: manager.visible
                        onPathEdited: manager.pendingCard = profileCard
                        onChooseRequested: profileId => manager.chooseProgram(profileId)
                        onReveal: item => manager.ensureVisible(item)
                    }
                }
            }
        }
    }
    ButtonGroup { id: defaultGroup }
    FileDialog {
        id: programDialog
        property string profileId: ""
        title: I18n.externalPlayer.chooseDialogTitle
        fileMode: FileDialog.OpenFile
        nameFilters: manager.editor ? [manager.editor.executableFilter] : [I18n.externalPlayer.exeFilterFallback]
        onAccepted: if (manager.visible && profileId && manager.editor && manager.editor.editingId === profileId) manager.editor.chooseExecutable(selectedFile)
    }
}
