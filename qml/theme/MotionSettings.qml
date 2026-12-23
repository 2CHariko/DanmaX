import QtQuick

QtObject {

    readonly property int skeletonPulseDuration: 800
    readonly property real skeletonPulseMin: 0.55
    readonly property int hoverColorDuration: 100
    readonly property int toolbarSlideDuration: 180
    readonly property int toolbarFadeDuration: 160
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
    readonly property int dragFeedbackDuration: 120
    readonly property int skeletonDelay: 150
}
