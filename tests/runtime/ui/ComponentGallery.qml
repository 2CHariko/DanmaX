import QtQuick
import QtQuick.Controls.FluentWinUI3
import QtQuick.Layouts
import "theme"
import "controls/cards"
import "controls/feedback"
import "controls/layout"
import "controls/popups"

// Loaded by Qt Test from the same import root as Main.qml.
ApplicationWindow {
    id: gallery
    visible: true
    width: 800
    height: 600
    title: "DanmaX 组件预览"
    color: Ui.palette.solidSurface
    PageFrame {
        id: page
        anchors.fill: parent
        anchors.topMargin: Ui.layout.sectionGap
        readonly property bool popupBackdropRoot: true
        title: "组件预览"
        description: "使用 Tab 切换焦点，按 Esc 关闭浮层。"
        Control {
            objectName: "galleryWarning"
            Layout.fillWidth: true
            horizontalPadding: Ui.layout.cardPaddingX
            background: InfoBarSurface {}
            contentItem: Label {
                text: "预览中的操作只在当前窗口生效。"
                color: Ui.palette.textColor
                verticalAlignment: Text.AlignVCenter
            }
        }
        SettingsSection {
            title: "界面"
            SettingsRow {
                title: "动画"
                Switch {
                    checked: Ui.motionEnabled
                    onToggled: Ui.systemAnimationsEnabled = checked
                }
            }
            SettingsRow {
                title: "下拉选项"
                AppComboBox {
                    objectName: "galleryCombo"
                    implicitWidth: 160
                    model: ["跟随系统", "浅色", "深色"]
                }
            }
            SettingsRow {
                title: "播放操作"
                description: "菜单与信息浮层"
                Button {
                    id: menuButton
                    text: "弹幕"
                    onClicked: commands.open()
                    AppMenu {
                        id: commands
                        anchorItem: menuButton
                        parent: menuButton
                        headerText: "当前来源 · 示例.xml"
                        AppMenuItem { text: "显示弹幕"; checkable: true; checked: true }
                        AppMenuSeparator {}
                        AppMenuItem { text: "卸载弹幕"; enabled: false }
                    }
                }
                Button {
                    id: info
                    text: "播放器"
                    onClicked: details.open()
                    AppFlyout {
                        id: details
                        anchorItem: info
                        body: Label { text: "当前播放器 · VLC" }
                    }
                }
            }
            ActionCard {
                title: "模态对话框"
                description: "查看标题、正文和操作区"
                isExternal: false
                onActionTriggered: sample.open()
            }
        }
    }
    AppDialog {
        id: sample
        objectName: "galleryDialog"
        title: "保存设置"
        width: 380
        standardButtons: Dialog.Ok | Dialog.Cancel
        contentItem: Label { text: "此预览不会修改应用设置。" }
    }
}
