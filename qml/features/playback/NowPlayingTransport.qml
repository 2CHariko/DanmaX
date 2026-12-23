import QtQuick
import QtQuick.Controls.FluentWinUI3
import QtQuick.Layouts
import "../../i18n"
import "../../theme"

Row {
    id: controls
    required property QtObject player
    required property bool compactActions
    required property bool watchingTheme

    function focusTransport() { toggleButton.forceActiveFocus(Qt.TabFocusReason) }
    component TransportButton: ToolButton {
        readonly property color commandColor: Ui.palette.commandColor(enabled, controls.watchingTheme)
        palette.buttonText: commandColor
        icon.color: commandColor
    }
    objectName: "nowPlayingTransport"
    spacing: 4
    TransportButton {
        id: backwardButton
        anchors.verticalCenter: parent.verticalCenter
        width: Math.max(implicitWidth, forwardButton.implicitWidth)
        objectName: "nowPlayingBackward"
        text: I18n.nowPlaying.seekBack; icon.source: Ui.icon("skip-back-10", controls.watchingTheme || Ui.dark)
        enabled: controls.player.canSeek; onClicked: controls.player.seekRelative(-10)
        ToolTip.visible: hovered; ToolTip.text: text
        display: controls.compactActions ? AbstractButton.IconOnly : AbstractButton.TextBesideIcon
        Accessible.name: text
    }
    TransportButton {
        id: toggleButton
        anchors.verticalCenter: parent.verticalCenter
        objectName: "nowPlayingToggle"
        text: controls.player.completed ? I18n.nowPlaying.replay : controls.player.playing ? I18n.nowPlaying.pause : I18n.nowPlaying.play
        icon.source: Ui.icon(controls.player.playing ? "pause-32" : "play-32", controls.watchingTheme || Ui.dark)
        icon.width: Ui.layout.iconPlayback * Ui.textScale; icon.height: Ui.layout.iconPlayback * Ui.textScale
        width: 56 * Ui.textScale; height: Math.max(48 * Ui.textScale, implicitHeight)
        display: AbstractButton.IconOnly
        enabled: controls.player.canPlay
        Accessible.name: text
        Accessible.description: controls.player.controlHint
        ToolTip.visible: hovered; ToolTip.text: text + " · " + controls.player.controlHint
        onClicked: controls.player.togglePlayback()
    }
    TransportButton {
        id: forwardButton
        anchors.verticalCenter: parent.verticalCenter
        width: Math.max(implicitWidth, backwardButton.implicitWidth)
        objectName: "nowPlayingForward"
        text: I18n.nowPlaying.seekForward; icon.source: Ui.icon("skip-forward-30", controls.watchingTheme || Ui.dark)
        enabled: controls.player.canSeek; onClicked: controls.player.seekRelative(30)
        ToolTip.visible: hovered; ToolTip.text: text
        display: controls.compactActions ? AbstractButton.IconOnly : AbstractButton.TextBesideIcon
        Accessible.name: text
    }
}
