import QtQuick
import QtQuick.Controls.FluentWinUI3
import QtQuick.Layouts
import "../theme"
import "../components"
import "../i18n"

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
            Accessible.name: I18n.player.viewportAccessible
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
                    Button { text: I18n.player.retryRestore; onClicked: page.backend.media.retryRestore() }
                    Button { text: I18n.player.continueHere; onClicked: page.backend.media.continueAtCurrentPosition() }
                }
                Button { visible: page.backend.videoOpen.pending; text: I18n.player.cancelOpen; onClicked: page.backend.videoOpen.cancel() }
            }
        }
    }
PageFrame {
    anchors.fill: parent
    visible: !page.backend.embeddedVideo
    id: information
    property QtObject backend: page.backend
    readonly property QtObject player: backend.nowPlaying
    title: I18n.player.title
    readonly property bool idle: !player.video && !player.standalone && !player.openingStandalone
        && !player.busy && !backend.videoOpen.pending && !backend.videoOpen.needsPlayer && !player.error.length
    description: I18n.player.description
    ColumnLayout {
        Layout.fillWidth: true
        Layout.topMargin: 16
        Layout.bottomMargin: 24
        spacing: 12
        Item {
            Layout.alignment: Qt.AlignHCenter
            visible: !information.idle || !Ui.highContrast
            Layout.preferredWidth: (information.idle ? 56 : 144) * Ui.textScale
            Layout.preferredHeight: (information.idle ? 56 : 192) * Ui.textScale
            CachedCoverImage {
                anchors.fill: parent
                visible: page.player.coverUrl.length > 0
                cacheService: page.backend.metadata.coverCache
                remoteSource: page.player.coverUrl
                fillMode: Image.PreserveAspectFit
            }
            FluentIcon {
                anchors.centerIn: parent
                width: information.idle ? 48 * Ui.textScale : 72; height: width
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
        Label { Layout.fillWidth: true; visible: text.length > 0; text: page.player.subtitle; textFormat: Text.PlainText; color: Ui.secondaryText; wrapMode: Text.WordWrap; horizontalAlignment: Text.AlignHCenter }
        Label { Layout.fillWidth: true; text: page.player.source.length > 0 ? I18n.player.sourcePrefix + page.player.source : ""; visible: text.length > 0; textFormat: Text.PlainText; color: Ui.secondaryText; wrapMode: Text.WrapAnywhere; horizontalAlignment: Text.AlignHCenter }
        Label {
            Layout.fillWidth: true
            visible: !information.idle
            text: I18n.format(I18n.player.danmakuCountFormat, page.player.count) + (page.player.video ? " · " + page.backend.videoOpen.playerName : "")
            color: Ui.secondaryText
            horizontalAlignment: Text.AlignHCenter
        }
        Label { Layout.fillWidth: true; visible: !information.idle; text: page.player.status; textFormat: Text.PlainText; wrapMode: Text.WordWrap; horizontalAlignment: Text.AlignHCenter; color: Ui.secondaryText }
        Label { Layout.fillWidth: true; text: page.player.error; textFormat: Text.PlainText; visible: text.length > 0; color: Ui.cautionText; wrapMode: Text.WordWrap; horizontalAlignment: Text.AlignHCenter; Accessible.role: Accessible.AlertMessage }
        BusyIndicator { Layout.alignment: Qt.AlignHCenter; visible: page.player.busy; running: visible }
        RowLayout {
            visible: page.player.openingStandalone
            Layout.alignment: Qt.AlignHCenter
            spacing: 8
            Label { text: I18n.player.preparingStandalone; wrapMode: Text.WordWrap }
            Button { objectName: "cancelStandaloneOpen"; text: I18n.common.cancel; onClicked: page.player.cancelStandaloneOpen() }
        }
        RowLayout {
            visible: !page.player.active
            Layout.alignment: Qt.AlignHCenter
            Layout.topMargin: 4
            spacing: 8
            Button { text: I18n.player.openVideo; objectName: "openVideoButton"; highlighted: true; onClicked: page.openVideo() }
            Button { text: I18n.player.openStandalone; objectName: "openStandaloneButton"; onClicked: page.openStandalone() }
        }
        RowLayout {
            visible: page.player.video && page.backend.media.restoreFailed
            Layout.alignment: Qt.AlignHCenter
            spacing: 8
            Button { text: I18n.player.retryRestore; onClicked: page.backend.media.retryRestore() }
            Button { text: I18n.player.continueHere; onClicked: page.backend.media.continueAtCurrentPosition() }
        }
        RowLayout {
            visible: page.backend.videoOpen.pending || page.backend.videoOpen.needsPlayer
            Layout.alignment: Qt.AlignHCenter
            Button { text: I18n.player.cancelOpen; objectName: "cancelVideoOpenButton"; onClicked: page.backend.videoOpen.cancel() }
        }
    }
}

}
