import QtQuick
import "../theme"

// Stretch only within a group. Change groups while the pill has zero height.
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
    property real reveal: 1
    readonly property bool moving: movement.running || collapse.running || expand.running
    readonly property real destination: row ? row.parent.y + row.y + row.height / 2 : 0
    readonly property real extent: row?.down ? 10 : Ui.layout.navigationIndicatorHeight
    // Publish both edges together so a row change never mixes old and new coordinates.
    readonly property point edges: Qt.point(
        interpolate(startTop, destination < startTop ? leading : trailing),
        interpolate(startBottom, destination > startBottom ? leading : trailing))
    readonly property real center: (edges.x + edges.y) / 2
    readonly property real span: Math.min(edges.y - edges.x, Ui.layout.navigationIndicatorMaxHeight - extent)
    width: Ui.layout.navigationIndicatorWidth
    radius: width / 2
    height: row ? (extent + span) * reveal : 0
    y: center - height / 2
    z: 1
    Accessible.ignored: true

    function interpolate(start, progress) {
        return progress === 1 ? destination : start + (destination - start) * progress
    }
    function alignToTarget() {
        leading = 1
        trailing = 1
        row = targetItem
    }
    function settle() {
        movement.stop()
        collapse.stop()
        expand.stop()
        alignToTarget()
        reveal = 1
    }
    onMotionEnabledChanged: if (!motionEnabled) settle()
    onVisibleChanged: if (!visible) settle()
    onTargetItemChanged: {
        if (!row || !targetItem || !motionEnabled || !visible) {
            settle()
            return
        }
        movement.stop()
        if (row.footer !== targetItem.footer) {
            // Further clicks in the destination group only change the landing row.
            expand.stop()
            if (!collapse.running) collapse.start()
            return
        }
        collapse.stop()
        if (reveal < 1 && !expand.running) expand.start()

        // Retarget from the capped edges, not the unbounded stretch endpoints.
        const top = center - span / 2
        const bottom = center + span / 2
        startTop = top
        startBottom = bottom
        leading = 0
        trailing = 0
        row = targetItem
        if (top === destination && bottom === destination) alignToTarget()
        else movement.start()
    }
    NumberAnimation {
        id: collapse
        target: pill
        property: "reveal"
        to: 0
        duration: Ui.motion.indicatorCollapseDuration
        easing.type: Easing.BezierSpline
        easing.bezierCurve: Ui.motion.pageExitCurve
        onFinished: {
            pill.alignToTarget()
            expand.start()
        }
    }
    NumberAnimation {
        id: expand
        target: pill
        property: "reveal"
        to: 1
        duration: Ui.motion.indicatorExpandDuration
        easing.type: Easing.BezierSpline
        easing.bezierCurve: Ui.motion.pageEnterCurve
    }
    SequentialAnimation {
        id: movement
        NumberAnimation {
            target: pill
            property: "leading"
            to: 1
            duration: Ui.motion.indicatorExtendDuration
            easing.type: Easing.BezierSpline
            easing.bezierCurve: Ui.motion.indicatorExtendCurve
        }
        NumberAnimation {
            target: pill
            property: "trailing"
            to: 1
            duration: Ui.motion.indicatorRetractDuration
            easing.type: Easing.BezierSpline
            easing.bezierCurve: Ui.motion.pageEnterCurve
        }
    }
}
