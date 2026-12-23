import QtQuick
import QtQuick.Controls.FluentWinUI3
import QtQuick.Layouts
import "../../i18n"
import "../../theme"

Rectangle {
    id: card
    required property var detail
    required property QtObject coverCache
    signal watchNowRequested(string animeTitle)
    Layout.fillWidth: true
    implicitHeight: headerRow.implicitHeight + 24
    radius: Ui.layout.cardRadius
    color: Ui.palette.cardBackground
    border.width: 1
    border.color: Ui.palette.cardBorder

    RowLayout {
        id: headerRow
        anchors.fill: parent
        anchors.margins: 12
        spacing: 16

        // 左侧海报封面容器（固定经典比例、圆角微边、加载骨架占位）
        Rectangle {
            Layout.preferredWidth: Math.round(116 * Ui.textScale)
            Layout.preferredHeight: Math.round(160 * Ui.textScale)
            Layout.alignment: Qt.AlignTop
            radius: Ui.layout.cardRadius
            color: Ui.palette.subtleFill
            border.width: 1
            border.color: Ui.palette.cardBorder
            clip: true

            CachedCoverImage {
                id: posterImg
                anchors.fill: parent
                cacheService: card.coverCache
                remoteSource: (card.detail && card.detail.cover) || ""
                sourceSize.width: 320
                fillMode: Image.PreserveAspectCrop
                asynchronous: true
                cache: true
            }
        }

        // 右侧核心信息流与主行动区
        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.alignment: Qt.AlignTop
            spacing: 8

            // 标题区：中文主标题 + 原名/外文副标题
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 2

                Label {
                    Layout.fillWidth: true
                    text: (card.detail && card.detail.title) || ""
                    font.pixelSize: Ui.layout.subtitleSize
                    font.weight: Font.Bold
                    color: Ui.palette.textColor
                    wrapMode: Text.Wrap
                    maximumLineCount: 2
                    elide: Text.ElideRight
                }

                Label {
                    Layout.fillWidth: true
                    visible: text.length > 0 && text !== (card.detail && card.detail.title)
                    text: (card.detail && card.detail.originalTitle) || ""
                    font.pixelSize: Ui.layout.captionSize
                    color: Ui.palette.secondaryText
                    elide: Text.ElideRight
                }
            }

            // 元信息徽章行：评分胶囊、评分人数、首播、平台类型
            RowLayout {
                Layout.fillWidth: true
                spacing: 6

                // 评分高光胶囊
                Rectangle {
                    readonly property string scoreText: (card.detail && card.detail.score) || ""
                    visible: scoreText.length > 0
                    implicitWidth: scoreInner.implicitWidth + 10
                    implicitHeight: scoreInner.implicitHeight + 4
                    radius: Ui.layout.controlRadius
                    color: Ui.palette.ratingFill
                    border.width: 1
                    border.color: Ui.palette.ratingBorder

                    Label {
                        id: scoreInner
                        anchors.centerIn: parent
                        text: I18n.format(I18n.home.heroRatingFormat, parent.scoreText)
                        font.pixelSize: Ui.layout.captionSize
                        font.weight: Font.Bold
                        color: Ui.palette.ratingText
                    }
                }

                // 评分人数
                Label {
                    visible: Boolean(card.detail && Number(card.detail.ratingCount) > 0)
                    text: I18n.format(I18n.home.ratingCountFormat, (card.detail && card.detail.ratingCount) || 0)
                    font.pixelSize: Ui.layout.captionSize
                    color: Ui.palette.secondaryText
                }

                // 分隔符
                Label {
                    visible: Boolean(card.detail && card.detail.airDate)
                    text: "·"
                    font.pixelSize: Ui.layout.captionSize
                    color: Ui.palette.secondaryText
                }

                // 首播日期
                Label {
                    visible: Boolean(card.detail && card.detail.airDate)
                    text: (card.detail && card.detail.airDate) || ""
                    font.pixelSize: Ui.layout.captionSize
                    color: Ui.palette.secondaryText
                }

                // 平台/载体
                Label {
                    visible: Boolean(card.detail && card.detail.platform)
                    text: "· " + ((card.detail && card.detail.platform) || "")
                    font.pixelSize: Ui.layout.captionSize
                    color: Ui.palette.secondaryText
                }
            }

            Item { Layout.fillHeight: true }

            // 主行动点（CTA）操作栏
            RowLayout {
                Layout.fillWidth: true
                spacing: 12

                Button {
                    id: watchNowBtn
                    highlighted: true
                    icon.source: Ui.icon("search-16")
                    icon.width: Ui.layout.iconCompact
                    icon.height: Ui.layout.iconCompact
                    text: I18n.home.searchDanmakuTitle
                    font.weight: Font.DemiBold
                    Accessible.name: text
                    onClicked: card.watchNowRequested((card.detail && card.detail.title) || "")
                }

                Label {
                    Layout.fillWidth: true
                    text: I18n.home.singleEpisodeTip
                    font.pixelSize: Ui.layout.captionSize
                    color: Ui.palette.secondaryText
                    elide: Text.ElideRight
                }
            }
        }
    }
}
