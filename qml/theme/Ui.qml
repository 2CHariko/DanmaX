pragma Singleton
import QtQuick

QtObject {
    id: ui
    readonly property SystemPalette colors: SystemPalette { colorGroup: SystemPalette.Active }
    readonly property bool dark: Application.styleHints.colorScheme === Qt.Dark
    readonly property bool highContrast: Application.styleHints.accessibility.contrastPreference === Qt.HighContrast
    readonly property real textScale: Math.max(1, Qt.application.font.pointSize / 9)
    property bool embeddedVideoActive: false
    property bool micaActive: false
    property bool systemAnimationsEnabled: true
    readonly property bool motionEnabled: systemAnimationsEnabled && !highContrast
    property bool transparencyEnabled: false
    property bool autoHideScrollBars: true
    readonly property int dragBlurMax: 40
    readonly property real dragBackgroundSaturation: -0.65
    readonly property int dragSnapshotMaxDimension: 1600
    function icon(name, darkOverride) { return "qrc:/fluent/" + name + ((darkOverride === undefined ? dark : darkOverride) ? "-dark" : "") + ".svg" }

    readonly property FluentPalette palette: FluentPalette {
        dark: ui.dark
        highContrast: ui.highContrast
        colors: ui.colors
        micaActive: ui.micaActive
    }

    readonly property LayoutMetrics layout: LayoutMetrics {
        textScale: ui.textScale
    }

    readonly property MotionSettings motion: MotionSettings {}

    readonly property PopupStyle popup: PopupStyle {
        textScale: ui.textScale
        dark: ui.dark
        motionEnabled: ui.motionEnabled
        highContrast: ui.highContrast
        colors: ui.colors
        textColor: ui.palette.textColor
    }

    readonly property ScrollStyle scroll: ScrollStyle {
        highContrast: ui.highContrast
        colors: ui.colors
        dark: ui.dark
    }

    property int activeCoverPlaceholders: 0
    property real coverPulse: 1
    // All visible covers share one animation, regardless of list length.
    property SequentialAnimation coverAnimation: SequentialAnimation {
        running: ui.activeCoverPlaceholders > 0 && ui.motionEnabled
        loops: Animation.Infinite
        NumberAnimation { target: ui; property: "coverPulse"; from: 1; to: ui.motion.skeletonPulseMin; duration: ui.motion.skeletonPulseDuration; easing.type: Easing.InOutSine }
        NumberAnimation { target: ui; property: "coverPulse"; from: ui.motion.skeletonPulseMin; to: 1; duration: ui.motion.skeletonPulseDuration; easing.type: Easing.InOutSine }
    }
}
