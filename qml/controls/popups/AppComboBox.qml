import QtQuick
import QtQuick.Controls.FluentWinUI3
import "../scrolling"
import "../../i18n"
import "../../theme"

// Public geometry, motion and scroll adaptations; no private Fluent properties.
ComboBox {
    id: control
    property bool renderFontFamily: false
    property string enabledRole: ""
    property real popupLimit: Ui.popup.comboPopupHeight
    readonly property bool popupCoversControl: !editable && currentIndex >= 0 && currentIndex < count
    readonly property bool faceplateHidden: popupCoversControl && popup.visible
    readonly property real popupRowHeight: Math.max(Ui.popup.comboRowMinimum,
        Math.ceil(rowMetrics.height) + Ui.popup.comboTextTop + Ui.popup.comboTextBottom)
    readonly property real desiredPopupWidth: Math.max(control.width + (popupCoversControl ? 8 : 0), renderFontFamily ? 280 : 160)
    readonly property ListView popupList: list
    property Item hoveredRow: null
    property bool keyboardNavigation: false
    readonly property AppScrollBar listScrollBar: bar
    property real popupRoom: 0
    property real popupOffsetX: 0
    property real popupOffsetY: height
    property bool popupDownward: true
    property real popupInitialContentY: 0
    property real popupAnchorRatio: 0
    property real popupRevealProgress: 1
    property real closeProgress: 0
    property real surfaceOpacity: 1
    property real presenterOpacity: 0
    property bool closing: false
    // WinUI SplitOpen/CloseThemeAnimation uses a translated, symmetric clip.
    // Compensate at either edge so even the first/last row starts fully visible.
    readonly property real nearEdge: Math.min(popupAnchorRatio, 1 - popupAnchorRatio)
    readonly property real openRadius: Math.max(0.25, 0.5 - nearEdge)
    readonly property real closeRadius: Math.max(0.075, 0.15 - nearEdge)
    readonly property real revealRadius: openRadius + (1 - nearEdge - openRadius) * popupRevealProgress
    readonly property real clipRadius: revealRadius + (closeRadius - revealRadius) * closeProgress
    readonly property real clipTop: popupTargetHeight * Math.max(0, popupAnchorRatio - clipRadius)
    readonly property real clipBottom: popupTargetHeight * Math.min(1, popupAnchorRatio + clipRadius)
    readonly property real popupTargetHeight: Math.min(desiredPopupHeight, popupRoom)
    readonly property real desiredPopupHeight: Math.min(popupLimit,
        count * popupRowHeight + popup.topPadding + popup.bottomPadding)

    FontMetrics { id: rowMetrics; font: control.font }

    function placePopup() {
        const window = control.Window.window
        if (!window) return
        const margin = Ui.popup.edgeMargin
        const origin = control.mapToItem(window.contentItem, 0, 0)
        // An odd row centered on an even-height field would otherwise leave
        // half-covered pixels along every backplate and the flyout stroke.
        const dpr = control.Screen.devicePixelRatio
        const snap = value => Math.round(value * dpr) / dpr
        const available = Math.max(0, window.height - 2 * margin)
        if (popupCoversControl && available >= popupRowHeight + popup.topPadding + popup.bottomPadding) {
            const center = origin.y + control.height / 2
            const padding = popup.topPadding + popup.bottomPadding
            const maxRows = Math.max(1, Math.floor((Math.min(popupLimit, available) - padding) / popupRowHeight))
            const aboveRows = Math.max(0, Math.floor((center - margin - popup.topPadding - popupRowHeight / 2) / popupRowHeight))
            const belowRows = Math.max(0, Math.floor((window.height - margin - center - popup.bottomPadding - popupRowHeight / 2) / popupRowHeight))
            let before = Math.min(currentIndex, aboveRows, Math.floor((maxRows - 1) / 2))
            const after = Math.min(count - currentIndex - 1, belowRows, maxRows - 1 - before)
            before = Math.min(currentIndex, aboveRows, maxRows - 1 - after)
            popupRoom = Math.min(available, (before + after + 1) * popupRowHeight + padding)
            const targetY = center - popup.topPadding - (before + 0.5) * popupRowHeight
            popupOffsetY = Math.max(margin, Math.min(snap(targetY), window.height - margin - popupRoom)) - origin.y
            popupInitialContentY = (currentIndex - before) * popupRowHeight
            popupAnchorRatio = Math.max(0, Math.min(1, (center - origin.y - popupOffsetY) / popupRoom))
            popupDownward = before === 0
        } else {
            const below = Math.max(0, window.height - margin - origin.y - control.height)
            const above = Math.max(0, origin.y - margin)
            const downward = below >= desiredPopupHeight || below >= above
            popupDownward = downward
            popupRoom = Math.min(available, downward ? below : above)
            const actual = Math.min(desiredPopupHeight, popupRoom)
            const targetY = downward ? origin.y + control.height : origin.y - actual
            popupOffsetY = Math.max(margin, Math.min(snap(targetY), window.height - margin - actual)) - origin.y
            popupAnchorRatio = downward ? 0 : 1
        }
        const actualWidth = Math.min(desiredPopupWidth, window.width - 2 * margin)
        const targetX = origin.x - (popupCoversControl ? 4 : 0)
        popupOffsetX = Math.max(margin, Math.min(snap(targetX), window.width - margin - actualWidth)) - origin.x
    }
    function alignSelectedRow() {
        if (!popup.visible || closing || currentIndex < 0 || currentIndex >= count) return
        if (highlightedIndex >= 0 && highlightedIndex !== currentIndex) {
            keepCurrentVisible()
            return
        }
        popupList.forceLayout()
        if (popupCoversControl)
            popupList.contentY = popupList.originY + popupInitialContentY
        else
            popupList.positionViewAtIndex(currentIndex, popupDownward ? ListView.Beginning : ListView.End)
    }
    function keepCurrentVisible() {
        const index = highlightedIndex >= 0 ? highlightedIndex : currentIndex
        if (popup.visible && !closing && index >= 0 && index < count)
            popupList.positionViewAtIndex(index, ListView.Contain)
    }
    function refreshPopup() {
        if (!popup.visible) return
        placePopup()
        Qt.callLater(function() {
            if (popupCoversControl) alignSelectedRow()
            else keepCurrentVisible()
        })
    }
    onWidthChanged: refreshPopup()
    onHeightChanged: refreshPopup()
    onDesiredPopupHeightChanged: refreshPopup()
    onDesiredPopupWidthChanged: refreshPopup()
    onEditableChanged: refreshPopup()
    onHighlightedIndexChanged: {
        if (popup.visible && !closing && highlightedIndex >= 0) {
            keyboardNavigation = true
            Qt.callLater(keepCurrentVisible)
        }
    }
    onCurrentIndexChanged: Qt.callLater(keepCurrentVisible)
    Keys.onPressed: event => {
        if (event.key === Qt.Key_F4 || (event.key === Qt.Key_Down && (event.modifiers & Qt.AltModifier))) {
            if (popup.visible && !closing) popup.close()
            else popup.open()
            event.accepted = true
        }
    }

    // Only the visuals are hidden: keep the original control, focus and editor alive.
    contentItem.opacity: faceplateHidden ? presenterOpacity : 1
    indicator.opacity: faceplateHidden ? 1 - surfaceOpacity : 1
    background.opacity: faceplateHidden ? 1 - surfaceOpacity : 1
    popup.parent: control
    popup.height: clipBottom - clipTop
    popup.width: Math.max(0, Math.min(desiredPopupWidth,
        control.Window.window ? control.Window.window.width - 2 * Ui.popup.edgeMargin : desiredPopupWidth))
    popup.x: popupOffsetX
    // Reveal around the selected row; editable/empty fields retain edge anchoring.
    popup.y: popupOffsetY + clipTop
    popup.topMargin: Ui.popup.edgeMargin
    popup.bottomMargin: Ui.popup.edgeMargin
    popup.leftMargin: Ui.popup.edgeMargin
    popup.rightMargin: Ui.popup.edgeMargin
    popup.topPadding: Ui.popup.comboListPadding
    popup.bottomPadding: Ui.popup.comboListPadding
    popup.leftPadding: 0
    popup.rightPadding: 0

    // Only the outer window changes size. The list, delegates and scrollbar
    // keep their final geometry; input can scroll them throughout the reveal.
    popup.contentItem: Item {
        clip: true
        opacity: control.surfaceOpacity
        enabled: !control.closing
        Item {
            y: -control.clipTop - control.popup.topPadding
            width: parent.width
            height: control.popupTargetHeight
            ListView {
                id: list
                x: Ui.popup.inset
                y: control.popup.topPadding
                width: Math.max(0, parent.width - 2 * x)
                height: Math.max(0, parent.height - y - control.popup.bottomPadding)
                clip: true
                highlightMoveDuration: 0
                model: control.delegateModel
                currentIndex: control.highlightedIndex
                ScrollBar.vertical: AppScrollBar {
                    id: bar
                    objectName: "comboPopupScrollBar"
                    viewport: list
                    z: 1
                    visible: list.contentHeight > list.height
                    Accessible.name: I18n.common.optionsScrollBarAccessible
                }
            }
        }
    }

    popup.background: PopupSurface {
        anchorItem: control
        fullHeight: control.popupTargetHeight
        revealTop: control.clipTop
        opacity: control.surfaceOpacity
    }
    popup.leftInset: 0
    popup.rightInset: 0
    popup.topInset: 0
    popup.bottomInset: 0
    popup.enter: Transition {
        NumberAnimation {
            target: control
            property: "popupRevealProgress"
            from: Ui.motionEnabled ? 0 : 1
            to: 1
            duration: Ui.popup.openDuration
            easing.type: Easing.BezierSpline
            easing.bezierCurve: Ui.popup.comboCurve
        }
        SequentialAnimation {
            NumberAnimation { target: control; property: "presenterOpacity"; from: 1; to: 0.5; duration: Ui.popup.comboFadeDuration }
            PropertyAction { target: control; property: "presenterOpacity"; value: 0 }
        }
    }
    popup.exit: Transition {
        NumberAnimation {
            target: control
            property: "closeProgress"
            from: 0; to: 1
            duration: Ui.popup.comboCloseDuration
            easing.type: Easing.BezierSpline
            easing.bezierCurve: Ui.popup.comboCurve
        }
        SequentialAnimation {
            PauseAnimation { duration: Ui.popup.comboFadeDelay }
            ParallelAnimation {
                NumberAnimation { target: control; property: "surfaceOpacity"; to: 0; duration: Ui.popup.comboFadeDuration }
                NumberAnimation { target: control; property: "presenterOpacity"; to: 1; duration: Ui.popup.comboFadeDuration }
            }
        }
    }

    delegate: ItemDelegate {
        id: itemDelegate
        required property var model
        required property int index
        enabled: control.enabledRole.length === 0 || !control.model
            || !control.model[index] || control.model[index][control.enabledRole] !== false

        width: control.popupList ? control.popupList.width : control.width
        font: control.font
        // Keep the whole row interactive, including the gap between backplates.
        topInset: Ui.popup.comboOptionInset
        bottomInset: Ui.popup.comboOptionInset
        leftInset: Ui.popup.comboOptionInset
        rightInset: Ui.popup.comboOptionInset
        topPadding: Ui.popup.comboTextTop
        bottomPadding: Ui.popup.comboTextBottom
        leftPadding: Ui.popup.comboTextInset
        rightPadding: Ui.popup.comboTextInset + (bar.visible ? bar.implicitWidth : 0)
        implicitHeight: control.popupRowHeight
        highlighted: control.keyboardNavigation ? control.highlightedIndex === index : control.hoveredRow === itemDelegate
        // QQuickComboBox::itemHovered scrolls partially visible delegates into view.
        // Keep pointer feedback separate from the index used for keyboard navigation.
        hoverEnabled: false
        HoverHandler {
            enabled: control.hoverEnabled && itemDelegate.enabled && !control.closing
            onHoveredChanged: {
                if (hovered) {
                    control.hoveredRow = itemDelegate
                    control.keyboardNavigation = false
                } else if (control.hoveredRow === itemDelegate) {
                    control.hoveredRow = null
                }
            }
        }

        background: PopupOption {
            objectName: "comboPopupHighlight"
            combo: true
            selected: control.currentIndex === itemDelegate.index
            over: itemDelegate.highlighted
            pressed: itemDelegate.down
            keyboard: control.keyboardNavigation && itemDelegate.highlighted && control.popup.opened
                && control.visualFocus
        }
        Rectangle {
            objectName: "comboSelectionIndicator"
            visible: control.currentIndex === itemDelegate.index
            x: Ui.popup.comboOptionInset + 1; anchors.verticalCenter: parent.verticalCenter
            width: 3; height: 16; radius: 1.5
            color: !itemDelegate.enabled ? Ui.palette.disabledText : Ui.highContrast ? Ui.colors.highlightedText : Ui.palette.accentColor
            transform: Scale {
                origin.y: 8
                yScale: itemDelegate.down ? 0.625 : 1
                Behavior on yScale {
                    enabled: Ui.motionEnabled
                    NumberAnimation { duration: Ui.popup.comboIndicatorDuration; easing.type: Easing.BezierSpline; easing.bezierCurve: Ui.popup.comboCurve }
                }
            }
        }
        contentItem: Label {
            id: itemLabel
            text: control.textAt(itemDelegate.index) || (itemDelegate.model && control.textRole ? itemDelegate.model[control.textRole] : (typeof itemDelegate.modelData === "string" ? itemDelegate.modelData : ""))
            color: !itemDelegate.enabled ? Ui.palette.disabledText
                : Ui.highContrast && (itemDelegate.highlighted || control.currentIndex === itemDelegate.index)
                    ? Ui.colors.highlightedText : itemDelegate.down ? Ui.palette.secondaryText : Ui.palette.textColor
            // An empty family is an explicit override, not font inheritance.
            font.family: control.renderFontFamily ? itemLabel.text : itemDelegate.font.family
            elide: Text.ElideRight
            verticalAlignment: Text.AlignVCenter
        }
    }

    Component.onCompleted: {
        if (contentItem) {
            contentItem.Keys.onPressed.connect(function(event) {
                if (event.key === Qt.Key_F4 || (event.key === Qt.Key_Down && (event.modifiers & Qt.AltModifier))) {
                    if (popup.visible && !closing) popup.close()
                    else popup.open()
                    event.accepted = true
                }
            })
        }
    }
    Connections {
        target: control.popup
        function onAboutToShow() {
            control.hoveredRow = null
            control.keyboardNavigation = false
            control.closing = false
            control.closeProgress = 0
            control.surfaceOpacity = 1
            control.placePopup()
        }
        function onVisibleChanged() {
            if (control.popup.visible)
                Qt.callLater(control.alignSelectedRow)
        }
        function onAboutToHide() { control.closing = true }
        function onClosed() { control.closing = false; control.hoveredRow = null }
    }
    Connections {
        target: control.Window.window
        function onWidthChanged() { control.refreshPopup() }
        function onHeightChanged() { control.refreshPopup() }
    }
}
