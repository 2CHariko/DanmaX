import QtQuick
import QtQuick.Controls.FluentWinUI3
import QtQuick.Layouts
import "../../controls/popups"
import "../../i18n"
import "../../theme"

PopupSurface {
    id: seekPopup
    required property real duration
    required property real position
    required property real maximumWidth
    readonly property bool interactionHeld: seekSlider.pressed
    objectName: "toolbarSeekPopup"
    required property bool presentationAllowed
    required property var formatTime
    signal seekRequested(real target)
    function cancelDraft() { seekSlider.pendingSeek = false }
    visible: false
    anchors.topMargin: 4
    anchors.horizontalCenter: parent.horizontalCenter
    width: Math.min(320 * Ui.textScale, Math.max(0, seekPopup.maximumWidth - 12))
    height: seekContent.implicitHeight + 20
    shadowEnabled: false
    onVisibleChanged: if (!visible) seekSlider.pendingSeek = false
    ColumnLayout {
        id: seekContent
        anchors.fill: parent
        anchors.margins: 10
        spacing: 4
        Label {
            Layout.fillWidth: true
            text: seekPopup.formatTime(seekSlider.pendingSeek ? seekSlider.value : seekPopup.position)
                + " / " + seekPopup.formatTime(seekPopup.duration)
            font.pixelSize: Ui.layout.captionSize
            color: Ui.palette.textColor
            elide: Text.ElideRight
        }
        Slider {
            id: seekSlider
            objectName: "toolbarSeekSlider"
            Layout.fillWidth: true
            from: 0
            to: Math.max(1, seekPopup.duration)
            property bool pendingSeek: false
            property real draftValue: value
            Binding on value { value: seekPopup.position; when: !seekSlider.pressed && !seekSlider.pendingSeek }
            Accessible.name: I18n.toolbar.seekTitle
            onMoved: {
                draftValue = value
                pendingSeek = true
                if (!pressed && seekPopup.presentationAllowed && seekPopup.visible) {
                    const target = draftValue
                    pendingSeek = false
                    seekPopup.seekRequested(target)
                }
            }
            onPressedChanged: {
                if (!pressed && pendingSeek && seekPopup.presentationAllowed && seekPopup.visible) {
                    const target = draftValue
                    pendingSeek = false
                    seekPopup.seekRequested(target)
                }
            }
        }
    }
}
