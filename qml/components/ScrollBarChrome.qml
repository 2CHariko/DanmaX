import QtQuick
import QtQuick.Controls.FluentWinUI3
import QtQuick.Templates as T
import "../theme"
import "../i18n"

// The visual track and repeat buttons share a fixed hit area with the Qt thumb.
Item {
    id: chrome
    required property T.ScrollBar bar
    required property bool wheelMoving
    required property bool watching
    signal stepRequested(real amount)
    readonly property bool vertical: bar.vertical
    readonly property bool over: bar.hovered || backward.hovered || forward.hovered
    readonly property bool held: bar.pressed || backward.down || forward.down || before.down || after.down
    readonly property bool persistent: !Ui.autoHideScrollBars || bar.policy === T.ScrollBar.AlwaysOn
    readonly property bool busy: over || held || bar.active || wheelMoving
    readonly property bool expanded: persistent || held || hovering
    readonly property bool arrows: (vertical ? height : width) >= 2 * Ui.scrollTrackSize + Ui.scrollThumbMinimum
    readonly property color ink: Ui.highContrast && held ? Ui.colors.highlight
        : watching && !Ui.highContrast ? Ui.playbackSecondary : Ui.scrollThumb
    property bool hovering: false
    property real expansion: expanded ? 1 : 0
    Behavior on expansion {
        enabled: Ui.motionEnabled
        NumberAnimation { duration: Ui.scrollMorphDuration; easing.type: Easing.BezierSpline; easing.bezierCurve: Ui.scrollMorphCurve }
    }
    readonly property real presence: persistent || busy || hovering || linger.running ? 1 : 0
    Timer { id: linger; interval: Ui.scrollHideDelay }
    Timer {
        id: hoverDelay
        interval: chrome.over ? Ui.scrollExpandDelay : Ui.scrollContractDelay
        onTriggered: chrome.hovering = chrome.over
    }
    onBusyChanged: {
        if (busy) linger.stop()
        else if (visible) linger.restart()
    }
    onOverChanged: {
        hoverDelay.stop()
        if (!Ui.motionEnabled || held) hovering = over
        else if (over !== hovering) hoverDelay.start()
    }
    onHeldChanged: if (held && over) { hoverDelay.stop(); hovering = true }
    onVisibleChanged: if (!visible) {
        hoverDelay.stop()
        linger.stop()
        hovering = false
    }

    Rectangle {
        anchors.centerIn: parent
        width: chrome.vertical ? Ui.scrollTrackSize : parent.width
        height: chrome.vertical ? parent.height : Ui.scrollTrackSize
        radius: Ui.scrollTrackSize / 2
        color: chrome.watching ? Ui.playbackPopup : Ui.scrollTrack
        border.width: Ui.highContrast ? 1 : 0
        border.color: Ui.colors.windowText
        opacity: chrome.expanded ? 1 : 0
        Behavior on opacity { enabled: Ui.motionEnabled; NumberAnimation { duration: Ui.scrollFadeDuration } }
    }

    component Arrow: ToolButton {
        id: arrow
        required property bool increment
        readonly property int direction: increment ? 1 : -1
        width: chrome.vertical ? parent.width : Ui.scrollTrackSize
        height: chrome.vertical ? Ui.scrollTrackSize : parent.height
        x: !chrome.vertical && increment ? parent.width - width : 0
        y: chrome.vertical && increment ? parent.height - height : 0
        visible: chrome.arrows && opacity > 0
        opacity: chrome.expanded ? 1 : 0
        Behavior on opacity { enabled: Ui.motionEnabled; NumberAnimation { duration: Ui.scrollFadeDuration } }
        focusPolicy: Qt.NoFocus
        hoverEnabled: true
        autoRepeat: true
        autoRepeatInterval: Ui.scrollRepeatInterval
        // Offset the glyph inward without rotating or shrinking the hit area.
        topPadding: chrome.vertical ? -direction * Ui.scrollArrowInset : 0
        bottomPadding: -topPadding
        leftPadding: chrome.vertical ? 0 : -direction * Ui.scrollArrowInset
        rightPadding: -leftPadding
        background: Item {}
        display: AbstractButton.IconOnly
        icon.source: Ui.icon("caret-down", chrome.watching || Ui.dark)
        icon.width: Ui.scrollTrackSize
        icon.height: Ui.scrollTrackSize
        icon.color: hovered || down ? Ui.scrollArrowHover : chrome.ink
        Binding {
            target: arrow.contentItem
            property: "rotation"
            value: chrome.vertical ? (arrow.increment ? 0 : 180) : (arrow.increment ? -90 : 90)
        }
        Binding { target: arrow.contentItem; property: "scale"; value: arrow.down ? Ui.scrollArrowPressedScale : 1 }
        Accessible.name: chrome.vertical ? (increment ? I18n.common.scrollDown : I18n.common.scrollUp)
                                         : (increment ? I18n.common.scrollRight : I18n.common.scrollLeft)
        onPressed: chrome.stepRequested(direction * Ui.scrollLine)
    }
    Arrow { id: backward; objectName: "scrollDecrease"; increment: false }
    Arrow { id: forward; objectName: "scrollIncrease"; increment: true }

    // Preserve the native thumb's grab offset. Only page the exposed track.
    component TrackButton: T.AbstractButton {
        required property bool increment
        readonly property Item thumb: chrome.bar.contentItem
        readonly property real leading: chrome.arrows ? Ui.scrollTrackSize : 0
        readonly property real start: !increment || !thumb ? leading
            : chrome.vertical ? thumb.y + thumb.height : thumb.x + thumb.width
        readonly property real end: increment || !thumb ? (chrome.vertical ? chrome.height : chrome.width) - leading
            : chrome.vertical ? thumb.y : thumb.x
        x: chrome.vertical ? 0 : start
        y: chrome.vertical ? start : 0
        width: chrome.vertical ? chrome.width : Math.max(0, end - start)
        height: chrome.vertical ? Math.max(0, end - start) : chrome.height
        focusPolicy: Qt.NoFocus
        autoRepeat: true
        autoRepeatInterval: Ui.scrollRepeatInterval
        Accessible.ignored: true
        onPressed: chrome.stepRequested((increment ? 1 : -1) * (chrome.vertical ? chrome.height : chrome.width))
    }
    TrackButton { id: before; increment: false }
    TrackButton { id: after; increment: true }
}
