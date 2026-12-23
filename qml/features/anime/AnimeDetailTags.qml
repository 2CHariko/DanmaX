import QtQuick
import QtQuick.Controls.FluentWinUI3
import QtQuick.Layouts
import "../../i18n"
import "../../theme"

ColumnLayout {
    id: section
    required property var detail
    required property bool tagsExpanded
    signal toggleRequested()
    Layout.fillWidth: true
    spacing: 8
    visible: Boolean(section.detail && section.detail.tags && section.detail.tags.length > 0)
    Label {
        text: I18n.home.allTags
        font.pixelSize: Ui.layout.sectionHeaderSize
        font.weight: Font.DemiBold
    }
    Flow {
        id: tagsFlow
        objectName: "animeDetailTags"
        Layout.fillWidth: true
        spacing: 6
        readonly property var tags: (section.detail && section.detail.tags) || []
        readonly property real chipHeight: Math.ceil(tagMetrics.height) + 8
        // Reserve the trailing action before selecting a complete prefix.
        readonly property int collapsedCount: {
            let used = 0
            const widths = tags.map(tag => Math.min(Math.ceil(tagMetrics.advanceWidth(String(tag))) + 18, width))
            for (let i = 0; i < widths.length; ++i)
                used += widths[i] + (i > 0 ? spacing : 0)
            if (used <= width) return tags.length
            const available = Math.max(0, width - expandTagsButton.implicitWidth - spacing)
            used = 0
            let count = 0
            for (const chipWidth of widths) {
                const next = used + (count > 0 ? spacing : 0) + chipWidth
                if (next > available) break
                used = next
                ++count
            }
            return count
        }
        FontMetrics {
            id: tagMetrics
            font.pixelSize: Ui.layout.captionSize
        }
        Repeater {
            model: tagsFlow.tags
            delegate: Rectangle {
                required property string modelData
                required property int index
                visible: section.tagsExpanded || index < tagsFlow.collapsedCount
                implicitWidth: Math.min(tagLabel.implicitWidth + 16, tagsFlow.width)
                implicitHeight: section.tagsExpanded ? tagLabel.implicitHeight + 8 : tagsFlow.chipHeight
                radius: Ui.layout.cardRadius
                color: Ui.palette.cardBackground
                border.width: 1
                border.color: Ui.palette.cardBorder
                Label {
                    id: tagLabel
                    anchors.centerIn: parent
                    readonly property bool isLongTag: (implicitWidth + 16) > tagsFlow.width
                    width: isLongTag ? Math.max(0, parent.width - 16) : implicitWidth
                    text: modelData
                    wrapMode: (isLongTag && section.tagsExpanded) ? Text.WrapAnywhere : Text.NoWrap
                    elide: (isLongTag && !section.tagsExpanded) ? Text.ElideRight : Text.ElideNone
                    font.pixelSize: Ui.layout.captionSize
                    color: Ui.palette.secondaryText
                }
            }
        }
        Button {
            id: expandTagsButton
            objectName: "animeDetailExpandTags"
            visible: tagsFlow.collapsedCount < tagsFlow.tags.length
            text: section.tagsExpanded ? I18n.home.collapseTags : I18n.home.expandTags
            font.pixelSize: Ui.layout.captionSize
            leftPadding: 8
            rightPadding: 8
            topPadding: 4
            bottomPadding: 4
            topInset: 0
            bottomInset: 0
            implicitWidth: Math.ceil(contentItem.implicitWidth) + leftPadding + rightPadding
            implicitHeight: tagsFlow.chipHeight
            onClicked: section.toggleRequested()
        }
    }
}
