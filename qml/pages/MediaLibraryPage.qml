import QtQuick
import QtQuick.Controls.FluentWinUI3
import QtQuick.Layouts
import QtQuick.Dialogs
import "../components"
import "../theme"

PageFrame {
    id: page
    required property QtObject backend
    readonly property QtObject session: backend.media
    title: "媒体库"
    description: "打开视频，自动准备弹幕；从最近播放继续观看。"
    onVisibleChanged: if (visible) session.recent.refresh()
    function formatTime(seconds) {
        const value = Math.max(0, Math.floor(seconds || 0))
        return Math.floor(value / 60) + ":" + String(value % 60).padStart(2, "0")
    }
    VideoOpenPane { backend: page.backend }
    SettingsSection {
        title: "最近播放"
        Label {
            Layout.fillWidth: true
            text: page.session.recent.error
            visible: text.length > 0
            color: Ui.cautionText
            wrapMode: Text.WordWrap
        }
        Control {
            visible: page.session.recent.entries.length === 0
            Layout.fillWidth: true
            leftPadding: Ui.cardPaddingX
            rightPadding: Ui.cardPaddingX
            topPadding: 24
            bottomPadding: 24
            background: Rectangle {
                radius: Ui.cardRadius
                color: Ui.cardBackground
                border.width: 1
                border.color: Ui.cardBorder
            }
            contentItem: ColumnLayout {
                spacing: 6
                Label {
                    text: "尚无最近播放"
                    font.pixelSize: Ui.bodySize
                    font.weight: Font.DemiBold
                    color: Ui.textColor
                    horizontalAlignment: Text.AlignHCenter
                    Layout.fillWidth: true
                }
                Label {
                    text: "点击上方按钮或直接将本地视频拖入窗口即可开始播放并自动匹配弹幕。"
                    font.pixelSize: Ui.captionSize
                    color: Ui.secondaryText
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.WordWrap
                    Layout.fillWidth: true
                }
            }
        }
        Repeater {
            model: page.session.recent
            SettingsRow {
                required property var entry
                readonly property var modelData: entry
                Layout.fillWidth: true
                title: modelData.title
                description: (modelData.missing ? "文件不存在 · " : "") + page.formatTime(modelData.position)
                    + " / " + page.formatTime(modelData.duration) + "\n" + modelData.path
                Button {
                    objectName: "playRecentVideo"
                    text: modelData.canResume ? "继续观看" : modelData.position > 0 ? "从头播放" : "播放"
                    Accessible.name: text + " " + modelData.title
                    onClicked: page.session.openVideo(modelData.path, modelData.canResume ? 1 : 2)
                }
                Button {
                    text: "从头播放"
                    visible: modelData.canResume
                    Accessible.name: "从头播放 " + modelData.title
                    onClicked: page.session.openVideo(modelData.path, 2)
                }
                Button {
                    text: "移除"
                    Accessible.name: "从最近播放移除 " + modelData.title
                    onClicked: page.session.recent.remove(modelData.path)
                }
            }
        }
    }
}
