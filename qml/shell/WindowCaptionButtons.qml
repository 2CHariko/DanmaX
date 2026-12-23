import QtQuick
import QtQuick.Controls.FluentWinUI3
import QtQuick.Layouts
import "../i18n"
import "../theme"

RowLayout {
    id: captionButtons
    property bool watchingTheme: false
    spacing: 0
    property alias minBtn: minBtn
    property alias maxBtn: maxBtn
    property alias closeBtn: closeBtn
    readonly property Window win: Window.window
    readonly property bool isMaximized: win ? win.visibility === Window.Maximized : false

    component CaptionButton: ToolButton {
        Layout.preferredWidth: 46
        Layout.preferredHeight: 32
        icon.width: Ui.layout.iconCompact
        icon.height: Ui.layout.iconCompact
        display: AbstractButton.IconOnly
        activeFocusOnTab: true
        palette.buttonText: captionButtons.watchingTheme ? Ui.palette.playbackText : Ui.colors.buttonText
        palette.button: captionButtons.watchingTheme ? Ui.palette.playbackSurface : Ui.colors.button
        Accessible.name: text
        ToolTip.visible: hovered
        ToolTip.text: text
    }
    CaptionButton {
        id: minBtn
        objectName: "captionMinimize"
        text: I18n.window.minimize
        icon.source: Ui.icon("subtract-16", captionButtons.watchingTheme || Ui.dark)
        onClicked: if (captionButtons.win) captionButtons.win.showMinimized()
    }
    CaptionButton {
        id: maxBtn
        objectName: "captionMaximize"
        text: captionButtons.isMaximized ? I18n.window.restore : I18n.window.maximize
        icon.source: Ui.icon(captionButtons.isMaximized ? "square-multiple-16" : "square-16", captionButtons.watchingTheme || Ui.dark)
        onClicked: {
            if (captionButtons.win) {
                if (captionButtons.isMaximized) captionButtons.win.showNormal()
                else captionButtons.win.showMaximized()
            }
        }
    }
    CaptionButton {
        id: closeBtn
        objectName: "captionClose"
        text: I18n.window.close
        icon.source: Ui.icon("dismiss-16", captionButtons.watchingTheme || Ui.dark)
        icon.color: hovered || down ? Ui.palette.captionCloseText : captionButtons.watchingTheme ? Ui.palette.playbackText : Ui.palette.textColor
        background: Rectangle {
            color: closeBtn.down ? Ui.palette.captionClosePressed
                : closeBtn.hovered ? Ui.palette.captionCloseHover : "transparent"
            border.width: closeBtn.visualFocus ? 2 : 0
            border.color: closeBtn.palette.accent
        }
        onClicked: if (captionButtons.win) captionButtons.win.close()
    }
}
