import QtQuick

QtObject {
    required property bool highContrast
    required property SystemPalette colors
    required property bool dark

    readonly property int gap: 8
    readonly property int hitSize: 16
    readonly property int trackSize: 12
    readonly property int thumbSize: 6
    readonly property int indicatorSize: 2
    readonly property int thumbMinimum: 30
    readonly property int arrowInset: 2
    readonly property real arrowPressedScale: 0.875
    readonly property int expandDelay: 400
    readonly property int contractDelay: 500
    readonly property int hideDelay: 2000
    readonly property int morphDuration: 167
    readonly property var morphCurve: [0, 0, 0, 1, 1, 1]
    readonly property int fadeDuration: 83
    readonly property int repeatInterval: 50
    readonly property color thumb: highContrast ? colors.windowText
        : dark ? "#8BFFFFFF" : "#72000000"
    readonly property color arrowHover: highContrast ? colors.highlight
        : dark ? "#C8FFFFFF" : "#9E000000"
    readonly property color track: highContrast ? colors.window
        : dark ? "#F52C2C2C" : "#F5F9F9F9"
    readonly property int line: 24
    readonly property int wheelScrollStep: Application.styleHints.wheelScrollLines * line
    readonly property int wheelDuration: 210
    readonly property int edgeInset: 4
    function inset(thickness, minimum = 0) {
        return Math.ceil(Math.max(minimum, thickness + gap + edgeInset) / 4) * 4
    }
}
