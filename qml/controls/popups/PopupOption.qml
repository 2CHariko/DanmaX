import QtQuick
import "../../theme"

// Shared backplate. The owning ItemDelegate/MenuItem retains focus and activation.
Rectangle {
    required property bool selected
    required property bool over
    required property bool pressed
    required property bool keyboard
    property bool watching: false
    property bool combo: false
    radius: combo ? Ui.popup.comboOptionRadius : Ui.layout.controlRadius
    // WinUI ComboBoxItem maps SelectedPressed and SelectedDisabled
    // to Secondary, and PointerOverSelected and SelectedUnfocused to Tertiary.
    color: {
        if (combo && selected)
            return enabled && !pressed && (over || !Window.active) ? Ui.palette.subtleTertiary : Ui.palette.subtleSecondary
        if (!enabled) return "transparent"
        if (watching && !Ui.highContrast)
            return pressed ? Ui.popup.watchingPressed : over ? Ui.popup.watchingHover : "transparent"
        if (pressed) return Ui.palette.subtleTertiary
        return over || selected ? Ui.palette.subtleSecondary : "transparent"
    }
    border.width: keyboard && enabled ? 2 : 0
    border.color: Ui.highContrast ? Ui.colors.highlightedText : watching ? Ui.palette.playbackText : Ui.popup.focus
    Behavior on color {
        enabled: !combo && Ui.motionEnabled
        ColorAnimation { duration: Ui.motion.hoverColorDuration }
    }
}
