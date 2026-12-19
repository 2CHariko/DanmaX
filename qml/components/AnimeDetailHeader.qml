import QtQuick
import QtQuick.Controls.FluentWinUI3
import QtQuick.Layouts
import "../theme"
import "../i18n"

Rectangle {
    id: card
    required property var detail
    required property QtObject coverCache
    signal watchNowRequested(string animeTitle)
    Layout.fillWidth: true
    implicitHeight: headerRow.implicitHeight + 24
    radius: Ui.cardRadius
    color: Ui.cardBackground
    border.width: 1
    border.color: Ui.cardBorder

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
            radius: Ui.cardRadius
            color: Ui.dark ? Qt.rgba(1, 1, 1, 0.06) : Qt.rgba(0, 0, 0, 0.05)
            border.width: 1
            border.color: Ui.cardBorder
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
                    font.pixelSize: Ui.subtitleSize
                    font.weight: Font.Bold
                    color: Ui.textColor
                    wrapMode: Text.Wrap
                    maximumLineCount: 2
                    elide: Text.ElideRight
                }

                Label {
                    Layout.fillWidth: true
                    visible: text.length > 0 && text !== (card.detail && card.detail.title)
                    text: (card.detail && card.detail.originalTitle) || ""
                    font.pixelSize: Ui.captionSize
                    color: Ui.secondaryText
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
                    radius: 4
                    color: Ui.dark ? Qt.rgba(1, 0.75, 0, 0.16) : Qt.rgba(1, 0.6, 0, 0.12)
                    border.width: 1
                    border.color: Ui.dark ? Qt.rgba(1, 0.8, 0, 0.35) : Qt.rgba(0.9, 0.5, 0, 0.3)

                    Label {
                        id: scoreInner
                        anchors.centerIn: parent
                        text: I18n.format(I18n.home.heroRatingFormat, parent.scoreText)
                        font.pixelSize: Ui.captionSize
                        font.weight: Font.Bold
                        color: Ui.dark ? "#FFD043" : "#BC4B09"
                    }
                }

                // 评分人数
                Label {
                    visible: Boolean(card.detail && Number(card.detail.ratingCount) > 0)
                    text: I18n.format(I18n.home.ratingCountFormat, (card.detail && card.detail.ratingCount) || 0)
                    font.pixelSize: Ui.captionSize
                    color: Ui.secondaryText
                }

                // 分隔符
                Label {
                    visible: Boolean(card.detail && card.detail.airDate)
                    text: "·"
                    font.pixelSize: Ui.captionSize
                    color: Ui.secondaryText
                }

                // 首播日期
                Label {
                    visible: Boolean(card.detail && card.detail.airDate)
                    text: (card.detail && card.detail.airDate) || ""
                    font.pixelSize: Ui.captionSize
                    color: Ui.secondaryText
                }

                // 平台/载体
                Label {
                    visible: Boolean(card.detail && card.detail.platform)
                    text: "· " + ((card.detail && card.detail.platform) || "")
                    font.pixelSize: Ui.captionSize
                    color: Ui.secondaryText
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
                    icon.source: Ui.icon("play")
                    icon.width: 16
                    icon.height: 16
                    text: I18n.home.searchDanmakuTitle
                    font.weight: Font.DemiBold
                    Accessible.name: text
                    onClicked: card.watchNowRequested((card.detail && card.detail.title) || "")
                }

                Label {
                    Layout.fillWidth: true
                    text: I18n.home.singleEpisodeTip
                    font.pixelSize: Ui.captionSize
                    color: Ui.secondaryText
                    elide: Text.ElideRight
                }
            }
        }
    }
}
