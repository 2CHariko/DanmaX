import QtQuick
import QtQuick.Effects
import "../theme"

Item {
    required property real radius
    property bool dialog: false
    RectangularShadow {
        anchors.fill: parent
        radius: parent.radius
        blur: parent.dialog ? 12 : 2
        offset.y: parent.dialog ? 4 : 1
        color: Ui.popupAmbientColor
    }
    RectangularShadow {
        anchors.fill: parent
        radius: parent.radius
        blur: parent.dialog ? 48 : Ui.popupShadowBlur
        offset.y: parent.dialog ? 20 : Ui.popupShadowOffset
        color: Ui.popupShadowColor
    }
}
