import QtQuick
import QtQuick.Controls.FluentWinUI3
import QtQuick.Layouts
import "../../controls/feedback"
import "../../i18n"
import "../../theme"

ColumnLayout {
    id: pane
    required property QtObject metadata
    readonly property bool showingResults: metadata.searchKeyword.length > 0
    signal detailsRequested(var anime)
    signal revealRequested(var item)
    Layout.fillWidth: true
    spacing: 12

    visible: showingResults
    function focusFirstResult() {
        if (results.count > 0) pane.revealRequested(results.itemAt(0))
    }

    ColumnLayout {
        Layout.fillWidth: true
        spacing: 8
        visible: pane.showingResults
        Label {
            Layout.fillWidth: true
            text: I18n.format(I18n.home.searchResultsTitle, pane.metadata.searchKeyword)
            textFormat: Text.PlainText
            font.pixelSize: Ui.layout.subtitleSize
            font.weight: Font.DemiBold
            wrapMode: Text.WordWrap
            maximumLineCount: 2
            elide: Text.ElideRight
            Accessible.role: Accessible.Heading
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            BusyIndicator { running: pane.metadata.searching; visible: running }
            Label {
                objectName: "homeSearchStatus"
                Layout.fillWidth: true
                text: pane.metadata.searching ? (pane.metadata.searchStale ? I18n.home.updatingCache : I18n.home.searchLoading)
                    : pane.metadata.searchError || (pane.metadata.searchResults.length === 0 ? I18n.home.searchEmpty
                    : I18n.format(I18n.home.searchCount, pane.metadata.searchResults.length))
                textFormat: Text.PlainText
                wrapMode: Text.WordWrap
                color: Ui.palette.secondaryText
                Accessible.role: Accessible.AlertMessage
            }
            Button {
                objectName: "retryAnimeSearch"
                text: pane.metadata.searchError.length > 0 ? I18n.home.searchRetry : I18n.common.refresh
                enabled: !pane.metadata.searching
                onClicked: pane.metadata.searchBangumi(pane.metadata.searchKeyword, true)
            }
        }
        LoadingPlaceholder {
            objectName: "animeSearchSkeleton"
            loading: pane.metadata.searching
            hasContent: pane.metadata.searchResults.length > 0
            onContentReady: resultsReveal.restart()
        }
        ContentReveal { id: resultsReveal; target: resultRows }
        ColumnLayout {
            id: resultRows
            Layout.fillWidth: true
            Repeater {
                id: results
                model: pane.metadata.searchResults
                delegate: ItemDelegate {
                    required property var modelData
                    required property int index
                    objectName: "animeSearchResult" + index
                    Layout.fillWidth: true
                    Accessible.name: modelData.title + " " + modelData.originalTitle + " " + modelData.airDate
                    onClicked: pane.detailsRequested(modelData)
                    contentItem: RowLayout {
                        spacing: 12
                        CachedCoverImage {
                            Layout.preferredWidth: 48
                            Layout.preferredHeight: 64
                            cacheService: pane.metadata.coverCache
                            remoteSource: modelData.cover
                            sourceSize.width: 96
                            sourceSize.height: 128
                            fillMode: Image.PreserveAspectFit
                            asynchronous: true
                        }
                        ColumnLayout {
                            Layout.fillWidth: true
                            Layout.minimumWidth: 0
                            spacing: 4
                            Label {
                                Layout.fillWidth: true
                                text: modelData.title
                                textFormat: Text.PlainText
                                font.weight: Font.DemiBold
                                wrapMode: Text.WordWrap
                                maximumLineCount: 2
                                elide: Text.ElideRight
                            }
                            Label {
                                Layout.fillWidth: true
                                text: modelData.originalTitle
                                visible: text.length > 0 && text !== modelData.title
                                textFormat: Text.PlainText
                                wrapMode: Text.WordWrap
                                maximumLineCount: 2
                                elide: Text.ElideRight
                                color: Ui.palette.secondaryText
                            }
                            Label {
                                Layout.fillWidth: true
                                text: [modelData.airDate, modelData.score ? I18n.home.ratingPrefix + modelData.score : ""].filter(Boolean).join(" · ")
                                textFormat: Text.PlainText
                                wrapMode: Text.WordWrap
                                color: Ui.palette.secondaryText
                                visible: text.length > 0
                            }
                        }
                    }
                }
            }
        }
        Label {
            Layout.fillWidth: true
            visible: !pane.metadata.searching && pane.metadata.searchError.length === 0 && pane.metadata.searchTotal > 20
            text: I18n.home.searchLimit
            wrapMode: Text.WordWrap
            color: Ui.palette.secondaryText
        }
    }
}
