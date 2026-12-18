import QtQuick
import QtQuick.Controls.FluentWinUI3
import QtQuick.Layouts
import "../theme"
import "../i18n"

Rectangle {
    id: seekPopup
    required property QtObject backend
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
    radius: 8
    color: Ui.dark ? "#262626" : "#FFFFFF"
    border.width: 1
    border.color: Ui.cardBorder
    onVisibleChanged: if (!visible) seekSlider.pendingSeek = false
    ColumnLayout {
        id: seekContent
        anchors.fill: parent
        anchors.margins: 10
        spacing: 4
        Label {
            Layout.fillWidth: true
            text: seekPopup.formatTime(seekSlider.pendingSeek ? seekSlider.value : seekPopup.backend.position)
                + " / " + seekPopup.formatTime(seekPopup.backend.duration)
            font.pixelSize: Ui.captionSize
            color: Ui.textColor
            elide: Text.ElideRight
        }
        Slider {
            id: seekSlider
            objectName: "toolbarSeekSlider"
            Layout.fillWidth: true
            from: 0
            to: Math.max(1, seekPopup.backend.duration)
            property bool pendingSeek: false
            property real draftValue: value
            Binding on value { value: seekPopup.backend.position; when: !seekSlider.pressed && !seekSlider.pendingSeek }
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
