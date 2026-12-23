import QtQuick
import "../../theme"

// The host owns its message, accessible role, wrapping and actions.
Rectangle {
    property bool critical: false
    property bool watching: false
    implicitHeight: Ui.layout.infoBarMinHeight
    radius: Ui.layout.controlRadius
    color: critical ? (watching ? Ui.palette.playbackErrorFill : Ui.palette.errorFill) : Ui.palette.cautionFill
    border.width: Ui.highContrast ? 2 : 1
    border.color: watching ? Ui.palette.playbackBorder : Ui.palette.cardBorder
}
