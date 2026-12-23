import QtQuick
import QtQuick.Controls.FluentWinUI3
import "../theme"

// Modal content uses a solid reading surface. Keep Qt's focus trap, native
// button roles, accessibility, and separate popup window over embedded video.
Dialog {
    id: dialog
    parent: Overlay.overlay
    anchors.centerIn: parent
    modal: true
    focus: true
    closePolicy: Popup.CloseOnEscape
    padding: Ui.dialogPadding
    topPadding: Ui.dialogTitleGap
    bottomPadding: Ui.dialogPadding
    leftInset: 0
    rightInset: 0
    topInset: 0
    bottomInset: 0
    enter.enabled: Ui.motionEnabled
    exit.enabled: Ui.motionEnabled
    Overlay.modal: Rectangle { color: Ui.dialogScrim }
    header: Label {
        visible: text.length > 0
        text: dialog.title
        textFormat: Text.PlainText
        elide: Text.ElideRight
        font.pixelSize: Ui.dialogTitleSize
        font.weight: Font.DemiBold
        color: Ui.textColor
        topPadding: Ui.dialogPadding
        leftPadding: Math.max(Ui.dialogPadding, dialog.leftPadding)
        rightPadding: Math.max(Ui.dialogPadding, dialog.rightPadding)
        Accessible.role: Accessible.Heading
    }
    background: Rectangle {
        id: plate
        radius: Ui.overlayRadius
        color: Ui.dialogSurface
        border.width: Ui.highContrast ? 2 : 1
        border.color: Ui.popupBorder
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
