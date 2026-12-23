import QtQuick

QtObject {
    required property real textScale
    required property bool dark
    required property bool motionEnabled
    required property bool highContrast
    required property SystemPalette colors
    required property color textColor

    readonly property int comboPopupHeight: Math.round(360 * textScale)
    readonly property int openDuration: motionEnabled ? 250 : 0
    readonly property int flyoutOpenDuration: motionEnabled ? 200 : 0
    readonly property int flyoutCloseDuration: motionEnabled ? 120 : 0
    readonly property int flyoutGap: 4
    readonly property int flyoutPadding: 16
    readonly property int flyoutTopPadding: 15
    readonly property int flyoutBottomPadding: 17
    readonly property int flyoutMinWidth: Math.ceil(136 * textScale)
    readonly property int flyoutMaxWidth: Math.ceil(360 * textScale)
    readonly property int flyoutEdgeMargin: 12
    readonly property int menuPresenterPadding: 2
    readonly property int menuItemMarginX: 4
    readonly property int menuItemMarginY: 2
    readonly property int menuItemInset: 11
    readonly property int menuItemTop: 4
    readonly property int menuItemBottom: 5
    readonly property int menuCheckColumn: 28
    readonly property int menuSeparatorPadding: 1
    readonly property color watchingDivider: "#15FFFFFF"
    readonly property color menuDivider: highContrast ? colors.windowText : dark ? watchingDivider : "#0F000000"
    readonly property real menuChromaLimit: 16 / 255
    readonly property real flyoutChromaLimit: 28 / 255
    readonly property int comboCloseDuration: motionEnabled ? 167 : 0
    readonly property int comboIndicatorDuration: 167
    // Both phases follow the same duration so toggling motion never yields a negative delay.
    readonly property int comboFadeDelay: Math.ceil(comboCloseDuration / 2)
    readonly property int comboFadeDuration: Math.floor(comboCloseDuration / 2)
    readonly property var comboCurve: [0, 0, 0, 1, 1, 1]
    // Only explicitly marked content subtrees are safe to sample. Never capture an Overlay.
    function source(anchor) {
        for (let item = anchor; item; item = item.parent)
            if (item.popupBackdropRoot === true) return item
        return null
    }
    readonly property color surface: highContrast ? colors.window : (dark ? "#2C2C2C" : "#F9F9F9")
    readonly property color tint: dark ? "#2C2C2C" : "#FCFCFC"
    readonly property real darkLuminosityOpacity: 0.96
    readonly property real darkTintOpacity: 0.15
    readonly property real lightLuminosityOpacity: 0.85
    readonly property real lightTintOpacity: 0
    readonly property int blurMax: 40
    readonly property real blurMultiplier: 1
    readonly property int inset: 4
    readonly property int comboListPadding: 5
    readonly property int comboRowMinimum: 37
    readonly property int comboOptionInset: 2
    readonly property int comboOptionRadius: 3
    readonly property int comboTextInset: comboOptionInset + 11
    readonly property int comboTextTop: comboOptionInset + 5
    readonly property int comboTextBottom: comboOptionInset + 7
    readonly property int dialogPadding: 24
    readonly property int dialogTitleGap: 12
    readonly property int dialogTitleSize: Math.round(20 * textScale)
    readonly property color dialogBase: highContrast ? colors.window : dark ? "#202020" : "#F3F3F3"
    // WinUI ContentDialogTopOverlay is LayerFillColorAlt over the solid base.
    readonly property color dialogSurface: highContrast ? dialogBase : Qt.tint(dialogBase, dark ? "#0DFFFFFF" : "#FFFFFF")
    readonly property color dialogScrim: highContrast ? "transparent" : "#4D000000"
    readonly property color focus: highContrast ? colors.windowText : textColor
    readonly property color watchingHover: "#0FFFFFFF"
    readonly property color watchingPressed: "#0AFFFFFF"
    readonly property color border: highContrast ? colors.windowText : "#66757575"
    readonly property int tipHorizontalPadding: 9
    readonly property int tipTopPadding: 6
    readonly property int tipBottomPadding: 8
    readonly property color flyoutStrokeDark: "#33000000"
    readonly property color flyoutStroke: dark ? flyoutStrokeDark : "#0F000000"
    readonly property color shadowColor: Qt.rgba(0, 0, 0, dark ? 0.36 : 0.15)
    readonly property color ambientColor: Qt.rgba(0, 0, 0, dark ? 0.28 : 0.12)
    readonly property int shadowBlur: 8
    readonly property int shadowOffset: 4
    readonly property int edgeMargin: 20
}
