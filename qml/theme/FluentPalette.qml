import QtQuick

QtObject {
    required property bool dark
    required property bool highContrast
    required property SystemPalette colors
    required property bool micaActive

    readonly property color dragScrim: highContrast ? colors.window
        : Qt.rgba(colors.window.r, colors.window.g, colors.window.b, dark ? 0.75 : 0.80)
    readonly property color dragFallbackSurface: colors.window
    readonly property color skeletonFill: highContrast ? colors.windowText
        : (dark ? Qt.rgba(1, 1, 1, 0.10) : Qt.rgba(0, 0, 0, 0.08))
    readonly property color windowSurface: micaActive && !highContrast ? "transparent" : colors.window
    readonly property color contentAreaSurface: highContrast ? "transparent"
        : (micaActive ? (dark ? Qt.rgba(1, 1, 1, 0.035) : Qt.rgba(1, 1, 1, 0.75))
                      : (dark ? Qt.rgba(1, 1, 1, 0.04) : "#F3F3F3"))
    // Opaque surface for hosts without Mica, such as the hero banner and the overlay toolbar.
    readonly property color solidSurface: highContrast ? colors.window : (dark ? "#202020" : "#F3F3F3")
    readonly property color playbackSurface: highContrast ? colors.window : "#161616"
    readonly property color playbackText: highContrast ? colors.windowText : "#FFFFFF"
    readonly property color playbackSecondary: highContrast ? colors.text : "#BDBDBD"
    readonly property color playbackCaution: highContrast ? colors.windowText : "#EAA300"
    readonly property color playbackDisabled: highContrast ? colors.mid : "#808080"
    readonly property color playbackAccent: highContrast ? colors.highlight : "#60CDFF"
    readonly property color playbackBorder: highContrast ? colors.windowText : "#404040"
    readonly property color playbackHighlightText: highContrast ? colors.highlightedText : "#000000"
    readonly property color playbackPopup: highContrast ? colors.window : "#2C2C2C"
    readonly property color captionCloseHover: highContrast ? colors.highlight : "#C42B1C"
    readonly property color captionClosePressed: highContrast ? colors.highlight : "#B32014"
    readonly property color captionCloseText: highContrast ? colors.highlightedText : "#FFFFFF"
    readonly property color textColor: highContrast ? colors.windowText : (dark ? "#FFFFFF" : "#E4000000")
    readonly property color secondaryText: highContrast ? colors.windowText : (dark ? "#C5FFFFFF" : "#9E000000")
    // WinUI CardBackgroundFillColor and CardStrokeColorDefault.
    readonly property color cardBackground: highContrast ? colors.window : dark ? "#0DFFFFFF" : "#B3FFFFFF"
    readonly property color cardBackgroundHover: highContrast ? colors.highlight : dark ? "#12FFFFFF" : "#FFFFFF"
    readonly property color cardBackgroundPressed: highContrast ? colors.highlight : dark ? "#08FFFFFF" : "#80F6F6F6"
    readonly property color cardBorder: highContrast ? colors.windowText : dark ? "#19000000" : "#0F000000"
    readonly property color divider: highContrast ? colors.windowText : dark ? "#15FFFFFF" : "#0F000000"
    readonly property color subtleSecondary: highContrast ? colors.highlight : dark ? "#0FFFFFFF" : "#09000000"
    readonly property color subtleTertiary: highContrast ? colors.highlight : dark ? "#0AFFFFFF" : "#06000000"
    readonly property color cardBorderHover: highContrast ? colors.highlight : (dark ? Qt.rgba(1, 1, 1, 0.28) : Qt.rgba(0, 0, 0, 0.22))
    // Inset panels inside cards and dialogs, and small chips such as counters.
    readonly property color subtleFill: highContrast ? colors.window : (dark ? Qt.rgba(1, 1, 1, 0.04) : Qt.rgba(0, 0, 0, 0.03))
    readonly property color badgeFill: highContrast ? colors.window : (dark ? Qt.rgba(1, 1, 1, 0.06) : Qt.rgba(0, 0, 0, 0.05))
    function tint(base, alpha) { return Qt.rgba(base.r, base.g, base.b, alpha) }
    readonly property color accentColor: highContrast ? colors.highlight : (dark ? "#60CDFF" : "#005FB8")
    readonly property color linkHoverText: dark ? Qt.lighter(accentColor, 1.2) : Qt.darker(accentColor, 1.2)
    readonly property color accentBadgeText: highContrast ? colors.highlightedText : (dark ? "#000000" : "#FFFFFF")
    readonly property color successText: highContrast ? colors.windowText : (dark ? "#6CCB5F" : "#0F7B0F")
    readonly property color cautionText: highContrast ? colors.windowText : (dark ? "#FCE100" : "#9D5D00")
    readonly property color cautionFill: highContrast ? colors.window : dark ? "#433519" : "#FFF4CE"
    // WinUI SystemFillColorCritical.
    readonly property color errorText: highContrast ? colors.windowText : (dark ? "#FF99A4" : "#C42B1C")
    readonly property color playbackErrorFill: highContrast ? colors.window : "#442726"
    readonly property color errorFill: highContrast ? colors.window : dark ? playbackErrorFill : "#FDE7E9"
    readonly property color errorBorder: highContrast ? colors.windowText : tint(errorText, dark ? 0.35 : 0.25)
    readonly property color ratingText: highContrast ? colors.windowText : (dark ? "#FFD043" : "#BC4B09")
    readonly property color ratingFill: highContrast ? colors.window : tint(ratingText, dark ? 0.16 : 0.12)
    readonly property color ratingBorder: highContrast ? colors.windowText : tint(ratingText, dark ? 0.35 : 0.30)
    // Text and chips drawn over cover art always sit on a dark scrim, in either theme.
    readonly property color mediaText: highContrast ? colors.windowText : "#FFFFFF"
    readonly property color mediaSecondaryText: highContrast ? colors.windowText : Qt.rgba(1, 1, 1, 0.75)
    readonly property color mediaRatingText: highContrast ? colors.windowText : "#FFD043"
    readonly property color mediaBadgeSurface: highContrast ? colors.window : Qt.rgba(0, 0, 0, 0.65)
    readonly property color mediaBadgeBorder: highContrast ? colors.windowText : Qt.rgba(1, 1, 1, 0.15)
    readonly property color mediaScrimMid: Qt.rgba(0, 0, 0, 0.45)
    readonly property color mediaScrimEnd: Qt.rgba(0, 0, 0, 0.88)
    readonly property color disabledText: highContrast ? colors.mid : (dark ? "#5DFFFFFF" : "#5C000000")
    function commandColor(enabled, watching) {
        if (watching) return enabled ? playbackText : playbackDisabled
        return enabled ? colors.buttonText : disabledText
    }
}
