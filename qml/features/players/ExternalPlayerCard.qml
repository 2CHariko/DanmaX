import QtQuick
import "../../controls/cards"
import QtQuick.Controls.FluentWinUI3
import QtQuick.Layouts
import "../../controls/popups"
import "../../i18n"
import "../../theme"

Control {
    id: card
    required property var profile
    required property QtObject editor
    required property ButtonGroup defaults
    required property bool editing
    signal pathEdited()
    signal chooseRequested(string profileId)
    signal reveal(Item item)

    function submit() { executableInput.submit() }
    objectName: "playerProfile-" + profile.id
    Layout.fillWidth: true
    padding: 16
    implicitHeight: Math.max(70, contentItem.implicitHeight + topPadding + bottomPadding)
    function focusIssue() {
        if (!editing) return
        pathStatus.forceActiveFocus()
        reveal(pathStatus)
    }
    background: CardSurface {}
    contentItem: ColumnLayout {
        spacing: 12
        RowLayout {
            Layout.fillWidth: true
            Label {
                text: card.profile.requiresExecutable ? (card.profile.name + I18n.externalPlayer.x64Suffix) : card.profile.name
                Layout.fillWidth: true
                textFormat: Text.PlainText
                font.weight: Font.DemiBold
            }
            RadioButton {
                objectName: "defaultPlayer-" + card.profile.id
                text: I18n.externalPlayer.defaultRadio
                enabled: card.profile.available
                ButtonGroup.group: card.defaults
                checked: card.editor.defaultId === card.profile.id
                Accessible.name: I18n.joinName(I18n.externalPlayer.setDefaultPrefix, card.profile.name, I18n.externalPlayer.setDefaultSuffix)
                onClicked: card.editor.setDefault(card.profile.id)
            }
        }
        Label {
            text: card.profile.requiresExecutable
                ? (I18n.externalPlayer.presetRulePrefix + card.profile.synchronizationLabel)
                : card.profile.synchronizationLabel
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            color: Ui.palette.secondaryText
            font.pixelSize: Ui.layout.captionSize
        }
        TextField {
            id: executableInput
            visible: card.profile.requiresExecutable
            objectName: "externalPlayerExecutable-" + card.profile.id
            Layout.fillWidth: true
            text: card.profile.executable
            placeholderText: I18n.externalPlayer.pathPlaceholder
            maximumLength: 32768
            function submit() {
                if (!dirty) return
                dirty = false
                if (!card.editing) return
                card.editor.edit(card.profile.id)
                card.editor.enterExecutable(text)
                text = Qt.binding(() => card.profile.executable)
            }
            property bool dirty: false
            onTextEdited: { dirty = true; card.pathEdited() }
            onEditingFinished: submit()
            Accessible.name: I18n.joinName("", card.profile.name, I18n.externalPlayer.pathAccessibleSuffix)
        }
        Label {
            id: pathStatus
            objectName: "externalPlayerValidation-" + card.profile.id
            readonly property bool hasIssue: card.editor.issue.length > 0 && card.editor.issueProfileId === card.profile.id
            text: hasIssue ? card.editor.issue : card.profile.validation
            Layout.fillWidth: true
            wrapMode: Text.WrapAnywhere
            textFormat: Text.PlainText
            color: hasIssue || (card.profile.executable.length > 0 && !card.profile.pathValid) ? Ui.palette.cautionText : Ui.palette.secondaryText
            font.pixelSize: Ui.layout.captionSize
            activeFocusOnTab: hasIssue
            Accessible.name: text
        }
        Flow {
            visible: card.profile.requiresExecutable
            Layout.fillWidth: true
            spacing: 8
            Button {
                objectName: "choosePlayerButton-" + card.profile.id
                text: I18n.externalPlayer.chooseProgramBtn
                onClicked: {
                    card.chooseRequested(card.profile.id)
                }
            }
            Button {
                objectName: "discoverPlayerButton-" + card.profile.id
                text: I18n.externalPlayer.discoverBtn
                visible: card.profile.canDiscover
                onClicked: { card.editor.edit(card.profile.id); card.editor.discover() }
            }
        }
        ColumnLayout {
            visible: card.editor.editingId === card.profile.id && card.editor.candidates.length > 1
            Layout.fillWidth: true
            AppComboBox {
                id: candidatesBox
                objectName: "externalPlayerCandidates-" + card.profile.id
                Layout.fillWidth: true
                model: card.editor.editingId === card.profile.id ? card.editor.candidates : []
                Accessible.name: I18n.externalPlayer.candidatesAccessible
            }
            Button {
                objectName: "useDiscoveredPlayer-" + card.profile.id
                text: I18n.externalPlayer.useCandidateBtn
                onClicked: card.editor.chooseCandidate(candidatesBox.currentIndex)
            }
        }
    }
}
