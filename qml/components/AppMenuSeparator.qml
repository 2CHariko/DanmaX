import QtQuick
import QtQuick.Controls.FluentWinUI3
import "../theme"

MenuSeparator {
    property bool watchingTheme: false
    verticalPadding: Ui.menuSeparatorPadding
    contentItem: Rectangle {
        implicitHeight: 1
        color: watchingTheme && !Ui.highContrast ? Ui.watchingDivider : Ui.menuDivider
    }
}
