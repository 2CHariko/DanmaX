import QtQuick
import QtQuick.Layouts

StackLayout {
    id: stack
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
    readonly property var currentRoute: routes[currentIndex]
    readonly property string pageName: currentRoute ? currentRoute.name : ""
    readonly property real contentInset: currentRoute ? currentRoute.page.contentInset : 0
    onCurrentIndexChanged: {
        if (currentIndex >= 0 && currentIndex !== 1 && currentIndex < routes.length)
            lastBrowsePage = currentIndex
    }

    function navigate(index) {
        if (!Number.isInteger(index) || index < 0 || index >= routes.length) return
        currentIndex = index
        routes[index].page.focusHeading()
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
