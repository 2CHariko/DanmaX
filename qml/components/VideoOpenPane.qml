import QtQuick
import QtQuick.Controls.FluentWinUI3
import QtQuick.Layouts
import QtQuick.Dialogs
import "../theme"
import "../i18n"

SettingsRow {
    id: pane
    required property QtObject backend
    title: I18n.joinName(I18n.videoOpen.openWithPrefix, backend.videoOpen.playerName, I18n.videoOpen.openWithSuffix)
    description: backend.videoOpen.pending ? backend.videoOpen.status
        : backend.videoOpen.active ? backend.media.status
        : backend.videoOpen.status.length > 0 ? backend.videoOpen.status
        : I18n.videoOpen.defaultDesc
    Button {
        objectName: "openVideoButton"
        text: I18n.videoOpen.openBtn
        highlighted: true
        Accessible.name: I18n.joinName(I18n.videoOpen.openAccessiblePrefix, pane.backend.videoOpen.playerName, I18n.videoOpen.openAccessibleSuffix)
        onClicked: videoDialog.open()
    }
    Button {
        objectName: "cancelVideoOpenButton"
        visible: pane.backend.videoOpen.pending || pane.backend.videoOpen.needsPlayer
        text: I18n.common.cancel
        onClicked: pane.backend.videoOpen.cancel()
    }
    FileDialog {
        id: videoDialog
        objectName: "videoFileDialog"
        title: I18n.videoOpen.chooseVideoTitle
        fileMode: FileDialog.OpenFile
        nameFilters: [I18n.common.videoFileFilter]
        onAccepted: pane.backend.media.openVideo(selectedFile)
    }
}
