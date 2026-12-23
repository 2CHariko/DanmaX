import QtQuick
import QtQuick.Templates as T
import "../theme"

// A clipped viewport for fixed-size content. The edge nearest the invoking
// button stays still during both transitions, including interrupted transitions.
Item {
    id: motion
    required property T.Popup popup
    property Item anchorItem: null
    property bool centered: false
    property real progress: 1
    readonly property Window host: anchorItem ? anchorItem.Window.window : null
    readonly property bool inScene: host !== null && popup.popupType === T.Popup.Item
    property real above: 0
    property real below: 0
    // mapToItem() does not track movement of the anchor's layout ancestors.
    // Measure after layout, not while the playback bar is being constructed.
    function place() {
        if (!inScene) return
        const top = anchorItem.mapToItem(host.contentItem, 0, 0).y
        above = Math.max(0, top - popup.margins - Ui.flyoutGap)
        below = Math.max(0, host.height - top - anchorItem.height - popup.margins - Ui.flyoutGap)
    }
    Connections {
        target: motion.popup
        function onAboutToShow() { motion.place() }
    }
    Connections {
        target: motion.host
        enabled: motion.inScene && motion.popup.visible
        function onWidthChanged() { Qt.callLater(motion.place) }
        function onHeightChanged() { Qt.callLater(motion.place) }
    }
    readonly property bool upward: anchorItem !== null &&
        (!inScene || above >= popup.implicitHeight || above >= below)
    readonly property real fullHeight: inScene && (above > 0 || below > 0)
        ? Math.min(popup.implicitHeight, Math.max(above, below)) : popup.implicitHeight
    readonly property real bodyHeight: Math.max(0, fullHeight - popup.topPadding - popup.bottomPadding)
    readonly property real bodyY: upward ? height - bodyHeight : 0
    readonly property real offsetX: anchorItem ? Math.round((anchorItem.width - popup.width) * (centered ? 0.5 : 1)) : 0
    readonly property real offsetY: !anchorItem ? 0 : upward ? -popup.height - Ui.flyoutGap : anchorItem.height + Ui.flyoutGap
    readonly property real extent: Math.round(fullHeight * (0.5 + 0.5 * progress))
    clip: true
    property Transition opening: Transition {
        NumberAnimation {
            target: motion; property: "progress"
            from: Ui.motionEnabled ? 0 : 1; to: 1
            duration: Ui.flyoutOpenDuration
            easing.type: Easing.OutCubic
        }
    }
    property Transition closing: Transition {
        NumberAnimation {
            target: motion; property: "progress"
            to: Ui.motionEnabled ? 0 : 1
            duration: Ui.flyoutCloseDuration
            easing.type: Easing.InCubic
        }
    }
}
