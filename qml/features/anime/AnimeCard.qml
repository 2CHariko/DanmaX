import QtQuick
import QtQuick.Controls.FluentWinUI3
import QtQuick.Layouts
import "../../i18n"
import "../../theme"

Item {
    id: cardRoot
    property var animeData: null
    required property QtObject coverCache
    signal clicked()

    readonly property var effectiveData: animeData
    readonly property string cardTitle: effectiveData ? (effectiveData.title || "") : ""
    readonly property string cardScore: effectiveData ? (effectiveData.score || "") : ""
    readonly property string cardCover: effectiveData ? (effectiveData.cover || "") : ""
    readonly property string cardAirDate: effectiveData ? (effectiveData.airDate || "") : ""
    readonly property string cardBadge: effectiveData && effectiveData.badge ? effectiveData.badge : ""

    width: Math.round(140 * Ui.textScale)
    height: Math.round(210 * Ui.textScale)

    activeFocusOnTab: true
    Accessible.role: Accessible.Button
    Accessible.name: cardTitle + (cardScore.length > 0 ? " " + I18n.format(I18n.home.heroRatingFormat, cardScore) : "")
    Accessible.onPressAction: cardRoot.clicked()

    Keys.onReturnPressed: cardRoot.clicked()
    Keys.onSpacePressed: cardRoot.clicked()

    Rectangle {
        id: cardBg
        anchors.fill: parent
        radius: Ui.layout.cardRadius
        color: Ui.palette.cardBackground
        clip: true

        // 海报大图（异步加载，限制解码宽度以节约纹理显存）
        CachedCoverImage {
            id: posterImg
            anchors.fill: parent
            cacheService: cardRoot.coverCache
            remoteSource: cardCover
            asynchronous: true
            cache: true
            sourceSize.width: 280
            fillMode: Image.PreserveAspectCrop
        }

        // 底部渐变半透明暗影遮罩，确保任意封面下的白色文字清晰可辨
        Rectangle {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            height: Math.max(Math.round(72 * Ui.textScale), caption.implicitHeight + 16)
            color: Ui.colors.window
            gradient: Ui.highContrast ? null : scrim
            Gradient {
                id: scrim
                GradientStop { position: 0.0; color: "transparent" }
                GradientStop { position: 0.35; color: Ui.palette.mediaScrimMid }
                GradientStop { position: 1.0; color: Ui.palette.mediaScrimEnd }
            }
        }

        // 底部标题与播出信息
        ColumnLayout {
            id: caption
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            anchors.margins: 8
            spacing: 2

            Label {
                Layout.fillWidth: true
                text: cardTitle
                font.pixelSize: Ui.layout.captionSize
                font.weight: Font.DemiBold
                color: Ui.palette.mediaText
                maximumLineCount: 2
                wrapMode: Text.WordWrap
                elide: Text.ElideRight
            }

            Label {
                Layout.fillWidth: true
                text: cardAirDate
                font.pixelSize: Math.max(9, Math.round(10 * Ui.textScale))
                color: Ui.palette.mediaSecondaryText
                elide: Text.ElideRight
                visible: text.length > 0
            }
        }

        // 右上角评分胶囊
        Rectangle {
            anchors.top: parent.top
            anchors.right: parent.right
            anchors.margins: 6
            width: ratingLabel.implicitWidth + 8
            height: ratingLabel.implicitHeight + 4
            radius: Ui.layout.controlRadius
            color: Ui.palette.mediaBadgeSurface
            border.width: 1
            border.color: Ui.palette.mediaBadgeBorder
            visible: cardScore.length > 0

            Label {
                id: ratingLabel
                anchors.centerIn: parent
                text: I18n.format(I18n.home.heroRatingFormat, cardScore)
                font.pixelSize: Math.max(9, Math.round(10 * Ui.textScale))
                font.weight: Font.Bold
                color: Ui.palette.mediaRatingText
            }
        }

        // 左上角角标徽章（本地缓存、连载中等）
        Rectangle {
            anchors.top: parent.top
            anchors.left: parent.left
            anchors.margins: 6
            width: badgeLabel.implicitWidth + 8
            height: badgeLabel.implicitHeight + 4
            radius: Ui.layout.controlRadius
            color: Ui.palette.accentColor
            visible: cardBadge.length > 0

            Label {
                id: badgeLabel
                anchors.centerIn: parent
                text: cardBadge
                font.pixelSize: Math.max(9, Math.round(10 * Ui.textScale))
                font.weight: Font.DemiBold
                color: Ui.palette.accentBadgeText
            }
        }
    }

    // 海报和渐变层铺满卡片，边框须在两者之上绘制。
    Rectangle {
        anchors.fill: cardBg
        radius: cardBg.radius
        color: "transparent"
        border.width: cardRoot.activeFocus ? 2 : 1
        border.color: cardRoot.activeFocus ? Ui.palette.accentColor
                    : hoverArea.containsMouse ? Ui.palette.cardBorderHover : Ui.palette.cardBorder
    }

    MouseArea {
        id: hoverArea
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: { cardRoot.forceActiveFocus(); cardRoot.clicked() }
    }
}
