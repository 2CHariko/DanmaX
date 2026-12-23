import QtQuick
import QtQuick.Controls.FluentWinUI3
import "../../theme"

MenuSeparator {
    property bool watchingTheme: false
    verticalPadding: Ui.popup.menuSeparatorPadding
    contentItem: Rectangle {
        implicitHeight: 1
        color: watchingTheme && !Ui.highContrast ? Ui.popup.watchingDivider : Ui.popup.menuDivider
    }
}
