import QtQuick
import QtQuick.Controls.FluentWinUI3
import "../scrolling"
import "../../i18n"
import "../../theme"

Menu {
    id: menu
    property bool watchingTheme: false
    property Item anchorItem: null
    property string headerText: ""
    property bool keyboardOpen: false
    readonly property real revealProgress: motion.progress
    popupType: Ui.embeddedVideoActive ? Popup.Window : Popup.Item
    x: motion.offsetX
    y: motion.offsetY
    height: motion.extent
    opacity: Math.min(1, motion.progress * 3)
    readonly property real scrollTextInset: list.interactive ? menuBar.implicitWidth : 0
    padding: Ui.highContrast ? 2 : 1
    topPadding: padding + Ui.popup.menuPresenterPadding
    bottomPadding: topPadding
    leftPadding: padding
    rightPadding: padding
    implicitWidth: {
        let preferred = headerText.length && list.headerItem ? list.headerItem.implicitWidth : 0
        for (let i = 0; i < count; ++i) {
            const entry = itemAt(i)
            if (entry && entry.height > 0)
                preferred = Math.max(preferred, entry.implicitWidth)
        }
        return Math.min(motion.maxWidth, Math.max(Ui.popup.flyoutMinWidth,
            Math.ceil(preferred + leftPadding + rightPadding)))
    }
    leftInset: 0
    rightInset: 0
    topInset: 0
    bottomInset: 0
    margins: Ui.popup.flyoutEdgeMargin
    background: PopupSurface {
        chromaLimit: Ui.popup.menuChromaLimit
        watchingTheme: menu.watchingTheme
        anchorItem: menu.anchorItem
        fullHeight: motion.fullHeight
        revealTop: -motion.bodyY
    }
    enter: motion.opening
    exit: motion.closing
    contentItem: PopupMotion {
        id: motion
        popup: menu
        anchorItem: menu.anchorItem
        implicitHeight: list.contentHeight
        ListView {
            id: list
            width: motion.width
            height: motion.bodyHeight
            y: motion.bodyY
            model: menu.contentModel
            currentIndex: menu.currentIndex
            interactive: contentHeight > height
            keyNavigationEnabled: false
            ScrollBar.vertical: AppScrollBar {
                id: menuBar
                viewport: list
                // Direct children of Menu.contentItem are treated as menu entries by Qt.
                parent: motion.parent
                wheelRegion: motion.parent
                y: motion.y + list.y
                z: 1
                visible: menu.opened && list.interactive
                watchingTheme: menu.watchingTheme
                Accessible.name: I18n.common.optionsScrollBarAccessible
            }
            header: AppMenuHeader {
                objectName: "menuHeader"
                width: list.width
                height: menu.headerText.length ? implicitHeight : 0
                visible: height > 0
                text: menu.headerText
                watchingTheme: menu.watchingTheme
                scrollTextInset: menu.scrollTextInset
            }
        }
    }
    onAboutToShow: {
        currentIndex = -1
        list.forceLayout()
        list.positionViewAtBeginning()
    }
    onOpened: {
        if (!keyboardOpen || currentIndex >= 0) return
        for (let i = 0; i < count; ++i) {
            const item = itemAt(i)
            if (item && item.visible && item.enabled && item instanceof MenuItem) {
                currentIndex = i
                item.forceActiveFocus(Qt.TabFocusReason)
                break
            }
        }
    }
}
