import QtQuick
import QtQuick.Controls.FluentWinUI3
import QtQuick.Layouts
import "../scrolling"
import "../../i18n"
import "../../theme"

ScrollView {
    id: page
    property string title
    property string description
    property bool headingVisible: true
    property alias headerActions: headerActionRow.data
    default property alias entries: contentArea.data
    readonly property alias verticalBar: verticalBar
    readonly property alias bodyItem: body
    readonly property real contentInset: Ui.scroll.inset(verticalBar.implicitWidth,
        Ui.layout.pageMargin(Window.window ? Window.window.width : width))
    clip: true
    leftPadding: contentInset
    rightPadding: contentInset
    contentWidth: availableWidth
    ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
    ScrollBar.vertical: AppScrollBar {
        id: verticalBar
        objectName: "pageVerticalScrollBar"
        viewport: page.contentItem
        wheelRegion: page
        Accessible.name: I18n.common.pageScrollBarAccessible
    }
    function focusHeading() { contentItem.contentY = 0; heading.forceActiveFocus() }
    function scrollVertical(pixels, angle) {
        verticalBar.scrollBy(pixels, angle)
    }
    function reveal(item) {
        const point = item.mapToItem(body, 0, 0)
        contentItem.contentY = Math.max(0, Math.min(point.y, contentItem.contentHeight - availableHeight))
        item.forceActiveFocus()
    }
    Rectangle {
        parent: page
        z: 2
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        height: 1
        visible: Boolean(page.contentItem && page.contentItem.contentY > 1)
        color: Ui.palette.divider
    }
    ColumnLayout {
        id: body
        width: page.availableWidth
        spacing: 0
        ColumnLayout {
            id: contentArea
            Layout.fillWidth: true
            spacing: Ui.layout.sectionGap
            ColumnLayout {
                Layout.fillWidth: true
                visible: page.headingVisible
                spacing: 8
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 12
                    Label { id: heading; objectName: "pageHeading"; Layout.fillWidth: true; text: page.title; font.pixelSize: Ui.layout.titleSize; font.weight: Font.DemiBold; color: Ui.palette.textColor; Accessible.role: Accessible.Heading }
                    RowLayout {
                        id: headerActionRow
                        spacing: 8
                        Layout.alignment: Qt.AlignVCenter
                    }
                }
                Label { visible: text.length > 0; text: page.description; color: Ui.palette.secondaryText; wrapMode: Text.WordWrap; Layout.fillWidth: true }
            }
        }
        Item {
            Layout.fillWidth: true
            Layout.preferredHeight: page.contentInset
        }
    }
}
