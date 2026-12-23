import QtQuick
import "../controls/cards"
import QtQuick.Controls.FluentWinUI3
import QtQuick.Layouts
import QtQuick.Dialogs
import "../controls/popups"
import "../controls/scrolling"
import "../i18n"
import "../theme"

ColumnLayout {
    id: page
    required property QtObject logs
    signal exportRequested(string path)
    readonly property real contentInset: Ui.scroll.inset(logScrollBar.implicitWidth,
        Ui.layout.pageMargin(Window.window ? Window.window.width : width))
    readonly property int matchingCount: {
        const revision = page.logs.count
        return page.logs.countForLevel(filter.currentIndex === 0 ? "" : filter.currentText)
    }
    function focusHeading() { heading.forceActiveFocus() }
    spacing: 20

    Label {
        id: heading
        Layout.leftMargin: page.contentInset
        Layout.rightMargin: page.contentInset
        objectName: "pageHeading"
        text: I18n.logs.title
        font.pixelSize: Ui.layout.titleSize
        font.weight: Font.DemiBold
        color: Ui.palette.textColor
        Accessible.role: Accessible.Heading
    }

    // 顶部过滤器与操作工具栏
    ColumnLayout {
        Layout.fillWidth: true
        Layout.leftMargin: page.contentInset
        Layout.rightMargin: page.contentInset
        spacing: 8

        GridLayout {
            Layout.fillWidth: true
            columns: page.width < 600 ? 1 : 2
            rowSpacing: 8

            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                Label { text: I18n.logs.levelLabel; color: Ui.palette.textColor }
                AppComboBox {
                    id: filter
                    objectName: "logFilter"
                    model: [I18n.logs.filterAll, "WARNING", "ERROR"]
                    implicitWidth: 140
                    Accessible.name: I18n.logs.filterAccessible
                }
                Item { Layout.fillWidth: true; visible: page.width >= 600 }
            }

            RowLayout {
                Layout.alignment: parent.columns === 1 ? Qt.AlignLeft : Qt.AlignRight
                spacing: 8
                Button { text: I18n.logs.exportBtn; onClicked: exportDialog.open() }
                Button { text: I18n.logs.clearBtn; enabled: page.logs.count > 0; onClicked: page.logs.clear() }
            }
        }

        Label {
            text: I18n.format(I18n.logs.statsFormat, page.logs.count, page.matchingCount)
            color: Ui.palette.secondaryText
            wrapMode: Text.WordWrap
            Layout.fillWidth: true
        }
    }

    // 主日志列表容器（采用全站统一 Fluent 卡片规范，充满可用宽度并保持 32px 对称留白）
    Control {
        id: logPanel
        objectName: "logPanel"
        readonly property real contentInset: Ui.scroll.inset(logScrollBar.implicitWidth, 16)
        Layout.fillWidth: true
        Layout.fillHeight: true
        Layout.leftMargin: page.contentInset
        Layout.rightMargin: page.contentInset
        Layout.bottomMargin: 16

        background: CardSurface {}

        contentItem: Item {
            anchors.fill: parent

            Label {
                id: emptyLabel
                objectName: "logEmptyState"
                anchors.centerIn: parent
                width: parent.width - 32
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
                visible: page.matchingCount === 0
                text: page.logs.count === 0 ? I18n.logs.emptyAll : I18n.logs.emptyFiltered
                color: Ui.palette.secondaryText
            }

            ListView {
                id: list
                anchors.fill: parent
                anchors.margins: logPanel.contentInset
                objectName: "logList"
                clip: true
                model: page.logs
                ScrollBar.vertical: AppScrollBar {
                    id: logScrollBar
                    objectName: "logVerticalScrollBar"
                    viewport: list
                    wheelRegion: page
                    Accessible.name: I18n.logs.scrollBarAccessible
                }
                delegate: Item {
                    id: entry
                    required property string time
                    required property string level
                    required property string message
                    width: list.width
                    readonly property bool matched: filter.currentIndex === 0 || level === filter.currentText
                    visible: matched
                    height: matched ? line.implicitHeight + 16 : 0

                    ColumnLayout {
                        id: line
                        width: parent.width
                        spacing: 4

                        Label {
                            text: entry.time + " · " + entry.level
                            color: entry.level === "ERROR" ? Ui.palette.errorText : (entry.level === "WARNING" ? Ui.palette.cautionText : Ui.palette.secondaryText)
                            font.weight: entry.level === "ERROR" ? Font.DemiBold : Font.Normal
                            Layout.fillWidth: true
                            wrapMode: Text.WrapAnywhere
                        }

                        Label {
                            text: entry.message
                            color: Ui.palette.textColor
                            wrapMode: Text.WrapAnywhere
                            Layout.fillWidth: true
                            Accessible.name: entry.time + " " + entry.level + " " + text
                        }
                    }
                }
            }
        }
    }

    FileDialog {
        id: exportDialog
        title: I18n.logs.exportDialogTitle
        fileMode: FileDialog.SaveFile
        nameFilters: [I18n.logs.exportFilter]
        onAccepted: page.exportRequested(selectedFile.toString())
    }
}
