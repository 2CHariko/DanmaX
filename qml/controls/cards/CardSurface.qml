import QtQuick
import "../../theme"

Rectangle {
    property bool hovered: false
    property bool pressed: false
    property bool keyboardFocus: false
    radius: Ui.layout.cardRadius
    color: pressed ? Ui.palette.cardBackgroundPressed : hovered ? Ui.palette.cardBackgroundHover : Ui.palette.cardBackground
    border.width: keyboardFocus ? 2 : 1
    border.color: keyboardFocus ? Ui.palette.accentColor : Ui.palette.cardBorder
    Behavior on color {
        enabled: Ui.motionEnabled
        ColorAnimation { duration: Ui.motion.hoverColorDuration }
    }
}
