import QtQuick
import QtQuick.Controls.FluentWinUI3
import QtQuick.Layouts
import "../theme"
import "../components"

Item {
    id: page
    required property QtObject backend
    readonly property QtObject player: backend.nowPlaying
    readonly property real contentInset: Ui.pageMargin(Window.window ? Window.window.width : width)
    signal openVideo()
    signal openStandalone()
    function focusHeading() { if (backend.embeddedVideo) viewport.forceActiveFocus(); else information.focusHeading() }
    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 0
        spacing: 8
        visible: page.backend.embeddedVideo
        Item {
            id: viewport
            objectName: "embeddedVideoViewport"
            Accessible.name: "视频画面"
            Accessible.role: Accessible.Pane
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.minimumHeight: 120
            WindowContainer { anchors.fill: parent; window: page.backend.videoViewport.videoWindow }
            Component.onCompleted: page.backend.videoViewport.attach(viewport)
        }
        ScrollView {
            id: videoInfo
            visible: page.player.error.length > 0 || page.backend.media.restoreFailed || page.backend.videoViewport.releaseStatus.length > 0 || page.backend.videoOpen.pending
            Layout.fillWidth: true
            Layout.preferredHeight: Math.min(96 * Ui.textScale, infoColumn.implicitHeight)
            contentWidth: availableWidth
            clip: true
            ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
            ScrollBar.vertical: AppScrollBar { viewport: videoInfo.contentItem; wheelRegion: videoInfo }
            leftPadding: Ui.scrollInset(ScrollBar.vertical.implicitWidth, 0)
            rightPadding: leftPadding
            ColumnLayout {
                id: infoColumn
                width: videoInfo.availableWidth
                spacing: 4
                Label { Layout.fillWidth: true; visible: text.length > 0; text: page.player.error; textFormat: Text.PlainText; wrapMode: Text.WrapAnywhere; color: Ui.playbackCaution; Accessible.role: Accessible.AlertMessage }
                Label { Layout.fillWidth: true; visible: text.length > 0; text: page.backend.videoViewport.releaseStatus; wrapMode: Text.WordWrap; color: Ui.playbackCaution }
                RowLayout {
                    visible: page.backend.media.restoreFailed
                    Button { text: "重试恢复"; onClicked: page.backend.media.retryRestore() }
                    Button { text: "按当前位置继续"; onClicked: page.backend.media.continueAtCurrentPosition() }
                }
                Button { visible: page.backend.videoOpen.pending; text: "取消打开"; onClicked: page.backend.videoOpen.cancel() }
            }
        }
    }
PageFrame {
    anchors.fill: parent
    visible: !page.backend.embeddedVideo
    id: information
    property QtObject backend: page.backend
    readonly property QtObject player: backend.nowPlaying
    title: "播放"
    description: "当前内容、弹幕与播放控制。"
    ColumnLayout {
        Layout.fillWidth: true
        Layout.topMargin: 16
        Layout.bottomMargin: 24
        spacing: 12
        Item {
            Layout.alignment: Qt.AlignHCenter
            Layout.preferredWidth: 144 * Ui.textScale
            Layout.preferredHeight: 192 * Ui.textScale
            CachedCoverImage {
                anchors.fill: parent
                visible: page.player.coverUrl.length > 0
                cacheService: page.backend.metadata.coverCache
                remoteSource: page.player.coverUrl
                fillMode: Image.PreserveAspectFit
            }
            FluentIcon {
                anchors.centerIn: parent
                width: 72; height: 72
                visible: page.player.coverUrl.length === 0 && !Ui.highContrast
                source: Ui.icon(page.player.video ? "window" : "play")
                fillMode: Image.PreserveAspectFit
            }
        }
        Label {
            objectName: "nowPlayingTitle"
            Layout.fillWidth: true
            text: page.player.title
            textFormat: Text.PlainText
            font.pixelSize: Ui.subtitleSize
            font.weight: Font.DemiBold
            wrapMode: Text.WrapAnywhere
            horizontalAlignment: Text.AlignHCenter
            Accessible.role: Accessible.Heading
        }
        Label { Layout.fillWidth: true; text: page.player.subtitle; textFormat: Text.PlainText; color: Ui.secondaryText; wrapMode: Text.WordWrap; horizontalAlignment: Text.AlignHCenter }
        Label { Layout.fillWidth: true; text: page.player.source.length > 0 ? "弹幕来源 · " + page.player.source : ""; visible: text.length > 0; textFormat: Text.PlainText; color: Ui.secondaryText; wrapMode: Text.WrapAnywhere; horizontalAlignment: Text.AlignHCenter }
        Label {
            Layout.fillWidth: true
            text: "弹幕 " + page.player.count + " 条" + (page.player.video ? " · " + page.backend.videoOpen.playerName : "")
            color: Ui.secondaryText
            horizontalAlignment: Text.AlignHCenter
        }
        Label { Layout.fillWidth: true; text: page.player.status; textFormat: Text.PlainText; wrapMode: Text.WordWrap; horizontalAlignment: Text.AlignHCenter; color: Ui.secondaryText }
        Label { Layout.fillWidth: true; text: page.player.error; textFormat: Text.PlainText; visible: text.length > 0; color: Ui.cautionText; wrapMode: Text.WordWrap; horizontalAlignment: Text.AlignHCenter; Accessible.role: Accessible.AlertMessage }
        BusyIndicator { Layout.alignment: Qt.AlignHCenter; visible: page.player.busy; running: visible }
        RowLayout {
            visible: page.player.openingStandalone
            Layout.alignment: Qt.AlignHCenter
            spacing: 8
            Label { text: "正在准备独立弹幕…"; wrapMode: Text.WordWrap }
            Button { objectName: "cancelStandaloneOpen"; text: "取消"; onClicked: page.player.cancelStandaloneOpen() }
        }
        RowLayout {
            visible: !page.player.active
            Layout.alignment: Qt.AlignHCenter
            Layout.topMargin: 4
            spacing: 8
            Button { text: "打开视频"; objectName: "openVideoButton"; highlighted: true; onClicked: page.openVideo() }
            Button { text: "独立播放弹幕 XML"; objectName: "openStandaloneButton"; onClicked: page.openStandalone() }
        }
        RowLayout {
            visible: page.player.video && page.backend.media.restoreFailed
            Layout.alignment: Qt.AlignHCenter
            spacing: 8
            Button { text: "重试恢复"; onClicked: page.backend.media.retryRestore() }
            Button { text: "按当前位置继续"; onClicked: page.backend.media.continueAtCurrentPosition() }
        }
        RowLayout {
            visible: page.backend.videoOpen.pending || page.backend.videoOpen.needsPlayer
            Layout.alignment: Qt.AlignHCenter
            Button { text: "取消打开"; objectName: "cancelVideoOpenButton"; onClicked: page.backend.videoOpen.cancel() }
        }
    }
}

}
