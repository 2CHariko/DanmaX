import QtQuick
import QtQuick.Controls.FluentWinUI3
import QtQuick.Layouts
import "../icons"
import "../../theme"

ItemDelegate {
    id: card
    property string iconSource: ""
    property string title: ""
    property string description: ""
    property bool isExternal: true
    readonly property bool useHighlightText: Ui.highContrast && (down || hovered)
    signal actionTriggered()

    Layout.fillWidth: true
    leftPadding: Ui.layout.cardPaddingX
    rightPadding: Ui.layout.cardPaddingX
    topPadding: Ui.layout.cardPaddingY
    bottomPadding: Ui.layout.cardPaddingY
    implicitHeight: Math.max(Ui.layout.cardMinHeight, contentLayout.implicitHeight + topPadding + bottomPadding)

    Accessible.role: Accessible.Button
    Accessible.name: title + (description.length > 0 ? " " + description : "")

    background: CardSurface {
        hovered: card.hovered
        pressed: card.down
        keyboardFocus: card.visualFocus
    }

    contentItem: RowLayout {
        id: contentLayout
        spacing: 14

        FluentIcon {
            id: iconItem
            visible: card.iconSource.length > 0
            source: card.iconSource
            contrastColor: card.useHighlightText ? Ui.colors.highlightedText : Ui.colors.windowText
            Layout.preferredWidth: Ui.layout.iconStandard
            Layout.preferredHeight: Ui.layout.iconStandard
            fillMode: Image.PreserveAspectFit
            Layout.alignment: Qt.AlignVCenter
        }

        ColumnLayout {
            Layout.fillWidth: true
            Layout.alignment: Qt.AlignVCenter
            spacing: 2

            Label {
                text: card.title
                font.pixelSize: Ui.layout.bodySize
                font.weight: Font.Normal
                color: card.useHighlightText ? Ui.colors.highlightedText : Ui.palette.textColor
                Layout.fillWidth: true
                elide: Text.ElideRight
            }

            Label {
                text: card.description
                visible: text.length > 0
                font.pixelSize: Ui.layout.captionSize
                color: card.useHighlightText ? Ui.colors.highlightedText : Ui.palette.secondaryText
                Layout.fillWidth: true
                elide: Text.ElideRight
            }
        }

        FluentIcon {
            visible: card.isExternal
            Layout.preferredWidth: Ui.layout.iconCompact
            Layout.preferredHeight: Ui.layout.iconCompact
            Layout.alignment: Qt.AlignVCenter
            source: Ui.icon("open-16")
            contrastColor: card.useHighlightText ? Ui.colors.highlightedText : Ui.colors.windowText
            fillMode: Image.PreserveAspectFit
            opacity: Ui.highContrast ? 1 : 0.7
            Accessible.ignored: true
        }
    }

    onClicked: {
        card.actionTriggered()
    }
}
