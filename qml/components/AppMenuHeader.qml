import QtQuick
import QtQuick.Controls.FluentWinUI3
import "../theme"

Label {
    id: header
    required property bool watchingTheme
    required property real scrollTextInset
    textFormat: Text.PlainText
    leftPadding: Ui.menuItemMarginX + Ui.menuItemInset
    rightPadding: leftPadding + scrollTextInset
    topPadding: 6
    bottomPadding: 8
    font.pixelSize: Ui.captionSize
    color: watchingTheme ? Ui.playbackSecondary : Ui.secondaryText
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
