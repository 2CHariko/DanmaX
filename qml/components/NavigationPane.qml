import QtQuick
import QtQuick.Controls.FluentWinUI3
import QtQuick.Layouts
import "../theme"
import "../i18n"

ColumnLayout {
    id: nav
    property bool compact: false
    property int selected: 0
    property Item focusedEntry: null
    function moveFocus(entry, delta) {
        const total = primary.count + secondary.count
        const start = entry.index + (entry.footer ? primary.count : 0)
        const next = (start + delta + total) % total
        const target = next < primary.count ? primary.itemAt(next) : secondary.itemAt(next - primary.count)
        if (target) target.forceActiveFocus(Qt.TabFocusReason)
    }
    required property bool motionEnabled
    readonly property bool indicatorMoving: selectionPill.moving
    onWidthChanged: selectionPill.settle()
    onHeightChanged: selectionPill.settle()
    function findItem(page) {
        for (const group of [primary, secondary]) {
            for (let i = 0; i < group.count; ++i) {
                const item = group.itemAt(i)
                if (item && item.modelData.page === page) return item
            }
        }
        return null
    }
    // The shared indicator overlays both groups without becoming a layout row.
    NavigationIndicator {
        id: selectionPill
        parent: nav.parent
        x: nav.x + 4
        visible: nav.visible && !Ui.highContrast
        motionEnabled: nav.motionEnabled
        targetItem: nav.findItem(nav.selected)
        color: targetItem ? targetItem.palette.accent : Ui.accentColor
    }
    property bool showBrandHeader: true
    signal startSystemMove()
    signal toggleMaximized()
    signal navigate(int page)
    spacing: 4

    component NavigationItem: ItemDelegate {
        id: delegate
        required property var modelData
        required property int index
        required property bool footer
        // Qt 6.11 FluentWinUI3 normally paints an independent pill per delegate.
        Binding {
            target: delegate.background?.selector ?? null
            property: "opacity"
            value: 0
            when: target !== null && !Ui.highContrast
        }
        objectName: "navigation" + modelData.page
        Layout.fillWidth: true
        Layout.preferredHeight: Math.max(Ui.navigationItemHeight, implicitHeight)
        text: modelData.title
        icon.source: Ui.icon(modelData.icon)
        icon.width: Ui.navigationIconSize
        icon.height: Ui.navigationIconSize
        spacing: Ui.navigationIconGap
        leftPadding: nav.compact ? Math.max(0, (width - icon.width) / 2) : 16
        rightPadding: nav.compact ? leftPadding : 12
        display: nav.compact ? AbstractButton.IconOnly : AbstractButton.TextBesideIcon
        highlighted: nav.selected === modelData.page
        activeFocusOnTab: nav.focusedEntry ? nav.focusedEntry === delegate : highlighted
        onActiveFocusChanged: {
            if (activeFocus) nav.focusedEntry = delegate
            else if (nav.focusedEntry === delegate) nav.focusedEntry = null
        }
        Keys.onUpPressed: nav.moveFocus(delegate, -1)
        Keys.onDownPressed: nav.moveFocus(delegate, 1)
        Keys.onReturnPressed: click()
        Keys.onEnterPressed: click()
        Rectangle {
            visible: Ui.highContrast && delegate.highlighted
            x: 4
            anchors.verticalCenter: parent.verticalCenter
            width: 4
            height: 18
            radius: 2
            color: delegate.hovered ? Ui.colors.highlightedText : Ui.colors.windowText
            Accessible.ignored: true
        }
        Accessible.name: modelData.title
        Accessible.selected: highlighted
        ToolTip.visible: hovered && nav.compact
        ToolTip.text: text
        onClicked: nav.navigate(modelData.page)
    }

    Item {
        visible: nav.showBrandHeader
        Layout.fillWidth: true
        Layout.preferredHeight: Math.max(36, brandLabel.implicitHeight + 8)
        Layout.bottomMargin: 4
        MouseArea {
            anchors.fill: parent
            onPressed: nav.startSystemMove()
            onDoubleClicked: nav.toggleMaximized()
        }
        RowLayout {
            anchors.fill: parent
            spacing: 10
            Item {
                Layout.preferredWidth: nav.compact ? parent.width : 28
                Layout.fillHeight: true
                Image {
                    anchors.centerIn: parent
                    width: 20
                    height: 20
                    source: "qrc:/branding/DanmaX.png"
                    fillMode: Image.PreserveAspectFit
                    mipmap: true
                    Accessible.ignored: true
                }
            }
            Label {
                id: brandLabel
                visible: !nav.compact
                text: I18n.nav.appTitle
                font.pixelSize: Ui.subtitleSize
                font.weight: Font.DemiBold
                color: Ui.textColor
                Layout.fillWidth: true
                elide: Text.ElideRight
            }
        }
    }
    Repeater {
        id: primary
        model: [
            { title: I18n.nav.home, icon: "home", page: 0 },
            { title: I18n.nav.play, icon: "play", page: 1 },
            { title: I18n.nav.media, icon: "window", page: 5 }
        ]
        NavigationItem { footer: false }
    }
    Item { Layout.fillHeight: true }
    Repeater {
        id: secondary
        model: [
            { title: I18n.nav.logs, icon: "logs", page: 2 },
            { title: I18n.nav.about, icon: "info", page: 4 },
            { title: I18n.nav.settings, icon: "settings", page: 3 }
        ]
        NavigationItem { footer: true }
    }
}
