import QtQuick
import QtQuick.Controls.FluentWinUI3
import QtQuick.Layouts
import QtQuick.Dialogs
import "../controls/cards"
import "../controls/layout"
import "../features/playback"
import "../i18n"
import "../theme"

PageFrame {
    id: page
    required property QtObject session
    required property QtObject videoOpen
    title: I18n.media.title
    description: I18n.media.description
    onVisibleChanged: if (visible) session.recent.refresh()
    function formatTime(seconds) {
        const value = Math.max(0, Math.floor(seconds || 0))
        return Math.floor(value / 60) + ":" + String(value % 60).padStart(2, "0")
    }
    VideoOpenPane { media: page.session; videoOpen: page.videoOpen }
    SettingsSection {
        title: I18n.media.recentSection
        Label {
            Layout.fillWidth: true
            text: page.session.recent.error
            visible: text.length > 0
            color: Ui.palette.cautionText
            wrapMode: Text.WordWrap
        }
        Control {
            visible: page.session.recent.entries.length === 0
            Layout.fillWidth: true
            leftPadding: Ui.layout.cardPaddingX
            rightPadding: Ui.layout.cardPaddingX
            topPadding: 24
            bottomPadding: 24
            background: CardSurface {}
            contentItem: ColumnLayout {
                spacing: 6
                Label {
                    text: I18n.media.recentEmptyTitle
                    font.pixelSize: Ui.layout.bodySize
                    font.weight: Font.DemiBold
                    color: Ui.palette.textColor
                    horizontalAlignment: Text.AlignHCenter
                    Layout.fillWidth: true
                }
                Label {
                    text: I18n.media.recentEmptyDesc
                    font.pixelSize: Ui.layout.captionSize
                    color: Ui.palette.secondaryText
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
                description: (modelData.missing ? I18n.media.missingFilePrefix : "") + page.formatTime(modelData.position)
                    + " / " + page.formatTime(modelData.duration) + "\n" + modelData.path
                Button {
                    objectName: "playRecentVideo"
                    text: modelData.canResume ? I18n.media.resumeBtn : modelData.position > 0 ? I18n.media.replayBtn : I18n.media.playBtn
                    Accessible.name: text + " " + modelData.title
                    onClicked: page.session.openVideo(modelData.path, modelData.canResume ? 1 : 2)
                }
                Button {
                    text: I18n.media.replayBtn
                    visible: modelData.canResume
                    Accessible.name: I18n.media.replayBtn + " " + modelData.title
                    onClicked: page.session.openVideo(modelData.path, 2)
                }
                Button {
                    text: I18n.media.removeBtn
                    Accessible.name: I18n.format(I18n.media.removeAccessibleFormat, modelData.title)
                    onClicked: page.session.recent.remove(modelData.path)
                }
            }
        }
    }
}
