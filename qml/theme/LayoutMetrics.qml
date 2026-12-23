import QtQuick

QtObject {
    required property real textScale

    readonly property int navigationIndicatorMaxHeight: 60
    readonly property int navigationIndicatorHeight: 16
    readonly property int navigationIndicatorWidth: 3
    readonly property int dragPromptMaxWidth: 640
    readonly property int sectionGap: 24
    readonly property int iconCompact: 16
    readonly property int iconStandard: 20
    readonly property int iconPlayback: 32
    readonly property int iconPlaceholder: 48
    readonly property int iconCover: 64
    readonly property int navigationIconSize: Math.round(iconStandard * textScale)
    readonly property int navigationIconGap: 12
    readonly property int navigationExpandedWidth: 200
    readonly property int navigationCompactWidth: Math.max(48, Math.ceil((navigationIconSize + 24) / 4) * 4)
    readonly property int navigationItemHeight: Math.max(40, Math.ceil((28 * textScale + 12) / 4) * 4)
    readonly property int pagePadding: 32
    readonly property int titleBarVerticalPadding: 8
    readonly property int pageHeaderGap: 8
    readonly property int bodySize: Math.round(14 * textScale)
    readonly property int titleSize: Math.round(28 * textScale)
    readonly property int subtitleSize: Math.round(20 * textScale)
    function pageMargin(windowWidth) {
        return windowWidth < expandedNavigationWidth ? pageMarginNarrow : pageMarginWide
    }
    readonly property int expandedNavigationWidth: 1008
    // The playback bar measures its own width, and its buttons grow with the text scale.
    readonly property real playbackBarCompactWidth: 1008 * textScale
    readonly property int settingsWidth: 1040
    readonly property int sectionHeaderSize: Math.round(15 * textScale)
    readonly property int captionSize: Math.round(12 * textScale)
    readonly property int cardGap: 4
    readonly property int infoBarMinHeight: 48
    readonly property int cardRadius: 6
    readonly property int controlRadius: 4
    readonly property int overlayRadius: 8
    readonly property int cardMinHeight: Math.round(70 * textScale)
    readonly property int cardPaddingX: 16
    readonly property int cardPaddingY: 16
    readonly property int pageMarginWide: 32
    readonly property int pageMarginNarrow: 16
}
