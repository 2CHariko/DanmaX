import QtQuick
import QtQuick.Controls.FluentWinUI3
import "../scrolling"
import "../../i18n"
import "../../theme"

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
    margins: Ui.popup.flyoutEdgeMargin
    padding: Ui.popup.flyoutPadding
    topPadding: Ui.popup.flyoutTopPadding
    bottomPadding: Ui.popup.flyoutBottomPadding
    leftInset: 0; rightInset: 0; topInset: 0; bottomInset: 0
    x: motion.offsetX
    y: motion.offsetY
    height: motion.extent
    opacity: Math.min(1, motion.progress * 3)
    implicitWidth: Math.min(motion.maxWidth, Math.max(Ui.popup.flyoutMinWidth,
        Math.ceil(body.implicitWidth + leftPadding + rightPadding)))
    implicitHeight: body.implicitHeight + topPadding + bottomPadding
    onAboutToShow: viewport.contentY = 0
    function reveal(item) {
        const top = item.mapToItem(viewport.contentItem, 0, 0).y
        viewport.contentY = Math.max(0, Math.min(top, Math.max(viewport.contentY,
            top + item.height - viewport.height)))
    }
    background: PopupSurface {
        chromaLimit: Ui.popup.flyoutChromaLimit
        watchingTheme: flyout.watchingTheme
        anchorItem: flyout.anchorItem
        fullHeight: motion.fullHeight
        revealTop: -motion.bodyY
    }
    enter: motion.opening
    exit: motion.closing
    contentItem: PopupMotion {
        id: motion
        popup: flyout
        anchorItem: flyout.anchorItem
        Flickable {
            id: viewport
            objectName: "flyoutViewport"
            width: motion.width
            height: motion.bodyHeight
            y: motion.bodyY
            contentWidth: width
            contentHeight: flyout.body.implicitHeight
            interactive: contentHeight > height
            boundsBehavior: Flickable.StopAtBounds
            clip: true
            Item {
                width: viewport.width
                height: viewport.contentHeight
                data: [flyout.body]
            }
            ScrollBar.vertical: AppScrollBar {
                viewport: viewport
                parent: motion.parent
                wheelRegion: motion.parent
                y: motion.y + viewport.y
                visible: flyout.opened && viewport.interactive
                watchingTheme: flyout.watchingTheme
                Accessible.name: I18n.common.optionsScrollBarAccessible
            }
        }
    }
}
