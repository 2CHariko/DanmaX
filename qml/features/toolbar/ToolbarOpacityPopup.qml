import QtQuick
import QtQuick.Controls.FluentWinUI3
import QtQuick.Layouts
import "../../controls/icons"
import "../../controls/popups"
import "../../i18n"
import "../../theme"

PopupSurface {
    id: opacityPopup
    required property QtObject settings
    required property real maximumWidth
    readonly property bool interactionHeld: opacitySlider.pressed
    objectName: "toolbarOpacityPopup"
    visible: false
    anchors.topMargin: 4
    anchors.horizontalCenter: parent.horizontalCenter
    width: Math.min(220 * Ui.textScale, Math.max(0, opacityPopup.maximumWidth - 12))
    height: 48
    // The non-activating toolbar window has no space for an external shadow.
    shadowEnabled: false

    RowLayout {
        anchors.fill: parent
        anchors.margins: 10
        spacing: 8

        FluentIcon {
            source: Ui.icon("transparency-square-16")
            contrastColor: Ui.colors.windowText
            Layout.preferredWidth: Ui.layout.iconCompact
            Layout.preferredHeight: Ui.layout.iconCompact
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
            value: opacityPopup.settings && opacityPopup.settings.values.opacity ? opacityPopup.settings.values.opacity : 0.85
            onMoved: {
                if (opacityPopup.settings) {
                    opacityPopup.settings.setValue("opacity", Math.round(value * 100) / 100)
                }
            }
        }

        Label {
            text: Math.round(opacitySlider.value * 100) + "%"
            font.pixelSize: Ui.layout.captionSize
            color: Ui.palette.textColor
            Layout.preferredWidth: Math.max(32, implicitWidth)
        }
    }
}
