import QtQuick
import QtQuick.Controls.FluentWinUI3
import "../theme"
import "../i18n"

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
    topPadding: 2
    bottomPadding: 2
    leftPadding: 4
    // Menu sizes its actions to the full contentItem width. Keep the gutter
    // outside it so overflow never changes row widths or feeds back into height.
    rightPadding: 4 + Ui.scrollInset(menuBar.implicitWidth)
    leftInset: 0
    rightInset: 0
    topInset: 0
    bottomInset: 0
    margins: Ui.flyoutEdgeMargin
    background: PopupSurface { watchingTheme: menu.watchingTheme }
    enter: motion.opening
    exit: motion.closing
    contentItem: PopupMotion {
        id: motion
        popup: menu
        anchorItem: menu.anchorItem
        implicitWidth: Math.ceil(200 * Ui.textScale)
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
                parent: motion.parent
                wheelRegion: motion.parent
                y: motion.y + list.y
                visible: menu.opened && list.interactive
                watchingTheme: menu.watchingTheme
                Accessible.name: I18n.common.optionsScrollBarAccessible
            }
            header: Label {
                width: list.width
                height: menu.headerText.length ? implicitHeight : 0
                visible: height > 0
                text: menu.headerText
                textFormat: Text.PlainText
                elide: Text.ElideRight
                leftPadding: Ui.menuItemInset; rightPadding: Ui.menuItemInset
                topPadding: 6; bottomPadding: 8
                font.pixelSize: Ui.captionSize
                color: menu.watchingTheme ? Ui.playbackSecondary : Ui.secondaryText
                background: Item {
                    Rectangle {
                        anchors.bottom: parent.bottom
                        width: parent.width; height: 1
                        color: menu.watchingTheme ? Ui.playbackBorder : Ui.popupBorder
                    }
                }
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
