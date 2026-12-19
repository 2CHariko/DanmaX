import QtQuick
import QtQuick.Controls.FluentWinUI3
import QtQuick.Layouts
import "../theme"
import "../i18n"

Flow {
    id: root
    required property QtObject backend
    required property bool pinned
    required property bool tipsEnabled
    required property var formatTime
    signal togglePin()
    signal toggleSeek()
    signal toggleOpacity()
    signal seekStandalone(real target)
    readonly property bool buttonHeld: playbackBtn.pressed || exitBtn.pressed || toggleDanmakuBtn.pressed
        || stepDecBtn.pressed || offsetResetBtn.pressed || stepIncBtn.pressed || opacityBtn.pressed
        || fontDecBtn.pressed || fontIncBtn.pressed || clearBtn.pressed || debugBtn.pressed
        || settingsBtn.pressed || pinBtn.pressed

    // An item popup is clamped into this short HWND and can cover its button.
    // Keep the official ToolTip style in a non-activating native tooltip window.
    component ToolbarTip: ToolTip {
        id: tipControl
        objectName: "toolbarTip"
        required property bool trigger
        popupType: Popup.Window
        width: implicitWidth
        contentItem: Text {
            text: tipControl.text
            font: tipControl.font
            color: tipControl.palette.toolTipText
            textFormat: Text.PlainText
            wrapMode: Text.NoWrap
        }
        visible: root.tipsEnabled && trigger
        delay: 400
        y: parent.height + 4 - topInset
    }


    component Divider: Item {
        width: 1
        height: 34
        Rectangle {
            anchors.centerIn: parent
            width: 1
            height: 18
            color: Ui.cardBorder
        }
    }

    component IconButton: Button {
        flat: true
        leftPadding: 4; rightPadding: 4; topPadding: 4; bottomPadding: 4
        implicitWidth: 34
        implicitHeight: 34
        icon.width: 18
        icon.height: 18
        display: AbstractButton.IconOnly
    }

    component IconAction: IconButton {
        property string tipText: Accessible.name
        ToolbarTip {
            trigger: parent.hovered
            text: parent.tipText
        }
    }

    objectName: "toolbarFlow"
    x: 10
    y: 4
    width: parent.width - 20
    readonly property real naturalWidth: {
        let size = 0
        let count = 0
        for (let child of children) {
            if (child === playbackBtn && !root.backend.manualMode) continue
            size += child.implicitWidth || child.width
            count++
        }
        return size + Math.max(0, count - 1) * spacing
    }
    spacing: 2

    IconAction {
        id: playbackBtn
        objectName: "toolbarPlaybackButton"
        visible: root.backend.manualMode
        icon.source: Ui.icon(root.backend.playing ? "pause" : "play")
        Accessible.name: root.backend.completed ? I18n.toolbar.replayPlayback
            : root.backend.playing ? I18n.toolbar.pausePlayback : I18n.toolbar.resumePlayback
        onClicked: {
            if (root.backend.nowPlaying.standalone) root.backend.nowPlaying.togglePlayback()
            else root.backend.togglePause()
        }
    }
    IconAction {
        id: exitBtn
        objectName: "toolbarExitButton"
        icon.source: Ui.icon("stop")
        Accessible.name: root.backend.embeddedVideo ? I18n.nowPlaying.endEmbedded
            : root.backend.nowPlaying.ownsPlayer ? I18n.nowPlaying.endOwnedPlayer
            : root.backend.manualMode ? I18n.nowPlaying.endStandalone : I18n.nowPlaying.endSession
        onClicked: {
            if (root.backend.nowPlaying.active) root.backend.nowPlaying.endPlayback()
            else root.backend.stop()
        }
    }

    // 1. 弹幕显隐切换（微软官方 Fluent eye / eye-off 图标）
    IconAction {
        id: toggleDanmakuBtn
        checkable: true
        checked: root.backend ? root.backend.danmakuVisible : true
        icon.source: Ui.icon(checked ? "eye" : "eye-off")
        Accessible.name: I18n.toolbar.toggleDanmaku
        tipText: checked ? I18n.toolbar.danmakuShown : I18n.toolbar.danmakuHidden
        onClicked: if (root.backend) root.backend.danmakuVisible = !root.backend.danmakuVisible
    }

    Divider {}

    // 2. 时间轴微调组（官方 Fluent chevron-left / timer / chevron-right）
    RowLayout {
        spacing: 1

        Button {
            id: stepDecBtn
            objectName: "toolbarSeekBackButton"
            flat: true
            leftPadding: 2; rightPadding: 2; topPadding: 2; bottomPadding: 2
            implicitWidth: 28
            implicitHeight: 34
            icon.source: Ui.icon("chevron-left")
            icon.width: 16
            icon.height: 16
            display: AbstractButton.IconOnly
            Accessible.name: root.backend.manualMode ? I18n.toolbar.seekBack : I18n.toolbar.offsetDec
            ToolbarTip {
                trigger: parent.hovered
                text: parent.Accessible.name
            }
            onClicked: {
                if (root.backend.manualMode) root.seekStandalone(root.backend.position - 5)
                else root.backend.stepTimeOffset(-0.5)
            }
        }

        Button {
            id: offsetResetBtn
            objectName: "toolbarTimeButton"
            flat: true
            leftPadding: 6; rightPadding: 6; topPadding: 2; bottomPadding: 2
            implicitHeight: 34
            readonly property real offsetVal: root.backend && root.backend.settings.values.timeOffset ? root.backend.settings.values.timeOffset : 0.0
            icon.source: Ui.icon("timer")
            icon.width: 16
            icon.height: 16
            text: root.backend.manualMode ? root.formatTime(root.backend.position)
                : (offsetVal >= 0 ? "+" : "") + offsetVal.toFixed(1) + "s"
            display: AbstractButton.TextBesideIcon
            Accessible.name: root.backend.manualMode ? I18n.toolbar.seekTitle : I18n.toolbar.offsetReset
            ToolbarTip {
                trigger: parent.hovered
                text: parent.Accessible.name
            }
            onClicked: {
                if (root.backend.manualMode) {
                    root.toggleSeek()
                } else root.backend.settings.setValue("timeOffset", 0.0)
            }
        }

        Button {
            id: stepIncBtn
            objectName: "toolbarSeekForwardButton"
            flat: true
            leftPadding: 2; rightPadding: 2; topPadding: 2; bottomPadding: 2
            implicitWidth: 28
            implicitHeight: 34
            icon.source: Ui.icon("chevron-right")
            icon.width: 16
            icon.height: 16
            display: AbstractButton.IconOnly
            Accessible.name: root.backend.manualMode ? I18n.toolbar.seekForward : I18n.toolbar.offsetInc
            ToolbarTip {
                trigger: parent.hovered
                text: parent.Accessible.name
            }
            onClicked: {
                if (root.backend.manualMode) root.seekStandalone(root.backend.position + 5)
                else root.backend.stepTimeOffset(0.5)
            }
        }
    }

    Divider {}

    // 3. 不透明度调节（官方 Fluent 透明棋盘格图标 + 不透明度百分比）
    Button {
        id: opacityBtn
        objectName: "toolbarOpacityButton"
        flat: true
        leftPadding: 6; rightPadding: 6; topPadding: 2; bottomPadding: 2
        implicitHeight: 34
        icon.source: Ui.icon("transparency-square")
        icon.width: 16
        icon.height: 16
        text: Math.round((root.backend && root.backend.settings.values.opacity ? root.backend.settings.values.opacity : 0.85) * 100) + "%"
        display: AbstractButton.TextBesideIcon
        Accessible.name: I18n.toolbar.opacityTitle
        ToolbarTip {
            trigger: parent.hovered
            text: I18n.toolbar.opacityTitle
        }
        onClicked: {
            root.toggleOpacity()
        }
    }

    Divider {}

    // 4. 字号微调组（A- / 数值 / A+）
    RowLayout {
        spacing: 1

        Button {
            id: fontDecBtn
            flat: true
            leftPadding: 2; rightPadding: 2; topPadding: 2; bottomPadding: 2
            implicitWidth: 26
            implicitHeight: 34
            text: "A-"
            font.pixelSize: 12
            font.bold: true
            Accessible.name: I18n.toolbar.fontSizeDec
            ToolbarTip {
                trigger: parent.hovered
                text: I18n.toolbar.fontSizeDec
            }
            onClicked: if (root.backend) root.backend.stepFontSize(-2)
        }

        Label {
            text: (root.backend && root.backend.settings.values.fontSize ? root.backend.settings.values.fontSize : 24)
            font.pixelSize: Ui.captionSize
            font.bold: true
            color: Ui.textColor
            Layout.alignment: Qt.AlignVCenter
            Layout.preferredWidth: Math.max(20, implicitWidth)
            horizontalAlignment: Text.AlignHCenter
            Accessible.name: I18n.format(I18n.toolbar.fontSizeValueAccessibleFormat, text)
            ToolbarTip {
                trigger: fontMouse.containsMouse
                text: I18n.toolbar.fontSizeTitle
            }
            MouseArea {
                id: fontMouse
                anchors.fill: parent
                hoverEnabled: true
            }
        }

        Button {
            id: fontIncBtn
            flat: true
            leftPadding: 2; rightPadding: 2; topPadding: 2; bottomPadding: 2
            implicitWidth: 26
            implicitHeight: 34
            text: "A+"
            font.pixelSize: 12
            font.bold: true
            Accessible.name: I18n.toolbar.fontSizeInc
            ToolbarTip {
                trigger: parent.hovered
                text: I18n.toolbar.fontSizeInc
            }
            onClicked: if (root.backend) root.backend.stepFontSize(2)
        }
    }

    Divider {}

    // 5. 一键清屏（官方 Fluent delete 图标）
    IconAction {
        id: clearBtn
        icon.source: Ui.icon("delete")
        Accessible.name: I18n.toolbar.clearActive
        onClicked: if (root.backend) root.backend.clearActiveDanmaku()
    }

    // 6. 性能/HUD 调试指标开关（官方 Fluent info 图标）
    IconAction {
        id: debugBtn
        checkable: true
        checked: root.backend && root.backend.settings.values.debug ? true : false
        icon.source: Ui.icon("info")
        Accessible.name: I18n.toolbar.toggleDebug
        onClicked: {
            if (root.backend) {
                var next = !root.backend.settings.values.debug
                root.backend.settings.setValue("debug", next)
            }
        }
    }

    // 7. 打开主控制面板（官方 Fluent settings 图标）
    IconAction {
        id: settingsBtn
        icon.source: Ui.icon("settings")
        Accessible.name: I18n.toolbar.openMainWindow
        onClicked: if (root.backend) root.backend.showMainWindow()
    }

    Divider {}

    // 8. 图钉固定常驻（官方 Fluent pin / pin-off 图标）
    IconButton {
        id: pinBtn
        objectName: "toolbarPinButton"
        checkable: true
        checked: root.pinned
        icon.source: Ui.icon(root.pinned ? "pin" : "pin-off")
        Accessible.name: root.pinned ? I18n.toolbar.unpinToolbar : I18n.toolbar.pinToolbar
        ToolbarTip {
            objectName: "toolbarPinTooltip"
            trigger: parent.hovered
            text: parent.Accessible.name
        }
        onClicked: root.togglePin()
    }
}
