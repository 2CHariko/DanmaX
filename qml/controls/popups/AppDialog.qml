import QtQuick
import QtQuick.Controls.FluentWinUI3
import "../../theme"

// Modal content uses a solid reading surface. Keep Qt's focus trap, native
// button roles, accessibility, and separate popup window over embedded video.
Dialog {
    id: dialog
    parent: Overlay.overlay
    anchors.centerIn: parent
    modal: true
    palette.window: Ui.popup.dialogBase
    focus: true
    closePolicy: Popup.CloseOnEscape
    padding: Ui.popup.dialogPadding
    topPadding: Ui.popup.dialogTitleGap
    bottomPadding: Ui.popup.dialogPadding
    leftInset: 0
    rightInset: 0
    topInset: 0
    bottomInset: 0
    enter.enabled: Ui.motionEnabled
    exit.enabled: Ui.motionEnabled
    Overlay.modal: Rectangle { color: Ui.popup.dialogScrim }
    header: Label {
        visible: text.length > 0
        text: dialog.title
        textFormat: Text.PlainText
        elide: Text.ElideRight
        font.pixelSize: Ui.popup.dialogTitleSize
        font.weight: Font.DemiBold
        color: Ui.palette.textColor
        topPadding: Ui.popup.dialogPadding
        leftPadding: Math.max(Ui.popup.dialogPadding, dialog.leftPadding)
        rightPadding: Math.max(Ui.popup.dialogPadding, dialog.rightPadding)
        Accessible.role: Accessible.Heading
    }
    background: Rectangle {
        id: plate
        radius: Ui.layout.overlayRadius
        color: Ui.popup.dialogSurface
        border.width: Ui.highContrast ? 2 : 1
        border.color: Ui.popup.border
        Loader {
            anchors.fill: parent
            z: -1
            active: dialog.visible && dialog.popupType === Popup.Item && !Ui.highContrast
                && GraphicsInfo.api !== GraphicsInfo.Software && GraphicsInfo.api !== GraphicsInfo.Null
                && GraphicsInfo.api !== GraphicsInfo.Unknown
            sourceComponent: PopupShadow { radius: plate.radius; dialog: true }
        }
    }
}
