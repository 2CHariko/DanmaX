import QtQuick
import "../theme"

// Same-level WinUI NavigationView motion. Extend the leading edge first,
// then pull the trailing edge to the new row. Both use actual layout positions.
Rectangle {
    id: pill
    objectName: "navigationIndicator"
    required property bool motionEnabled
    required property Item targetItem
    property Item row: null
    property real startTop: 0
    property real startBottom: 0
    property real leading: 1
    property real trailing: 1
    readonly property bool moving: movement.running
    readonly property real destination: row ? row.parent.y + row.y + row.height / 2 : 0
    readonly property real extent: row?.down ? 10 : Ui.navigationIndicatorHeight
    readonly property real topEdge: interpolate(startTop, destination < startTop ? leading : trailing)
    readonly property real bottomEdge: interpolate(startBottom, destination > startBottom ? leading : trailing)
    width: Ui.navigationIndicatorWidth
    radius: width / 2
    height: row ? extent + bottomEdge - topEdge : 0
    y: topEdge - extent / 2
    z: 1
    Accessible.ignored: true

    function interpolate(start, progress) {
        return start + (destination - start) * progress
    }
    function settle() {
        movement.stop()
        leading = 1
        trailing = 1
    }
    onMotionEnabledChanged: if (!motionEnabled) settle()
    onVisibleChanged: if (!visible) settle()
    onTargetItemChanged: {
        // Interruptions start at the two edges currently on screen.
        const top = topEdge
        const bottom = bottomEdge
        const animate = row && targetItem && motionEnabled && visible
        settle()
        row = targetItem
        if (!animate || (top === destination && bottom === destination)) return
        startTop = top
        startBottom = bottom
        leading = 0
        trailing = 0
        movement.start()
    }
    SequentialAnimation {
        id: movement
        NumberAnimation {
            target: pill
            property: "leading"
            to: 1
            duration: Ui.indicatorExtendDuration
            easing.type: Easing.BezierSpline
            easing.bezierCurve: Ui.indicatorExtendCurve
        }
        NumberAnimation {
            target: pill
            property: "trailing"
            to: 1
            duration: Ui.indicatorRetractDuration
            easing.type: Easing.BezierSpline
            easing.bezierCurve: Ui.pageEnterCurve
        }
    }
}
