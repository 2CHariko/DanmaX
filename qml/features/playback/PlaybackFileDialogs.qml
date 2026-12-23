import QtQuick
import QtQuick.Dialogs
import "../../i18n"

Item {
    id: root
    required property QtObject player
    required property QtObject media
    required property QtObject videoOpen
    readonly property bool choosingPlayer: missingPlayerDialog.visible
    signal playerPageRequested()

    function openVideo() { playbackVideoPicker.open() }
    function openStandalone() {
        standaloneXmlPicker.context = player.contextId
        standaloneXmlPicker.open()
    }
    function replaceXml() {
        const target = player.sourceSession
        if (!target || !target.canSelectSource) return
        playbackXmlPicker.workflow = target
        playbackXmlPicker.task = target.taskId
        playbackXmlPicker.open()
    }

    FileDialog {
        id: standaloneXmlPicker
        objectName: "standaloneXmlPicker"
        property double context: -1
        readonly property bool current: context === root.player.contextId
        onCurrentChanged: if (!current && visible) close()
        title: I18n.nowPlaying.openStandalone
        fileMode: FileDialog.OpenFile
        nameFilters: [I18n.common.xmlFileFilter]
        onAccepted: if (current) root.player.openStandalone(selectedFile)
    }
    FileDialog {
        id: playbackVideoPicker
        title: I18n.videoOpen.chooseVideoTitle
        nameFilters: [I18n.common.videoFileFilter]
        onAccepted: root.media.openVideo(selectedFile)
    }
    FileDialog {
        id: playbackXmlPicker
        objectName: "playbackXmlPicker"
        property double task: -1
        property QtObject workflow: null
        readonly property bool current: workflow !== null && workflow === root.player.sourceSession
            && task === workflow.taskId && workflow.canSelectSource
        onCurrentChanged: if (!current && visible) close()
        title: root.player.count > 0 ? I18n.nowPlaying.replaceXml : I18n.nowPlaying.loadXml
        nameFilters: [I18n.common.xmlFileFilter]
        onAccepted: {
            if (!current) return
            root.player.replaceDanmaku(selectedFile)
            root.playerPageRequested()
        }
    }
    FileDialog {
        id: missingPlayerDialog
        objectName: "missingPlayerDialog"
        title: I18n.joinName(I18n.videoOpen.choosePlayerPrefix, root.videoOpen.playerName, I18n.videoOpen.choosePlayerSuffix)
        fileMode: FileDialog.OpenFile
        nameFilters: [root.videoOpen.executableFilter]
        onAccepted: root.videoOpen.choosePlayer(selectedFile)
        onRejected: root.videoOpen.cancel()
    }
    Connections {
        target: root.videoOpen
        function onPlayerRequired() { missingPlayerDialog.open() }
    }
}
