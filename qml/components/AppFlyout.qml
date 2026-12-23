import QtQuick
import QtQuick.Controls.FluentWinUI3
import "../theme"

Popup {
    id: flyout
    required property Item anchorItem
    required property Item body
    property bool watchingTheme: false
    property bool keyboardOpen: false
    parent: anchorItem
    focus: true
    popupType: Ui.embeddedVideoActive ? Popup.Window : Popup.Item
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutsideParent
    margins: Ui.flyoutEdgeMargin
    padding: Ui.flyoutPadding
    leftInset: 0; rightInset: 0; topInset: 0; bottomInset: 0
    x: motion.offsetX
    y: motion.offsetY
    height: motion.extent
    opacity: Math.min(1, motion.progress * 3)
    implicitWidth: Math.max(200, Math.min(240 * Ui.textScale, body.implicitWidth + 2 * padding))
    implicitHeight: body.implicitHeight + 2 * padding
    background: PopupSurface { watchingTheme: flyout.watchingTheme }
    enter: motion.opening
    exit: motion.closing
    contentItem: PopupMotion {
        id: motion
        popup: flyout
        anchorItem: flyout.anchorItem
        centered: true
        Item {
            width: motion.width
            height: motion.bodyHeight
            y: motion.bodyY
            data: [flyout.body]
        }
    }
}
