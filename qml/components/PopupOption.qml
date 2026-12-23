import QtQuick
import "../theme"

// Shared backplate. The owning ItemDelegate/MenuItem retains focus and activation.
Rectangle {
    required property bool selected
    required property bool over
    required property bool pressed
    required property bool keyboard
    property bool watching: false
    property bool combo: false
    radius: combo ? Ui.comboOptionRadius : Ui.controlRadius
    // WinUI ComboBoxItem maps SelectedPressed and SelectedDisabled
    // to Secondary, and PointerOverSelected and SelectedUnfocused to Tertiary.
    color: {
        if (combo && selected)
            return enabled && !pressed && (over || !Window.active) ? Ui.comboTertiaryFill : Ui.popupItemHover
        if (!enabled) return "transparent"
        if (watching && !Ui.highContrast)
            return pressed ? Ui.watchingPressed : over ? Ui.watchingHover : "transparent"
        if (pressed) return combo ? Ui.comboTertiaryFill : Ui.popupItemPressed
        return over || selected ? Ui.popupItemHover : "transparent"
    }
    border.width: keyboard && enabled ? 2 : 0
    border.color: Ui.highContrast ? Ui.colors.highlightedText : watching ? Ui.playbackText : Ui.popupFocus
    Behavior on color {
        enabled: !combo && Ui.motionEnabled
        ColorAnimation { duration: Ui.hoverColorDuration }
    }
}
