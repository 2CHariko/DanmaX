import QtQuick
import QtQuick.Controls.FluentWinUI3
import "../../theme"

// Qt owns thumb geometry, drag capture and the attached Flickable binding.
ScrollBar {
    id: bar
    required property Item viewport
    property Flickable scrollTarget: viewport
    property var verticalWheelHandler: null
    // Fallback belongs to the complete container, including its padding.
    property Item wheelRegion: viewport.parent
    property real wheelTop: 0
    property real wheelBottom: wheelRegion ? wheelRegion.height : 0
    property var marginWheelVertical: null
    property var marginWheelHorizontal: null
    property real trailingEdge: orientation === Qt.Vertical ? parent.width : parent.height
    parent: viewport.parent
    x: orientation === Qt.Vertical ? trailingEdge - width - Ui.scroll.edgeInset : viewport.x
    y: orientation === Qt.Horizontal ? trailingEdge - height - Ui.scroll.edgeInset : viewport.y
    width: orientation === Qt.Horizontal ? viewport.width : implicitWidth
    height: orientation === Qt.Vertical ? viewport.height : implicitHeight
    policy: ScrollBar.AsNeeded
    property bool watchingTheme: false
    readonly property bool wheelMoving: motion.running
    readonly property bool overflowing: size < 1 && size > 0
    readonly property real endInset: chrome.arrows ? Ui.scroll.trackSize : 0
    implicitWidth: Ui.scroll.hitSize
    implicitHeight: Ui.scroll.hitSize
    padding: 0
    topPadding: vertical ? endInset : 0
    bottomPadding: topPadding
    leftPadding: horizontal ? endInset : 0
    rightPadding: leftPadding
    minimumSize: Math.min(1, Ui.scroll.thumbMinimum / Math.max(1, vertical ? availableHeight : availableWidth))
    hoverEnabled: true
    onPressedChanged: if (pressed) motion.cancel()
    onVisibleChanged: if (!visible) motion.cancel()

    WheelMotion {
        id: motion
        view: bar.scrollTarget
        vertical: bar.vertical
    }
    function scrollBy(pixels, angle) { return motion.scroll(pixels, angle) }

    background: Item {}
    contentItem: Item {
        z: 1
        objectName: "scrollThumbHitArea"
        Rectangle {
            objectName: "scrollThumb"
            readonly property real thickness: Ui.scroll.indicatorSize +
                (Ui.scroll.thumbSize - Ui.scroll.indicatorSize) * chrome.expansion
            readonly property real offset: (Ui.scroll.hitSize - Ui.scroll.thumbSize) / 2
                + (Ui.scroll.thumbSize - thickness)
            x: bar.vertical ? offset : 0
            y: bar.vertical ? 0 : offset
            width: bar.vertical ? thickness : parent.width
            height: bar.vertical ? parent.height : thickness
            radius: thickness / 2
            color: chrome.ink
            opacity: bar.overflowing ? chrome.presence : 0
            Behavior on opacity { enabled: Ui.motionEnabled; NumberAnimation { duration: Ui.scroll.fadeDuration } }
        }
    }
    ScrollBarChrome {
        id: chrome
        objectName: "scrollChrome"
        anchors.fill: parent
        visible: bar.overflowing
        bar: bar
        wheelMoving: motion.running
        watching: bar.watchingTheme
        onStepRequested: amount => motion.scroll(-amount, 0)
    }

    // A content handler sits below nested interactive children. The two
    // region handlers below only own uncovered margins and the bar.
    WheelHandler {
        parent: bar.scrollTarget ? bar.scrollTarget.contentItem : null
        target: null
        enabled: bar.vertical && bar.visible && bar.enabled && bar.overflowing
        acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
        orientation: Qt.Vertical
        blocking: true
        onWheel: event => { event.accepted = bar.handleWheel(event) }
    }

    function handleWheel(wheel) {
        const pixels = wheel.pixelDelta.x !== 0 || wheel.pixelDelta.y !== 0
        const dx = pixels ? wheel.pixelDelta.x : wheel.angleDelta.x
        const dy = pixels ? wheel.pixelDelta.y : wheel.angleDelta.y
        const shifted = (wheel.modifiers & Qt.ShiftModifier) !== 0
        if (orientation === Qt.Vertical)
            return !shifted && dy !== 0 && Math.abs(dy) >= Math.abs(dx)
                && scrollBy(pixels ? dy : 0, pixels ? 0 : dy)
        if (!shifted && dy !== 0 && Math.abs(dy) >= Math.abs(dx)) {
            if (typeof verticalWheelHandler !== "function") return false
            verticalWheelHandler(pixels ? dy : 0, pixels ? 0 : dy)
            return true
        }
        const delta = dx || (shifted ? dy : 0)
        return delta !== 0 && scrollBy(pixels ? delta : 0, pixels ? 0 : delta)
    }

    function handleMarginWheel(wheel, axis) {
        if (!wheelRegion || !viewport || !viewport.visible || wheel.y < wheelTop || wheel.y >= wheelBottom) return false
        const point = viewport.mapFromItem(wheelRegion, wheel.x, wheel.y)
        // Descendants retain native input handling; only uncovered padding falls back.
        if (point.x >= 0 && point.x < viewport.width && point.y >= 0 && point.y < viewport.height)
            return false
        const pixels = wheel.pixelDelta.x !== 0 || wheel.pixelDelta.y !== 0
        const dx = pixels ? wheel.pixelDelta.x : wheel.angleDelta.x
        const dy = pixels ? wheel.pixelDelta.y : wheel.angleDelta.y
        const dominant = Math.abs(dy) >= Math.abs(dx) ? Qt.Vertical : Qt.Horizontal
        return axis === dominant && handleWheel(wheel)
    }

    MouseArea {
        anchors.fill: parent
        acceptedButtons: Qt.NoButton
        onWheel: wheel => { wheel.accepted = bar.handleWheel(wheel) }
    }

    Component {
        id: marginWheelFactory
        WheelHandler {
            required property QtObject ownerBar
            objectName: orientation === Qt.Vertical ? "scrollMarginVertical" : "scrollMarginHorizontal"
            parent: ownerBar ? ownerBar.wheelRegion : null
            target: null
            enabled: ownerBar && ownerBar.visible && ownerBar.enabled
            acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
            blocking: true
            onWheel: event => { event.accepted = ownerBar ? ownerBar.handleMarginWheel(event, orientation) : false }
        }
    }
    Component.onCompleted: {
        marginWheelVertical = marginWheelFactory.createObject(bar, {ownerBar: bar, orientation: Qt.Vertical})
        marginWheelHorizontal = marginWheelFactory.createObject(bar, {ownerBar: bar, orientation: Qt.Horizontal})
    }
    Component.onDestruction: {
        // Their event parent can outlive this scrollbar (e.g. a replaced popup list).
        if (marginWheelVertical) marginWheelVertical.destroy()
        if (marginWheelHorizontal) marginWheelHorizontal.destroy()
    }
}
