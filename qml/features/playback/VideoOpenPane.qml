import QtQuick
import QtQuick.Controls.FluentWinUI3
import QtQuick.Layouts
import QtQuick.Dialogs
import "../../controls/cards"
import "../../i18n"

SettingsRow {
    id: pane
    required property QtObject media
    required property QtObject videoOpen
    title: I18n.joinName(I18n.videoOpen.openWithPrefix, videoOpen.playerName, I18n.videoOpen.openWithSuffix)
    description: videoOpen.pending ? videoOpen.status
        : videoOpen.active ? media.status
        : videoOpen.status.length > 0 ? videoOpen.status
        : I18n.videoOpen.defaultDesc
    Button {
        objectName: "openVideoButton"
        text: I18n.videoOpen.openBtn
        highlighted: true
        Accessible.name: I18n.joinName(I18n.videoOpen.openAccessiblePrefix, pane.videoOpen.playerName, I18n.videoOpen.openAccessibleSuffix)
        onClicked: videoDialog.open()
    }
    Button {
        objectName: "cancelVideoOpenButton"
        visible: pane.videoOpen.pending || pane.videoOpen.needsPlayer
        text: I18n.common.cancel
        onClicked: pane.videoOpen.cancel()
    }
    FileDialog {
        id: videoDialog
        objectName: "videoFileDialog"
        title: I18n.videoOpen.chooseVideoTitle
        fileMode: FileDialog.OpenFile
        nameFilters: [I18n.common.videoFileFilter]
        onAccepted: pane.media.openVideo(selectedFile)
    }
}
