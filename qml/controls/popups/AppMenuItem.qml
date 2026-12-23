import QtQuick
import QtQuick.Controls.FluentWinUI3
import "../../theme"

MenuItem {
    id: command
    readonly property bool watching: menu ? menu.watchingTheme : false
    // Only inset the backplate. Qt owns the entire interactive row.
    leftInset: Ui.popup.menuItemMarginX
    rightInset: Ui.popup.menuItemMarginX
    topInset: Ui.popup.menuItemMarginY
    bottomInset: Ui.popup.menuItemMarginY
    leftPadding: leftInset + Ui.popup.menuItemInset
    rightPadding: rightInset + Ui.popup.menuItemInset + (menu ? menu.scrollTextInset : 0)
    topPadding: topInset + Ui.popup.menuItemTop
    bottomPadding: bottomInset + Ui.popup.menuItemBottom
    implicitTextPadding: checkable ? Ui.popup.menuCheckColumn : 0
    palette.text: Ui.palette.commandColor(enabled, watching)
    background: PopupOption {
        selected: false
        watching: command.watching
        over: command.highlighted || command.hovered
        pressed: command.down
        keyboard: command.visualFocus
    }
}
