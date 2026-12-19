import QtQuick
import "../theme"
import QtQuick.Controls.FluentWinUI3
import QtQuick.Layouts
import "../i18n"

SettingsSection {
    id: page
    required property QtObject backend
    readonly property var values: backend.settings.values
    title: I18n.settings.onlineSection
    Layout.fillWidth: true

    SettingsRow {
        title: I18n.settings.onlineServersTitle
        description: page.values.danmakuServers && page.values.danmakuServers.length > 0
                     ? I18n.format(I18n.settings.onlineServersDescFormat, page.values.danmakuServers.length, page.values.danmakuServers[0])
                     : I18n.settings.onlineServersEmptyDesc

        Button {
            id: manageServersBtn
            objectName: "manageDanmakuServers"
            text: I18n.settings.manageServersBtn
            Accessible.name: I18n.settings.manageServersBtn
            onClicked: page.focusOnlineSettings()
        }
    }
    function focusOnlineSettings() {
        serverEditor.reload()
        serverDialog.open()
        if (serverRows.count > 0 && serverRows.itemAt(0)) {
            serverRows.itemAt(0).input.forceActiveFocus()
        } else if (addServerButton) {
            addServerButton.forceActiveFocus()
        }
    }
    readonly property var serverModel: serverEditor.model
    DanmakuServerEditor {
        id: serverEditor
        settings: page.backend.settings
        onFocusRequested: index => {
            const row = index >= 0 ? serverRows.itemAt(index) : null
            if (row) row.input.forceActiveFocus()
            else addServerButton.forceActiveFocus()
        }
        onSyncRequested: {
            for (let i = 0; i < serverRows.count; ++i) {
                const row = serverRows.itemAt(i)
                if (row && row.input && i < page.serverModel.count && page.serverModel.get(i).address !== row.input.text)
                    page.serverModel.setProperty(i, "address", row.input.text)
            }
        }
    }
    Connections {
        target: page
        function onVisibleChanged() {
            if (!page.visible && serverDialog.visible)
                serverDialog.close()
        }
    }

    Dialog {
        id: serverDialog
        objectName: "danmakuServerDialog"
        popupType: Ui.embeddedVideoActive ? Popup.Window : Popup.Item
        parent: Overlay.overlay
        anchors.centerIn: parent
        modal: true
        width: Overlay.overlay ? Math.min(Overlay.overlay.width - 32, 540) : 540
        height: Overlay.overlay ? Math.min(implicitHeight, Math.max(0, Overlay.overlay.height - 2 * Ui.scrollGap)) : implicitHeight
        title: I18n.settings.serverDialogTitle
        leftPadding: Ui.scrollInset(serverVerticalBar.implicitWidth, padding)
        rightPadding: leftPadding
        closePolicy: Popup.CloseOnEscape
        standardButtons: Dialog.NoButton
        onRejected: serverEditor.reload()
        onClosed: if (!serverDialog.visible) serverEditor.reload()

        footer: DialogButtonBox {
            alignment: Qt.AlignRight
            Button {
                id: saveServerBtn
                objectName: "saveServersBtn"
                text: I18n.common.save
                enabled: serverEditor.isDirty
                highlighted: serverEditor.isDirty
                onClicked: {
                    if (serverEditor.save()) {
                        serverDialog.close()
                    }
                }
            }
            Button {
                id: cancelServerBtn
                objectName: "cancelServersBtn"
                text: I18n.common.cancel
                onClicked: {
                    serverEditor.reload()
                    serverDialog.close()
                }
            }
        }
        contentItem: ColumnLayout {
            width: serverDialog.availableWidth
            implicitWidth: Math.max(380, Math.min((Overlay.overlay ? Overlay.overlay.width : page.width) - 64, 508))
            spacing: 12

            Label {
                text: I18n.settings.onlineDesc
                color: Ui.secondaryText
                font.pixelSize: Ui.captionSize
                wrapMode: Text.WordWrap
                Layout.fillWidth: true
            }

            ScrollView {
                id: serverScroll
                objectName: "serverScrollView"
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.minimumHeight: 0
                Layout.maximumHeight: 280
                contentWidth: availableWidth
                clip: true
                ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
                padding: 0
                ScrollBar.vertical: AppScrollBar {
                    id: serverVerticalBar
                    objectName: "serverVerticalScrollBar"
                    viewport: serverScroll
                    scrollTarget: serverScroll.contentItem
                    wheelRegion: serverDialog.contentItem.parent
                    wheelTop: serverDialog.contentItem.y + serverScroll.y
                    wheelBottom: wheelTop + serverScroll.height
                    // Keep the bar outside the content ColumnLayout and its viewport.
                    parent: serverDialog.contentItem.parent
                    y: serverDialog.contentItem.y + serverScroll.y
                    Accessible.name: I18n.common.optionsScrollBarAccessible
                }

                ColumnLayout {
                    width: serverScroll.availableWidth
                    spacing: 8

                    Control {
                        visible: serverModel.count === 0
                        Layout.fillWidth: true
                        width: parent.width
                        leftPadding: 16
                        rightPadding: 16
                        topPadding: 16
                        bottomPadding: 16

                        background: Rectangle {
                            radius: Ui.cardRadius
                            color: Ui.dark ? Qt.rgba(1, 1, 1, 0.03) : Qt.rgba(0, 0, 0, 0.02)
                            border.width: 1
                            border.color: Ui.cardBorder
                        }

                        contentItem: ColumnLayout {
                            spacing: 4
                            Label {
                                text: I18n.settings.serverEmptyPlaceholderTitle
                                color: Ui.textColor
                                font.weight: Font.DemiBold
                                horizontalAlignment: Text.AlignHCenter
                                Layout.fillWidth: true
                            }
                            Label {
                                text: I18n.settings.serverEmptyPlaceholderDesc
                                color: Ui.secondaryText
                                font.pixelSize: Ui.captionSize
                                horizontalAlignment: Text.AlignHCenter
                                Layout.fillWidth: true
                            }
                        }
                    }

                    Repeater {
                        id: serverRows
                        model: serverModel
                        delegate: Control {
                            id: serverRow
                            required property int index
                            required property string address
                            required property string issue
                            property alias input: serverInput

                            Layout.fillWidth: true
                            width: parent.width
                            leftPadding: 12
                            rightPadding: 12
                            topPadding: 10
                            bottomPadding: 10

                            background: Rectangle {
                                radius: Ui.cardRadius
                                color: Ui.dark ? Qt.rgba(1, 1, 1, 0.04) : Qt.rgba(0, 0, 0, 0.02)
                                border.width: 1
                                border.color: serverRow.issue.length > 0 ? (Ui.dark ? "#FF99A4" : "#C42B1C") : Ui.cardBorder
                            }

                            contentItem: ColumnLayout {
                                spacing: 6

                                RowLayout {
                                    Layout.fillWidth: true
                                    width: parent.width
                                    spacing: 8

                                    TextField {
                                        id: serverInput
                                        objectName: serverRow.index === 0 ? "danmakuServerInput" : "danmakuServerInput" + serverRow.index
                                        Layout.fillWidth: true
                                        text: serverRow.address
                                        maximumLength: 4096
                                        placeholderText: I18n.settings.serverPlaceholder
                                        Accessible.name: I18n.format(I18n.settings.serverAccessibleFormat, serverRow.index + 1)
                                        onTextEdited: serverEditor.edit(serverRow.index, text)
                                        onEditingFinished: serverEditor.edit(serverRow.index, text)
                                    }

                                    RowLayout {
                                        spacing: 4

                                        Button {
                                            id: upBtn
                                            objectName: "serverUp" + serverRow.index
                                            enabled: serverRow.index > 0
                                            icon.source: Ui.icon("chevron-up")
                                            icon.width: 22
                                            icon.height: 22
                                            leftPadding: 4
                                            rightPadding: 4
                                            topPadding: 4
                                            bottomPadding: 4
                                            Layout.preferredWidth: 32
                                            Layout.preferredHeight: 32
                                            display: AbstractButton.IconOnly
                                            ToolTip.visible: hovered
                                            ToolTip.text: I18n.format(I18n.settings.moveUpAccessibleFormat, serverRow.index + 1)
                                            Accessible.name: I18n.format(I18n.settings.moveUpAccessibleFormat, serverRow.index + 1)
                                            onClicked: serverEditor.move(serverRow.index, serverRow.index - 1)
                                        }

                                        Button {
                                            id: downBtn
                                            objectName: "serverDown" + serverRow.index
                                            enabled: serverRow.index < serverModel.count - 1
                                            icon.source: Ui.icon("chevron-down")
                                            icon.width: 22
                                            icon.height: 22
                                            leftPadding: 4
                                            rightPadding: 4
                                            topPadding: 4
                                            bottomPadding: 4
                                            Layout.preferredWidth: 32
                                            Layout.preferredHeight: 32
                                            display: AbstractButton.IconOnly
                                            ToolTip.visible: hovered
                                            ToolTip.text: I18n.format(I18n.settings.moveDownAccessibleFormat, serverRow.index + 1)
                                            Accessible.name: I18n.format(I18n.settings.moveDownAccessibleFormat, serverRow.index + 1)
                                            onClicked: serverEditor.move(serverRow.index, serverRow.index + 1)
                                        }

                                        Button {
                                            id: removeBtn
                                            objectName: "serverRemove" + serverRow.index
                                            icon.source: Ui.icon("delete")
                                            icon.width: 20
                                            icon.height: 20
                                            leftPadding: 4
                                            rightPadding: 4
                                            topPadding: 4
                                            bottomPadding: 4
                                            Layout.preferredWidth: 32
                                            Layout.preferredHeight: 32
                                            display: AbstractButton.IconOnly
                                            ToolTip.visible: hovered
                                            ToolTip.text: I18n.format(I18n.settings.removeAccessibleFormat, serverRow.index + 1)
                                            Accessible.name: I18n.format(I18n.settings.removeAccessibleFormat, serverRow.index + 1)
                                            onClicked: serverEditor.remove(serverRow.index)
                                        }
                                    }
                                }

                                Label {
                                    visible: text.length > 0
                                    text: serverRow.issue
                                    color: Ui.dark ? "#FF99A4" : "#C42B1C"
                                    font.pixelSize: Ui.captionSize
                                    Layout.fillWidth: true
                                    wrapMode: Text.WordWrap
                                }
                            }
                        }
                    }

                }
            }

            Button {
                id: addServerButton
                objectName: "addDanmakuServer"
                text: I18n.settings.addServerBtn
                Layout.topMargin: 2
                Layout.leftMargin: 2
                onClicked: serverEditor.add()
            }

            Label {
                text: I18n.settings.onlineBottomHint
                color: Ui.secondaryText
                font.pixelSize: Ui.captionSize
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
            }
        }
    }
}
