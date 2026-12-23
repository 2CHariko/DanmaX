pragma Singleton
import QtQuick
QtObject {
    id: ui
    property int activeCoverPlaceholders: 0
    property real coverPulse: 1
    // All visible covers share one animation, regardless of list length.
    property SequentialAnimation coverAnimation: SequentialAnimation {
        running: ui.activeCoverPlaceholders > 0 && ui.motionEnabled
        loops: Animation.Infinite
        NumberAnimation { target: ui; property: "coverPulse"; from: 1; to: ui.skeletonPulseMin; duration: ui.skeletonPulseDuration; easing.type: Easing.InOutSine }
        NumberAnimation { target: ui; property: "coverPulse"; from: ui.skeletonPulseMin; to: 1; duration: ui.skeletonPulseDuration; easing.type: Easing.InOutSine }
    }
    readonly property int skeletonPulseDuration: 800
    readonly property real skeletonPulseMin: 0.55
    readonly property int hoverColorDuration: 100
    readonly property int toolbarSlideDuration: 180
    readonly property int toolbarFadeDuration: 160
    readonly property SystemPalette colors: SystemPalette { colorGroup: SystemPalette.Active }
    property bool embeddedVideoActive: false
    property bool micaActive: false
    property bool systemAnimationsEnabled: true
    readonly property bool motionEnabled: systemAnimationsEnabled && !highContrast
    readonly property int contentTransitionDuration: 180
    // WinUI EntranceNavigationTransitionInfo and same-level NavigationView selection.
    readonly property int pageExitDuration: 150
    readonly property int pageEnterDuration: 300
    readonly property int pageEnterOffset: 140
    readonly property var pageExitCurve: [0.7, 0, 1, 0.5, 1, 1]
    readonly property var pageEnterCurve: [0.1, 0.9, 0.2, 1, 1, 1]
    readonly property int indicatorExtendDuration: 200
    readonly property int indicatorRetractDuration: 400
    readonly property var indicatorExtendCurve: [0.9, 0.1, 1, 0.2, 1, 1]
    readonly property int indicatorCollapseDuration: 100
    readonly property int indicatorExpandDuration: 180
    readonly property int navigationIndicatorMaxHeight: 60
    readonly property int navigationIndicatorHeight: 16
    readonly property int navigationIndicatorWidth: 3
    readonly property int dragFeedbackDuration: 120
    readonly property int dragBlurMax: 40
    readonly property real dragBackgroundSaturation: -0.65
    readonly property int dragSnapshotMaxDimension: 1600
    readonly property int dragPromptMaxWidth: 640
    readonly property color dragScrim: highContrast ? colors.window
        : Qt.rgba(colors.window.r, colors.window.g, colors.window.b, dark ? 0.75 : 0.80)
    readonly property color dragFallbackSurface: colors.window
    readonly property int skeletonDelay: 150
    readonly property color skeletonFill: highContrast ? colors.windowText
        : (dark ? Qt.rgba(1, 1, 1, 0.10) : Qt.rgba(0, 0, 0, 0.08))
    readonly property color windowSurface: micaActive && !highContrast ? "transparent" : colors.window
    readonly property color contentAreaSurface: highContrast ? "transparent"
        : (micaActive ? (dark ? Qt.rgba(1, 1, 1, 0.035) : Qt.rgba(1, 1, 1, 0.75))
                      : (dark ? Qt.rgba(1, 1, 1, 0.04) : "#F3F3F3"))
    // Opaque surface for hosts without Mica, such as the hero banner and the overlay toolbar.
    readonly property color solidSurface: highContrast ? colors.window : (dark ? "#202020" : "#F3F3F3")
    readonly property bool dark: Application.styleHints.colorScheme === Qt.Dark
    readonly property int sectionGap: 24
    function icon(name, darkOverride) { return "qrc:/fluent/" + name + ((darkOverride === undefined ? dark : darkOverride) ? "-dark" : "") + ".svg" }
    readonly property color playbackSurface: highContrast ? colors.window : "#161616"
    readonly property color playbackText: highContrast ? colors.windowText : "#FFFFFF"
    readonly property color playbackSecondary: highContrast ? colors.text : "#BDBDBD"
    readonly property color playbackCaution: highContrast ? colors.windowText : "#EAA300"
    readonly property color playbackDisabled: highContrast ? colors.mid : "#808080"
    readonly property color playbackAccent: highContrast ? colors.highlight : "#60CDFF"
    readonly property color playbackBorder: highContrast ? colors.windowText : "#404040"
    readonly property color playbackHighlightText: highContrast ? colors.highlightedText : "#000000"
    readonly property color playbackPopup: highContrast ? colors.window : "#2C2C2C"
    readonly property int navigationIconSize: Math.round(20 * textScale)
    readonly property int navigationIconGap: 12
    readonly property int navigationExpandedWidth: 200
    readonly property int navigationCompactWidth: Math.max(48, Math.ceil((navigationIconSize + 24) / 4) * 4)
    readonly property int navigationItemHeight: Math.max(40, Math.ceil((28 * textScale + 12) / 4) * 4)
    readonly property color captionCloseHover: highContrast ? colors.highlight : "#C42B1C"
    readonly property color captionClosePressed: highContrast ? colors.highlight : "#B32014"
    readonly property color captionCloseText: highContrast ? colors.highlightedText : "#FFFFFF"
    readonly property color textColor: highContrast ? colors.windowText : (dark ? "#FFFFFF" : "#1A1A1A")
    readonly property bool highContrast: Application.styleHints.accessibility.contrastPreference === Qt.HighContrast
    readonly property color secondaryText: highContrast ? colors.windowText : (dark ? "#9D9D9D" : "#5D5D5D")
    readonly property int pagePadding: 32
    readonly property int titleBarVerticalPadding: 8
    readonly property int pageHeaderGap: 8
    readonly property int bodySize: Math.round(14 * textScale)
    readonly property real textScale: Math.max(1, Qt.application.font.pointSize / 9)
    readonly property int titleSize: Math.round(28 * textScale)
    readonly property int subtitleSize: Math.round(20 * textScale)
    readonly property int comboPopupHeight: Math.round(360 * textScale)
    readonly property int popupOpenDuration: motionEnabled ? 250 : 0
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
    function popupSource(anchor) {
        for (let item = anchor; item; item = item.parent)
            if (item.popupBackdropRoot === true) return item
        return null
    }
    property bool transparencyEnabled: false
    readonly property color popupSurface: highContrast ? colors.window : (dark ? "#2C2C2C" : "#F9F9F9")
    readonly property color popupTint: dark ? "#2C2C2C" : "#FCFCFC"
    readonly property real popupDarkLuminosityOpacity: 0.96
    readonly property real popupDarkTintOpacity: 0.15
    readonly property real popupLightLuminosityOpacity: 0.85
    readonly property real popupLightTintOpacity: 0
    readonly property int popupBlurMax: 40
    readonly property real popupBlurMultiplier: 1
    readonly property int popupInset: 4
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
    readonly property color dialogSurface: highContrast ? colors.window : (dark ? "#2B2B2B" : "#FFFFFF")
    readonly property color dialogScrim: highContrast ? "transparent" : "#4D000000"
    readonly property color popupFocus: highContrast ? colors.windowText : textColor
    readonly property color watchingHover: "#0FFFFFFF"
    readonly property color watchingPressed: "#0BFFFFFF"
    readonly property color popupBorder: highContrast ? colors.windowText
        : dark ? Qt.rgba(1, 1, 1, 0.12) : Qt.rgba(0, 0, 0, 0.10)
    readonly property color flyoutStrokeDark: "#33000000"
    readonly property color flyoutStroke: dark ? flyoutStrokeDark : "#0F000000"
    readonly property color popupItemHover: highContrast ? colors.highlight : (dark ? "#0FFFFFFF" : "#09000000")
    readonly property color popupItemPressed: highContrast ? colors.highlight : (dark ? "#0BFFFFFF" : "#06000000")
    readonly property color comboTertiaryFill: highContrast ? colors.highlight : (dark ? "#0AFFFFFF" : "#06000000")
    readonly property color popupShadowColor: Qt.rgba(0, 0, 0, dark ? 0.36 : 0.15)
    readonly property color popupAmbientColor: Qt.rgba(0, 0, 0, dark ? 0.28 : 0.12)
    readonly property int popupShadowBlur: 8
    readonly property int popupShadowOffset: 4
    readonly property int popupEdgeMargin: 20
    readonly property int scrollGap: 8
    property bool autoHideScrollBars: true
    readonly property int scrollHitSize: 16
    readonly property int scrollTrackSize: 12
    readonly property int scrollThumbSize: 6
    readonly property int scrollIndicatorSize: 2
    readonly property int scrollThumbMinimum: 30
    readonly property int scrollArrowInset: 2
    readonly property real scrollArrowPressedScale: 0.875
    readonly property int scrollExpandDelay: 400
    readonly property int scrollContractDelay: 500
    readonly property int scrollHideDelay: 2000
    readonly property int scrollMorphDuration: 167
    readonly property var scrollMorphCurve: [0, 0, 0, 1, 1, 1]
    readonly property int scrollFadeDuration: 83
    readonly property int scrollRepeatInterval: 50
    readonly property color scrollThumb: highContrast ? colors.windowText
        : dark ? "#8BFFFFFF" : "#72000000"
    readonly property color scrollArrowHover: highContrast ? colors.highlight
        : dark ? "#C8FFFFFF" : "#9E000000"
    readonly property color scrollTrack: highContrast ? colors.window
        : dark ? "#F52C2C2C" : "#F5F9F9F9"
    readonly property int scrollLine: 24
    readonly property int wheelScrollStep: Application.styleHints.wheelScrollLines * scrollLine
    readonly property int wheelDuration: 210
    readonly property int scrollEdgeInset: 4
    function scrollInset(thickness, minimum = 0) {
        return Math.ceil(Math.max(minimum, thickness + scrollGap + scrollEdgeInset) / 4) * 4
    }
    function pageMargin(windowWidth) {
        return windowWidth < expandedNavigationWidth ? pageMarginNarrow : pageMarginWide
    }
    readonly property int expandedNavigationWidth: 1008
    // The playback bar measures its own width, and its buttons grow with the text scale.
    readonly property real playbackBarCompactWidth: 1008 * textScale
    readonly property int settingsWidth: 1040
    readonly property color cardBackground: highContrast ? colors.window
        : (dark ? Qt.rgba(1, 1, 1, 0.05) : (micaActive ? Qt.rgba(1, 1, 1, 0.70) : "#FFFFFF"))
    readonly property color cardBackgroundHover: highContrast ? colors.highlight : (dark ? Qt.rgba(1, 1, 1, 0.08) : Qt.rgba(0.95, 0.95, 0.95, 0.90))
    readonly property color cardBackgroundPressed: highContrast ? colors.highlight : (dark ? Qt.rgba(1, 1, 1, 0.03) : Qt.rgba(0.90, 0.90, 0.90, 0.95))
    readonly property color cardBorder: highContrast ? colors.windowText : (dark ? Qt.rgba(1, 1, 1, 0.08) : Qt.rgba(0, 0, 0, 0.08))
    readonly property color cardBorderHover: highContrast ? colors.highlight : (dark ? Qt.rgba(1, 1, 1, 0.28) : Qt.rgba(0, 0, 0, 0.22))
    // Inset panels inside cards and dialogs, and small chips such as counters.
    readonly property color subtleFill: highContrast ? colors.window : (dark ? Qt.rgba(1, 1, 1, 0.04) : Qt.rgba(0, 0, 0, 0.03))
    readonly property color badgeFill: highContrast ? colors.window : (dark ? Qt.rgba(1, 1, 1, 0.06) : Qt.rgba(0, 0, 0, 0.05))
    function tint(base, alpha) { return Qt.rgba(base.r, base.g, base.b, alpha) }
    readonly property color accentColor: highContrast ? colors.highlight : (dark ? "#60CDFF" : "#005FB8")
    readonly property color linkHoverText: dark ? Qt.lighter(accentColor, 1.2) : Qt.darker(accentColor, 1.2)
    readonly property color accentBadgeText: highContrast ? colors.highlightedText : (dark ? "#000000" : "#FFFFFF")
    readonly property color successText: highContrast ? colors.windowText : (dark ? "#6CCB5F" : "#107C10")
    readonly property color cautionText: highContrast ? colors.windowText : (dark ? "#EAA300" : "#BC4B09")
    readonly property color cautionFill: highContrast ? colors.window : tint(cautionText, dark ? 0.10 : 0.06)
    readonly property color cautionBorder: highContrast ? colors.windowText : tint(cautionText, dark ? 0.45 : 0.35)
    // WinUI SystemFillColorCritical.
    readonly property color errorText: highContrast ? colors.windowText : (dark ? "#FF99A4" : "#C42B1C")
    readonly property color errorFill: highContrast ? colors.window : tint(errorText, dark ? 0.12 : 0.08)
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
    readonly property color disabledText: highContrast ? colors.mid : (dark ? "#929292" : "#898989")
    function commandColor(enabled, watching) {
        if (watching) return enabled ? playbackText : playbackDisabled
        return enabled ? colors.buttonText : disabledText
    }
    readonly property int sectionHeaderSize: Math.round(15 * textScale)
    readonly property int captionSize: Math.round(12 * textScale)
    readonly property int cardGap: 4
    readonly property int cardRadius: 6
    readonly property int controlRadius: 4
    readonly property int overlayRadius: 8
    readonly property int cardMinHeight: Math.round(70 * textScale)
    readonly property int cardPaddingX: 16
    readonly property int cardPaddingY: 16
    readonly property int pageMarginWide: 32
    readonly property int pageMarginNarrow: 16
}
