import QtQuick
import "../../theme"

// One signed destination per axis. Only discrete wheel input owns this animation.
QtObject {
    id: motion
    required property Flickable view
    required property bool vertical
    readonly property real position: !view ? 0 : vertical ? view.contentY : view.contentX
    readonly property real origin: !view ? 0 : vertical ? view.originY : view.originX
    readonly property real extent: !view ? 0 : vertical ? view.height : view.width
    readonly property real minimum: !view ? 0 : origin - (vertical ? view.topMargin : view.leftMargin)
    readonly property real maximum: !view ? 0 : Math.max(minimum, origin - extent +
        (vertical ? view.contentHeight + view.bottomMargin : view.contentWidth + view.rightMargin))
    readonly property bool available: view && view.visible && view.enabled && view.interactive
    readonly property bool running: glide.running
    readonly property bool animate: Ui.motionEnabled
    property real destination: 0
    property real sample: 0
    property bool writing: false

    // A drag, focus change, model reset or other external seek supersedes the wheel.
    onPositionChanged: if (!writing && running) cancel()
    onAvailableChanged: if (!available && running) cancel()
    onOriginChanged: if (running) cancel()
    onMaximumChanged: if (running) destination = bounded(destination)
    onAnimateChanged: if (!animate && running) glide.complete()
    property Connections interaction: Connections {
        target: motion.view
        function onMovementStarted() { motion.cancel() }
    }
    function bounded(value) { return Math.max(minimum, Math.min(maximum, value)) }
    function cancel() { glide.stop() }
    function write(value) {
        if (!view) return
        writing = true
        if (vertical) view.contentY = bounded(value)
        else view.contentX = bounded(value)
        writing = false
    }
    function scroll(pixels, angle) {
        if (!available) return false
        // Pixel deltas include device momentum. They take over immediately.
        const step = pixels || angle / 120 * Math.min(Ui.scroll.wheelScrollStep, extent)
        if (!step) return true
        const base = running && !pixels ? destination : position
        const next = bounded(base - step)
        if (running && !pixels && next === destination) return true
        cancel()
        if (view.flicking) view.cancelFlick()
        destination = next
        if (pixels || !animate || next === position) {
            write(next)
        } else {
            glide.from = position
            glide.to = next
            glide.start()
        }
        return true
    }

    onSampleChanged: write(sample)
    property NumberAnimation glide: NumberAnimation {
        target: motion
        property: "sample"
        duration: Ui.scroll.wheelDuration
        easing.type: Easing.OutCubic
        onFinished: motion.write(motion.destination)
    }
}
