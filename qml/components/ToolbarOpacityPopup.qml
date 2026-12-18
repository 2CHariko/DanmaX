import QtQuick
import QtQuick.Controls.FluentWinUI3
import QtQuick.Layouts
import "../theme"
import "../i18n"

Rectangle {
    id: opacityPopup
    required property QtObject backend
    required property real maximumWidth
    readonly property bool interactionHeld: opacitySlider.pressed
    objectName: "toolbarOpacityPopup"
    visible: false
    anchors.topMargin: 4
    anchors.horizontalCenter: parent.horizontalCenter
    width: Math.min(220 * Ui.textScale, Math.max(0, opacityPopup.maximumWidth - 12))
    height: 48
    radius: 8
    color: Ui.dark ? "#262626" : "#FFFFFF"
    border.width: 1
    border.color: Ui.cardBorder

    RowLayout {
        anchors.fill: parent
        anchors.margins: 10
        spacing: 8

        FluentIcon {
            source: Ui.icon("transparency-square")
            visible: !Ui.highContrast
            Layout.preferredWidth: 18
            Layout.preferredHeight: 18
            fillMode: Image.PreserveAspectFit
            Layout.alignment: Qt.AlignVCenter
        }

        Slider {
            id: opacitySlider
            objectName: "toolbarOpacitySlider"
            Layout.fillWidth: true
            from: 0.05
            to: 1.0
            stepSize: 0.05
            Accessible.name: I18n.toolbar.opacityTitle
            value: opacityPopup.backend && opacityPopup.backend.settings.values.opacity ? opacityPopup.backend.settings.values.opacity : 0.85
            onMoved: {
                if (opacityPopup.backend) {
                    opacityPopup.backend.settings.setValue("opacity", Math.round(value * 100) / 100)
                }
            }
        }

        Label {
            text: Math.round(opacitySlider.value * 100) + "%"
            font.pixelSize: Ui.captionSize
            color: Ui.textColor
            Layout.preferredWidth: Math.max(32, implicitWidth)
        }
    }
}
