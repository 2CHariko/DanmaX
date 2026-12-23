import QtQuick
import QtQuick.Controls.FluentWinUI3
import "../theme"

MenuItem {
    id: command
    readonly property bool watching: menu ? menu.watchingTheme : false
    // Only inset the backplate. Qt owns the entire interactive row.
    leftInset: Ui.menuItemMarginX
    rightInset: Ui.menuItemMarginX
    topInset: Ui.menuItemMarginY
    bottomInset: Ui.menuItemMarginY
    leftPadding: leftInset + Ui.menuItemInset
    rightPadding: rightInset + Ui.menuItemInset + (menu ? menu.scrollTextInset : 0)
    topPadding: topInset + Ui.menuItemTop
    bottomPadding: bottomInset + Ui.menuItemBottom
    implicitTextPadding: checkable ? Ui.menuCheckColumn : 0
    palette.text: Ui.commandColor(enabled, watching)
    background: PopupOption {
        selected: false
        watching: command.watching
        over: command.highlighted || command.hovered
        pressed: command.down
        keyboard: command.visualFocus
    }
}
