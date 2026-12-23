import QtQuick
import QtQuick.Controls.FluentWinUI3
import "../../theme"

Label {
    id: header
    required property bool watchingTheme
    required property real scrollTextInset
    textFormat: Text.PlainText
    leftPadding: Ui.popup.menuItemMarginX + Ui.popup.menuItemInset
    rightPadding: leftPadding + scrollTextInset
    topPadding: 6
    bottomPadding: 8
    font.pixelSize: Ui.layout.captionSize
    color: watchingTheme ? Ui.palette.playbackSecondary : Ui.palette.secondaryText
    elide: Text.ElideRight
    Accessible.name: text
    ToolTip.visible: hover.hovered && truncated
    ToolTip.text: text
    ToolTip.delay: 400
    HoverHandler { id: hover }
    background: Item {
        AppMenuSeparator {
            anchors.bottom: parent.bottom
            width: parent.width
            watchingTheme: header.watchingTheme
        }
    }
}
