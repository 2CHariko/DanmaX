import QtQuick
import QtQuick.Controls.FluentWinUI3
import QtQuick.Layouts
import "../controls/feedback"
import "../controls/layout"
import "../features/anime"
import "../i18n"
import "../theme"

PageFrame {
    id: page
    required property QtObject metadata
    required property QtObject library
    signal loadCached(string key)
    required property Item searchField
    function focusFirstSearchResult() { searchPane.focusFirstResult() }
    signal openDanmakuForAnime(string title, string episodeTitle, real episodeNumber)
    property real detailSubjectId: 0
    function showDetails(anime) {
        if (!anime || !(Number(anime.id) > 0)) return
        detailSubjectId = Number(anime.id)
        page.metadata.clearDetail()
        detailDialog.present()
    }

    title: I18n.home.title
    description: I18n.home.description
    headingVisible: !searchPane.showingResults
    headerActions: [
        Button {
            objectName: "refreshCalendar"
            text: I18n.home.refreshSchedule
            enabled: !page.metadata.loading
            onClicked: page.metadata.refreshCalendar(true)
        }
    ]

    property int activeWeekday: page.metadata.todayWeekday
    readonly property bool coldLoading: (page.metadata.loading && page.metadata.weeklyCalendar.length === 0)
        || (page.metadata.homeClassifying && !page.metadata.homeHeroAnime.id)
    ContentReveal { id: heroReveal; target: heroBanner }
    ContentReveal { id: weeklyReveal; target: weeklyRail }
    ContentReveal { id: topReveal; target: topRatedRail }

    // 计算当前所选星期的番剧列表
    readonly property var currentWeekdayList: {
        const cal = page.metadata.homeWeeklyCalendar
        if (!cal || cal.length === 0) return []
        for (let i = 0; i < cal.length; ++i) {
            if (cal[i].weekdayId === page.activeWeekday) {
                return cal[i].items || []
            }
        }
        return []
    }

    // 格式化本地弹幕缓存为最近在看卡片列表
    readonly property var recentWatchedList: {
        const entries = page.library.cachedEntries
        if (!entries || entries.length === 0) return []
        const list = []
        const covers = {}
        for (const day of page.metadata.weeklyCalendar || []) {
            for (const anime of day.items || []) {
                if (anime.cover) { covers[anime.title] = anime.cover; covers[anime.originalTitle] = anime.cover }
            }
        }
        const seen = {}
        for (let i = 0; i < entries.length && list.length < 12; ++i) {
            const entry = entries[i]
            if (!entry.valid || !entry.key) continue
            const identity = entry.animeTitle || entry.key
            if (seen[identity]) continue
            seen[identity] = true
            list.push({
                id: entry.episodeId || (i + 1),
                title: entry.animeTitle || entry.key,
                originalTitle: entry.episodeTitle,
                airDate: entry.episodeTitle || "",
                cover: entry.imageUrl || covers[entry.animeTitle] || "",
                score: "",
                badge: I18n.home.cachedBadge,
                key: entry.key
            })
        }
        return list
    }

    AnimeSearchPane {
        id: searchPane
        metadata: page.metadata
        onDetailsRequested: anime => page.showDetails(anime)
        onRevealRequested: item => page.reveal(item)
    }
    Shortcut {
        objectName: "homeAnimeSearchShortcut"
        sequences: [StandardKey.Find]
        enabled: page.visible && page.searchField.visible
        onActivated: {
            page.searchField.contentItem.forceActiveFocus(Qt.ShortcutFocusReason)
        }
    }

    Label {
        readonly property string statusText: page.metadata.loading
            ? (page.metadata.weeklyCalendar.length > 0 ? I18n.home.updatingCache : I18n.home.loadingCalendar)
            : page.metadata.error
        visible: !searchPane.showingResults && statusText.length > 0
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        text: statusText
        color: page.metadata.loading ? Ui.palette.secondaryText : Ui.palette.cautionText
        Accessible.role: Accessible.AlertMessage
    }

    // 1. 顶部 Hero Banner 流媒体焦点推荐
    LoadingPlaceholder {
        objectName: "homeHeroSkeleton"
        loading: page.coldLoading && !searchPane.showingResults
        hasContent: Boolean(page.metadata.homeHeroAnime.id)
        appearance: "hero"
        onContentReady: heroReveal.restart()
    }
    HeroBanner {
        id: heroBanner
        visible: !searchPane.showingResults && !page.coldLoading && Boolean(page.metadata.homeHeroAnime.id)
        anime: page.metadata.homeHeroAnime
        coverCache: page.metadata.coverCache
        onWatchNowClicked: title => page.openDanmakuForAnime(title, "", 0)
        onDetailsClicked: anime => page.showDetails(anime)
    }

    // 2. 轨道一：继续追番 / 本地缓存历史（有历史记录时展示）
    AnimeRail {
        coverCache: page.metadata.coverCache
        visible: !searchPane.showingResults && Boolean(page.recentWatchedList && page.recentWatchedList.length > 0)
        title: I18n.home.continueWatching
        onVerticalScrollRequested: (pixels, angle) => page.scrollVertical(pixels, angle)
        model: page.recentWatchedList
        onCardClicked: anime => {
            if (!anime) return
            if (anime.key && anime.key.length > 0) {
                page.loadCached(anime.key)
            } else {
                page.openDanmakuForAnime(anime.title, "", 0)
            }
        }
    }

    // 3. 轨道二：今日新番 / 追番周历（支持周一至周日 7 天 Tab 快速切换）
    LoadingPlaceholder {
        objectName: "homeCalendarSkeleton"
        loading: !searchPane.showingResults && (page.coldLoading || (page.metadata.homeClassifying && page.currentWeekdayList.length === 0))
        hasContent: page.currentWeekdayList.length > 0
        appearance: "cards"
        onContentReady: weeklyReveal.restart()
    }
    AnimeRail {
        id: weeklyRail
        coverCache: page.metadata.coverCache
        visible: !searchPane.showingResults && !page.coldLoading
        title: I18n.home.weeklyCalendar
        onVerticalScrollRequested: (pixels, angle) => page.scrollVertical(pixels, angle)
        weekdayTabs: I18n.home.weekdays
        selectedWeekday: page.activeWeekday
        model: page.currentWeekdayList
        onWeekdaySelected: day => {
            page.activeWeekday = day
        }
        onCardClicked: anime => {
            page.showDetails(anime)
        }
    }

    // 4. 轨道三：季度热门 / 评分榜单
    LoadingPlaceholder {
        objectName: "homeTopRatedSkeleton"
        loading: page.coldLoading && !searchPane.showingResults
        hasContent: page.metadata.homeTopRated.length > 0
        appearance: "cards"
        onContentReady: topReveal.restart()
    }
    AnimeRail {
        id: topRatedRail
        coverCache: page.metadata.coverCache
        visible: !searchPane.showingResults && !page.coldLoading
        title: I18n.home.topRated
        emptyText: I18n.home.emptyTopRated
        onVerticalScrollRequested: (pixels, angle) => page.scrollVertical(pixels, angle)
        model: page.metadata.homeTopRated
        onCardClicked: anime => {
            page.showDetails(anime)
        }
    }

    // 5. 番剧详情弹层
    AnimeDetailDialog {
        id: detailDialog
        ownerVisible: page.visible
        detail: page.metadata.currentDetail
        loading: page.metadata.loadingDetail
        loadingSubject: page.metadata.loadingSubject
        loadingEpisodes: page.metadata.loadingEpisodes
        episodesAvailable: page.metadata.episodesAvailable
        episodePage: page.metadata.episodePage
        episodeTotal: page.metadata.episodeTotal
        episodePageCount: page.metadata.episodePageCount
        stale: page.metadata.detailStale
        coverCache: page.metadata.coverCache
        error: page.metadata.detailError
        onLoadRequested: page.metadata.fetchDetail(page.detailSubjectId)
        onRetryRequested: page.metadata.fetchDetail(page.detailSubjectId, true)
        onEpisodePageRequested: index => page.metadata.fetchEpisodePage(index)
        onCloseRequested: {
            detailDialog.requested = false
            page.metadata.clearDetail()
        }
        onWatchNowRequested: animeTitle => {
            detailDialog.requested = false
            page.metadata.clearDetail()
            page.openDanmakuForAnime(animeTitle, "", 0)
        }
        onEpisodeSelected: (animeTitle, episodeTitle, episodeNumber) => {
            detailDialog.requested = false
            page.metadata.clearDetail()
            page.openDanmakuForAnime(animeTitle, episodeTitle, episodeNumber)
        }
    }

    Component.onCompleted: {
        page.metadata.refreshCalendar(false)
    }
    onVisibleChanged: {
        if (!page.metadata) return
        if (!visible) page.metadata.clearDetail()
        else page.metadata.refreshCalendar(false)
    }
}
