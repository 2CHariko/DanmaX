import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.FluentWinUI3
import "../controls/feedback"
import "../i18n"
import "../theme"

Control {
    id: errorBanner
    objectName: "errorBanner"
    required property string error
    required property string mediaError
    required property QtObject settings
    required property bool watching
    signal dismissed()
    readonly property bool general: error.length > 0 && error !== mediaError
    readonly property string message: general ? error : settings.error
    visible: message.length > 0
    Layout.fillWidth: true
    horizontalPadding: Ui.layout.cardPaddingX
    verticalPadding: 8
    background: InfoBarSurface { critical: true; watching: errorBanner.watching }
    contentItem: RowLayout {
        spacing: Ui.layout.cardPaddingX
        Label {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            color: errorBanner.watching ? Ui.palette.playbackText : Ui.palette.textColor
            textFormat: Text.PlainText
            text: errorBanner.message
            Accessible.role: Accessible.AlertMessage
            Accessible.name: I18n.common.errorPrefix + text
        }
        Button {
            objectName: "errorBannerAction"
            text: errorBanner.general || errorBanner.settings.inputRejected ? I18n.common.close
                : errorBanner.settings.backupRequired ? I18n.common.backupAndSave : I18n.common.retrySave
            onClicked: {
                if (errorBanner.general) errorBanner.dismissed()
                else if (errorBanner.settings.inputRejected) errorBanner.settings.dismissInputError()
                else errorBanner.settings.retrySave()
            }
        }
    }
}
