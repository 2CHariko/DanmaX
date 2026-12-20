import QtQuick
import QtQuick.Layouts
import "../theme"

StackLayout {
    id: stack
    objectName: "pageStack"
    required property bool motionEnabled
    property bool ready: false
    property int selectedPage: 0
    readonly property bool exiting: fade.running
    readonly property bool transitionRunning: fade.running || enter.running
    readonly property real transitionOffsetY: offset.y
    transform: Translate { id: offset }
    required property QtObject backend
    required property Item searchField
    property QtObject backdrop: null
    property int lastBrowsePage: 0
    signal openVideo()
    signal openStandalone()

    // Page numbers are shared with the command line and backend navigation.
    currentIndex: 0
    readonly property var routes: [
        { name: "home", page: homePage },
        { name: "player", page: playerPage },
        { name: "logs", page: logsPage },
        { name: "settings", page: settingsPage },
        { name: "about", page: aboutPage },
        { name: "media", page: libraryPage }
    ]
    readonly property var currentRoute: routes[selectedPage]
    readonly property string pageName: currentRoute ? currentRoute.name : ""
    readonly property real contentInset: currentRoute ? currentRoute.page.contentInset : 0
    // Keep exactly one resident page visible. During the outgoing fade only
    // the destination changes, so rapid selections do not queue intermediate pages.
    NumberAnimation {
        id: fade
        target: stack
        property: "opacity"
        to: 0
        duration: Ui.pageExitDuration
        easing.type: Easing.BezierSpline
        easing.bezierCurve: Ui.pageExitCurve
        onFinished: {
            offset.y = Ui.pageEnterOffset
            stack.showSelection()
            if (stack.motionEnabled) enter.start()
            else offset.y = 0
        }
    }
    NumberAnimation {
        id: enter
        target: offset
        property: "y"
        to: 0
        duration: Ui.pageEnterDuration
        easing.type: Easing.BezierSpline
        easing.bezierCurve: Ui.pageEnterCurve
    }
    function showSelection() {
        const focusTitle = stack.activeFocus
        currentIndex = selectedPage
        opacity = 1
        if (focusTitle && currentRoute) currentRoute.page.focusHeading()
    }
    function settle() {
        fade.stop()
        enter.stop()
        offset.y = 0
        showSelection()
    }
    Component.onCompleted: {
        ready = true
        currentIndex = selectedPage
    }
    onMotionEnabledChanged: if (ready && !motionEnabled && transitionRunning) settle()
    onSelectedPageChanged: {
        if (selectedPage !== 1) lastBrowsePage = selectedPage
        if (!ready) return
        if (!motionEnabled || selectedPage === currentIndex ||
                (backend.embeddedVideo && (selectedPage === 1 || currentIndex === 1))) {
            settle()
        } else if (!fade.running) {
            enter.stop()
            fade.start()
        }
    }

    function navigate(index) {
        if (!Number.isInteger(index) || index < 0 || index >= routes.length) return
        selectedPage = index
        // Move keyboard focus off the outgoing page. If the user tabs elsewhere
        // before the switch, showSelection must not take that focus back.
        if (exiting) stack.forceActiveFocus()
        else currentRoute.page.focusHeading()
    }
    function focusFirstSearchResult() { homePage.focusFirstSearchResult() }
    function resetHomeScroll() { homePage.contentItem.contentY = 0 }

    Connections {
        target: stack.backend
        function onRequestNavigateToPage(page, tab) { stack.navigate(page) }
    }

    HomePage {
        id: homePage
        objectName: "homePage"
        backend: stack.backend
        searchField: stack.searchField
        onOpenDanmakuForAnime: (title, episodeTitle, episodeNumber) => {
            stack.backend.showOnlineDanmakuForAnime(title, episodeTitle, episodeNumber)
        }
    }
    PlayerPage {
        id: playerPage
        objectName: "playerPage"
        backend: stack.backend
        onOpenVideo: stack.openVideo()
        onOpenStandalone: stack.openStandalone()
    }
    LogsPage {
        id: logsPage
        backend: stack.backend
    }
    SettingsPage {
        id: settingsPage
        backdrop: stack.backdrop
        objectName: "settingsPage"
        backend: stack.backend
    }
    AboutPage {
        id: aboutPage
        objectName: "aboutPage"
    }
    MediaLibraryPage {
        id: libraryPage
        objectName: "mediaLibraryPage"
        backend: stack.backend
    }
}
