import QtQuick
import QtQuick.Controls.FluentWinUI3
import QtQuick.Layouts
import "../theme"
import "../i18n"

Dialog {
    id: dialogRoot
    objectName: "animeDetailDialog"
    property var detail: ({})
    property bool loading: false
    property bool loadingSubject: false
    property bool loadingEpisodes: false
    property bool episodesAvailable: false
    property int episodePage: 0
    property int episodeTotal: 0
    property int episodePageCount: 1
    required property QtObject coverCache
    property bool stale: false
    property string error: ""
    property bool ownerVisible: true
    property bool requested: false
    function present() {
        const ready = opened
        requested = true
        if (ready) loadRequested()
    }
    onOwnerVisibleChanged: if (!ownerVisible) {
        requested = false
        resetEpisodes()
    }
    onOpened: {
        syncEpisodes()
        if (requested) loadRequested()
    }
    onClosed: {
        requested = false
        resetEpisodes()
    }

    readonly property var sourceEpisodes: (detail && detail.episodes) || []
    property var episodeSnapshot: []
    readonly property int preparedEpisodeCount: preparedModel.count
    readonly property bool preparingEpisodes: episodesAvailable && preparedEpisodeCount < sourceEpisodes.length
    onSourceEpisodesChanged: syncEpisodes()
    onEpisodesAvailableChanged: syncEpisodes()
    function resetEpisodes() {
        episodeSnapshot = []
        preparedModel.clear()
    }
    function syncEpisodes() {
        if (!opened || !ownerVisible || !episodesAvailable) {
            resetEpisodes()
            return
        }
        // detailChanged also updates status/subject fields: keep existing delegates
        // when the episode page itself has not changed.
        let same = episodeSnapshot.length === sourceEpisodes.length
        for (let i = 0; same && i < sourceEpisodes.length; ++i) {
            const a = episodeSnapshot[i], b = sourceEpisodes[i]
            same = a.id === b.id && a.sort === b.sort && a.title === b.title && a.airDate === b.airDate
        }
        if (!same) {
            preparedModel.clear()
            episodeSnapshot = sourceEpisodes
        }
    }
    ListModel { id: preparedModel }
    FrameAnimation {
        objectName: "animeEpisodePreparation"
        running: dialogRoot.opened && dialogRoot.ownerVisible
            && preparedModel.count < dialogRoot.episodeSnapshot.length
        onTriggered: {
            // Bound both the work count and its time. Appending preserves already
            // created delegates instead of resetting the Repeater's whole model.
            const start = Date.now()
            for (let n = 0; n < 8 && preparedModel.count < dialogRoot.episodeSnapshot.length; ++n) {
                preparedModel.append({ entry: dialogRoot.episodeSnapshot[preparedModel.count] })
                if (Date.now() - start >= 2) break
            }
        }
    }
    property bool tagsExpanded: false
    property real tagsSubjectId: 0
    onDetailChanged: {
        const id = Number(detail && detail.id) || 0
        if (id !== tagsSubjectId) {
            tagsSubjectId = id
            tagsExpanded = false
        }
    }
    readonly property bool hasValidDetail: Boolean(detail && Number(detail.id) > 0)
    property string currentDate: Qt.formatDateTime(new Date(), "yyyy-MM-dd")

    function isFutureEpisode(value) {
        var text = String(value || "")
        if (!/^\d{4}-\d{2}-\d{2}$/.test(text)) return false
        var date = new Date(Number(text.slice(0, 4)), Number(text.slice(5, 7)) - 1, Number(text.slice(8, 10)))
        if (Qt.formatDateTime(date, "yyyy-MM-dd") !== text) return false
        return text > currentDate
    }

    onAboutToShow: currentDate = Qt.formatDateTime(new Date(), "yyyy-MM-dd")
    Timer {
        interval: 60000
        repeat: true
        running: dialogRoot.visible
        onTriggered: dialogRoot.currentDate = Qt.formatDateTime(new Date(), "yyyy-MM-dd")
    }

    signal closeRequested()
    signal loadRequested()
    signal retryRequested()
    signal episodePageRequested(int page)
    signal watchNowRequested(string animeTitle)
    signal episodeSelected(string animeTitle, string episodeTitle, real episodeNumber)

    parent: Overlay.overlay
    x: parent ? Math.max(8, (parent.width - width) / 2) : 0
    y: parent ? Math.max(8, (parent.height - height) / 2) : 0
    width: parent ? Math.min(parent.width - 24, Math.round(780 * Ui.textScale)) : 780
    height: parent ? Math.min(parent.height - 24, Math.round(620 * Ui.textScale)) : 620
    modal: true
    focus: true
    closePolicy: Popup.CloseOnEscape
    visible: ownerVisible && (requested || hasValidDetail || loading || error.length > 0)
    title: (detail && detail.title) || I18n.home.heroDetails
    header: null
    // Keep the native scrollbar's full hit area inside the shared outer inset.
    leftPadding: Ui.scrollInset(detailVerticalBar.implicitWidth, padding)
    topPadding: leftPadding
    rightPadding: leftPadding
    bottomPadding: leftPadding
    standardButtons: Dialog.NoButton
    onRejected: closeRequested()
    footer: DialogButtonBox {
        alignment: Qt.AlignRight
        Button {
            objectName: "closeAnimeDetail"
            text: I18n.common.close
            DialogButtonBox.buttonRole: DialogButtonBox.RejectRole
            onClicked: dialogRoot.closeRequested()
        }
    }
    Binding { target: dialogRoot.enter; property: "enabled"; value: Ui.motionEnabled }
    Binding { target: dialogRoot.exit; property: "enabled"; value: Ui.motionEnabled }
    ContentReveal { id: headerReveal; target: detailHeader }

    contentItem: ScrollView {
        id: detailScroll
        Accessible.name: dialogRoot.title
        clip: true
        padding: 0
        contentWidth: availableWidth
        ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
        rightPadding: 0
        ScrollBar.vertical: AppScrollBar {
            id: detailVerticalBar
            objectName: "animeDetailVerticalScrollBar"
            viewport: detailScroll
            scrollTarget: detailScroll.contentItem
            wheelBottom: dialogRoot.footer.y
            Accessible.name: I18n.common.pageScrollBarAccessible
        }

        ColumnLayout {
            width: detailScroll.availableWidth
            spacing: 16

            LoadingPlaceholder {
                objectName: "animeDetailSkeleton"
                appearance: "detail"
                loading: dialogRoot.opened && dialogRoot.loadingSubject
                hasContent: dialogRoot.hasValidDetail
                onContentReady: headerReveal.restart()
            }

            // 错误提示与重试卡片
            Rectangle {
                Layout.fillWidth: true
                visible: dialogRoot.error.length > 0
                implicitHeight: errorLayout.implicitHeight + 24
                radius: Ui.cardRadius
                color: Ui.dark ? Qt.rgba(0.9, 0.2, 0.2, 0.12) : Qt.rgba(0.9, 0.1, 0.1, 0.08)
                border.width: 1
                border.color: Ui.dark ? Qt.rgba(0.9, 0.3, 0.3, 0.35) : Qt.rgba(0.9, 0.2, 0.2, 0.25)

                RowLayout {
                    id: errorLayout
                    anchors.fill: parent
                    anchors.margins: 12
                    spacing: 12

                    Label {
                        Layout.fillWidth: true
                        text: dialogRoot.error
                        wrapMode: Text.WordWrap
                        color: Ui.dark ? "#FF9999" : "#C42B1C"
                        Accessible.role: Accessible.AlertMessage
                    }

                    Button {
                        visible: !dialogRoot.loading
                        text: I18n.common.refresh
                        onClicked: dialogRoot.retryRequested()
                    }
                }
            }

            // 顶部核心媒体卡片（海报 + 标题 + 评分/元数据 + 主行动 CTA 按钮）
            AnimeDetailHeader {
                id: detailHeader
                visible: dialogRoot.hasValidDetail
                detail: dialogRoot.detail
                coverCache: dialogRoot.coverCache
                onWatchNowRequested: title => dialogRoot.watchNowRequested(title)
            }

            // 分集选集区
            AnimeEpisodeSection {
                visible: dialogRoot.hasValidDetail
                episodeModel: preparedModel
                detail: dialogRoot.detail
                episodesAvailable: dialogRoot.episodesAvailable
                episodeTotal: dialogRoot.episodeTotal
                episodePage: dialogRoot.episodePage
                episodePageCount: dialogRoot.episodePageCount
                loadingEpisodes: dialogRoot.loadingEpisodes
                preparingEpisodes: dialogRoot.preparingEpisodes
                preparedEpisodeCount: dialogRoot.preparedEpisodeCount
                sourceEpisodes: dialogRoot.sourceEpisodes
                opened: dialogRoot.opened
                isFutureEpisode: dialogRoot.isFutureEpisode
                onEpisodePageRequested: page => dialogRoot.episodePageRequested(page)
                onEpisodeSelected: (title, episode, number) => dialogRoot.episodeSelected(title, episode, number)
            }

            AnimeDetailTags {
                detail: dialogRoot.detail
                tagsExpanded: dialogRoot.tagsExpanded
                onToggleRequested: dialogRoot.tagsExpanded = !dialogRoot.tagsExpanded
            }

            // 剧情简介区（独立轻量微卡片，自然适应长文本滚动）
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 6
                visible: dialogRoot.hasValidDetail

                Label {
                    text: I18n.home.summarySectionTitle
                    font.pixelSize: Ui.sectionHeaderSize
                    font.weight: Font.DemiBold
                    color: Ui.textColor
                }

                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: summaryText.implicitHeight + 20
                    radius: Ui.cardRadius
                    color: Ui.dark ? Qt.rgba(1, 1, 1, 0.03) : Qt.rgba(0, 0, 0, 0.02)
                    border.width: 1
                    border.color: Ui.cardBorder

                    Label {
                        id: summaryText
                        anchors.fill: parent
                        anchors.margins: 10
                        text: (dialogRoot.detail && dialogRoot.detail.summary) || I18n.home.noSummary
                        wrapMode: Text.Wrap
                        color: Ui.secondaryText
                        lineHeight: 1.3
                        font.pixelSize: Ui.captionSize
                    }
                }
            }
        }
    }
}
