import QtQuick
import QtQuick.Controls.FluentWinUI3
import QtQuick.Layouts
import "../../controls/feedback"
import "../../controls/popups"
import "../../i18n"
import "../../theme"

ColumnLayout {
    id: episodes
    required property var detail
    required property bool episodesAvailable
    required property int episodeTotal
    required property int episodePage
    required property int episodePageCount
    required property bool loadingEpisodes
    required property bool preparingEpisodes
    required property int preparedEpisodeCount
    required property var sourceEpisodes
    required property bool opened
    required property var isFutureEpisode
    required property var episodeModel
    signal episodePageRequested(int page)
    signal episodeSelected(string animeTitle, string episodeTitle, real episodeNumber)
    ContentReveal { id: episodesReveal; target: episodesFlow }
    Layout.fillWidth: true
    spacing: 8

    // 选集标题与话数提示
    RowLayout {
        Layout.fillWidth: true
        spacing: 8

        Label {
            text: I18n.home.episodesSectionTitle
            font.pixelSize: Ui.layout.sectionHeaderSize
            font.weight: Font.DemiBold
            color: Ui.palette.textColor
            Layout.alignment: Qt.AlignVCenter
        }

        Label {
            objectName: "animeEpisodeCount"
            text: episodes.episodesAvailable || episodes.episodeTotal > 0
                ? I18n.format(I18n.home.episodesCountFormat, episodes.episodeTotal)
                : (episodes.loadingEpisodes ? I18n.common.loading : "")
            font.pixelSize: Ui.layout.captionSize
            color: Ui.palette.secondaryText
            Layout.alignment: Qt.AlignVCenter
        }

        Item {
            Layout.fillWidth: true
        }

        // 紧凑分页控制器（靠右对齐，与标题同行，消除纵向冗余与横向过度拉伸）
        RowLayout {
            visible: episodes.episodePageCount > 1
            spacing: 4
            Layout.alignment: Qt.AlignVCenter

            Button {
                id: prevRangeBtn
                objectName: "animeEpisodesPrevious"
                icon.source: Ui.icon("chevron-left-16")
                icon.width: Ui.layout.iconCompact
                icon.height: Ui.layout.iconCompact
                display: AbstractButton.IconOnly
                Accessible.name: I18n.home.previousEpisodeRange
                ToolTip.visible: hovered
                ToolTip.text: Accessible.name
                enabled: episodes.episodePage > 0
                implicitWidth: implicitHeight
                implicitHeight: episodeRangeCombo.implicitHeight
                onClicked: episodes.episodePageRequested(episodes.episodePage - 1)
            }

            AppComboBox {
                id: episodeRangeCombo
                objectName: "animeEpisodeRange"
                implicitWidth: Math.round(136 * Ui.textScale)
                Accessible.name: I18n.home.episodeRange
                model: {
                    const ranges = []
                    for (let i = 0; i < episodes.episodePageCount; ++i)
                        ranges.push(I18n.format(I18n.home.episodeRangeFormat, i * 100 + 1,
                            Math.min((i + 1) * 100, episodes.episodeTotal)))
                    return ranges
                }
                currentIndex: episodes.episodePage
                onActivated: index => episodes.episodePageRequested(index)
            }

            Button {
                id: nextRangeBtn
                objectName: "animeEpisodesNext"
                icon.source: Ui.icon("chevron-right-16")
                icon.width: Ui.layout.iconCompact
                icon.height: Ui.layout.iconCompact
                display: AbstractButton.IconOnly
                Accessible.name: I18n.home.nextEpisodeRange
                ToolTip.visible: hovered
                ToolTip.text: Accessible.name
                enabled: episodes.episodePage + 1 < episodes.episodePageCount
                implicitWidth: implicitHeight
                implicitHeight: episodeRangeCombo.implicitHeight
                onClicked: episodes.episodePageRequested(episodes.episodePage + 1)
            }
        }
    }

    // Reserve the complete grid height while its controls are prepared.
    Item {
        Layout.fillWidth: true
        visible: (episodes.loadingEpisodes && !episodes.episodesAvailable)
            || episodes.sourceEpisodes.length > 0
        readonly property real cellWidth: Math.round(52 * Ui.textScale)
        readonly property real cellHeight: Math.round(36 * Ui.textScale)
        readonly property int columns: Math.max(1, Math.floor((width + 8) / (cellWidth + 8)))
        implicitHeight: episodes.episodesAvailable && episodes.sourceEpisodes.length > 0
            ? Math.ceil(episodes.sourceEpisodes.length / columns) * (cellHeight + 8) - 8
            : episodesPlaceholder.implicitHeight
        LoadingPlaceholder {
            id: episodesPlaceholder
            anchors.fill: parent
            objectName: "animeEpisodesSkeleton"
            appearance: "episodes"
            loading: episodes.opened && (episodes.loadingEpisodes || episodes.preparingEpisodes)
            hasContent: episodes.preparedEpisodeCount > 0
                || (episodes.episodesAvailable && !episodes.preparingEpisodes)
            onContentReady: episodesReveal.restart()
        }
        Flow {
            id: episodesFlow
            objectName: "animeEpisodesContent"
            visible: episodes.episodesAvailable && episodes.preparedEpisodeCount > 0
            width: parent.width
            spacing: 8

            Repeater {
                model: episodes.episodeModel
                delegate: Item {
                    id: episodeDelegate
                    required property var entry
                    readonly property var modelData: entry
                    implicitWidth: epBtn.implicitWidth
                    implicitHeight: epBtn.implicitHeight
                    HoverHandler {
                        id: episodeHover
                        objectName: "animeEpisodeHover" + episodeDelegate.modelData.sort
                    }
                    // 悬停提示完整信息（集数 + 详细标题 + 播出时间）
                    ToolTip.visible: episodeHover.hovered
                    ToolTip.delay: 200
                    ToolTip.text: {
                        var numStr = I18n.format(I18n.home.episodeNumberFormat, modelData.sort)
                        var titleStr = String(modelData.title || "").trim()
                        var res = numStr
                        if (titleStr.length > 0 && titleStr !== numStr) {
                            res += "  " + titleStr
                        }
                        if (modelData.airDate && modelData.airDate.length > 0) {
                            res += "（" + modelData.airDate + "）"
                        }
                        return res
                    }

                    Button {
                        id: epBtn
                        anchors.fill: parent
                        readonly property var modelData: episodeDelegate.modelData
                        objectName: "animeEpisode" + modelData.sort
                        enabled: !episodes.isFutureEpisode(modelData.airDate)

                        readonly property real sortNum: Number(modelData.sort) || 0
                        readonly property string displayNum: {
                            if (sortNum <= 0) return String(modelData.sort || "")
                            if (Math.floor(sortNum) === sortNum) {
                                return sortNum < 10 ? ("0" + sortNum) : String(sortNum)
                            }
                            return String(sortNum)
                        }

                        text: displayNum
                        font.pixelSize: Math.round(13 * Ui.textScale)
                        font.weight: Font.DemiBold

                        // 统一规整方块尺寸，内部居中对齐，彻底根除省略号截断
                        implicitWidth: Math.round(52 * Ui.textScale)
                        implicitHeight: Math.round(36 * Ui.textScale)
                        leftPadding: 4
                        rightPadding: 4

                        Accessible.name: I18n.format(I18n.home.episodeLoadDanmaku, modelData.sort) +
                            (modelData.title && modelData.title.length > 0 ? (" · " + modelData.title) : "")

                        onClicked: episodes.episodeSelected(
                            (episodes.detail && episodes.detail.title) || "",
                            modelData.title || "",
                            Number(modelData.sort)
                        )
                    }
                }
            }
        }
    }

    Label {
        visible: episodes.episodesAvailable && !episodes.loadingEpisodes && ((episodes.detail && episodes.detail.episodes) || []).length === 0
        text: I18n.home.noEpisodes
        color: Ui.palette.secondaryText
        font.pixelSize: Ui.layout.captionSize
    }
}
