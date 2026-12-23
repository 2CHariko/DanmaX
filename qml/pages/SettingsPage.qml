import QtQuick
import QtQuick.Controls.FluentWinUI3
import QtQuick.Layouts
import QtQuick.Dialogs
import "../controls/cards"
import "../controls/layout"
import "../controls/popups"
import "../features/players"
import "../features/settings"
import "../i18n"

PageFrame {
    id: page
    required property QtObject settings
    required property QtObject players
    required property QtObject metadata
    required property var screens
    required property var fontFamilies
    property QtObject backdrop: null
    readonly property var values: page.settings.values
    title: I18n.settings.title
    description: I18n.settings.description
    function focusOnlineSettings() { servers.focusOnlineSettings() }
    function put(key, value) { page.settings.setValue(key, value) }

    ExternalPlayerPane { store: page.players; Layout.fillWidth: true }

    SettingsSection {
        title: I18n.settings.appearanceSection; Layout.fillWidth: true
        SettingsRow {
            title: I18n.settings.themeTitle
            AppComboBox {
                objectName: "settingsThemeChoice"
                model: I18n.settings.themeOptions
                currentIndex: ["system","light","dark"].indexOf(page.values.theme)
                implicitWidth: 160
                Accessible.name: I18n.settings.themeAccessible
                onActivated: page.put("theme", ["system","light","dark"][currentIndex])
            }
        }
        SettingsRow {
            title: I18n.settings.backdropTitle
            description: page.backdrop && page.backdrop.fallbackReason.length > 0 ? page.backdrop.fallbackReason : I18n.settings.backdropDefaultDesc
            Switch { objectName: "micaSwitch"; checked: page.values.micaEnabled; Accessible.name: I18n.settings.backdropAccessible; onToggled: page.put("micaEnabled", checked) }
        }
    }

    SettingsSection {
        title: I18n.settings.homeSection; Layout.fillWidth: true
        SettingsRow {
            title: I18n.settings.homeShowChineseAnimeTitle
            description: I18n.settings.homeShowChineseAnimeDesc
            Switch {
                objectName: "homeShowChineseAnimeSwitch"
                checked: page.values.homeShowChineseAnime
                Accessible.name: I18n.settings.homeShowChineseAnimeTitle
                onToggled: page.put("homeShowChineseAnime", checked)
            }
        }
    }

    SettingsSection {
        title: I18n.settings.styleSection; Layout.fillWidth: true
        SettingsRow {
            title: I18n.settings.fontFamilyTitle
            description: I18n.settings.fontFamilyDesc
            FontSelector { families: page.fontFamilies; family: page.values.fontFamily; onFamilySelected: function(name) { page.put("fontFamily", name) } }
        }
        SettingsRow {
            title: I18n.settings.fontSizeTitle
            description: I18n.settings.fontSizeDesc
            SpinBox { from: 10; to: 72; value: page.values.fontSize; editable: true; Accessible.name: I18n.settings.fontSizeAccessible; onValueModified: page.put("fontSize", value) }
        }
        SettingsRow {
            title: I18n.settings.strokeWidthTitle
            SpinBox { from: 0; to: 6; value: page.values.strokeWidth; editable: true; Accessible.name: I18n.settings.strokeWidthAccessible; onValueModified: page.put("strokeWidth", value) }
        }
        SettingsRow {
            title: I18n.settings.opacityTitle
            SpinBox { from: 5; to: 100; value: Math.round(page.values.opacity * 100); editable: true; Accessible.name: I18n.settings.opacityAccessible; onValueModified: page.put("opacity", value / 100) }
        }
        SettingsRow {
            title: I18n.settings.chineseConversionTitle
            description: I18n.settings.chineseConversionDesc
            AppComboBox {
                model: I18n.settings.chineseConversionOptions
                currentIndex: Math.max(0, ["off", "simplified", "traditional"].indexOf(page.values.chineseConversion))
                implicitWidth: 160
                Accessible.name: I18n.settings.chineseConversionAccessible
                onActivated: page.put("chineseConversion", ["off", "simplified", "traditional"][currentIndex])
            }
        }
    }

    SettingsSection {
        title: I18n.settings.playbackSection; Layout.fillWidth: true
        Repeater {
            model: [
                {key: "speed", title: I18n.settings.speedTitle, acc: I18n.settings.speedAccessible, min: 30, max: 1500},
                {key: "maxActive", title: I18n.settings.maxActiveTitle, acc: I18n.settings.maxActiveAccessible, min: 50, max: 5000},
                {key: "maxTracks", title: I18n.settings.maxTracksTitle, acc: I18n.settings.maxTracksAccessible, min: 1, max: 60}
            ]
            SettingsRow {
                required property var modelData
                title: modelData.title
                SpinBox { from: modelData.min; to: modelData.max; value: page.values[modelData.key]; editable: true; Accessible.name: modelData.acc; onValueModified: page.put(modelData.key, value) }
            }
        }
        SettingsRow { title: I18n.settings.fixedSecondsTitle; SpinBox { from: 1; to: 30; value: page.values.fixedSeconds; editable: true; Accessible.name: I18n.settings.fixedSecondsAccessible; onValueModified: page.put("fixedSeconds", value) } }
        SettingsRow { title: I18n.settings.lineSpacingTitle; SpinBox { from: 0; to: 200; value: Math.round(page.values.lineSpacing * 100); editable: true; Accessible.name: I18n.settings.lineSpacingAccessible; onValueModified: page.put("lineSpacing", value / 100) } }
        SettingsRow { title: I18n.settings.overlapTitle; description: I18n.settings.overlapDesc; Switch { checked: page.values.overlap; Accessible.name: I18n.settings.overlapAccessible; onToggled: page.put("overlap", checked) } }
    }

    SettingsSection {
        title: I18n.settings.syncSection; Layout.fillWidth: true
        SettingsRow {
            title: I18n.settings.timeOffsetTitle
            description: I18n.settings.timeOffsetDesc
            SpinBox {
                from: -1200
                to: 1200
                value: Math.round(page.values.timeOffset * 10)
                editable: true
                validator: DoubleValidator { bottom: -120.0; top: 120.0; decimals: 1; notation: DoubleValidator.StandardNotation }
                textFromValue: function(value, locale) {
                    const sec = value / 10
                    return (sec > 0 ? "+" : "") + sec.toFixed(1)
                }
                valueFromText: function(text, locale) {
                    const parsed = Number(text.trim().replace("+", ""))
                    return Number.isFinite(parsed) ? Math.round(parsed * 10) : value
                }
                Accessible.name: I18n.settings.timeOffsetAccessible
                onValueModified: page.put("timeOffset", value / 10)
            }
        }
        SettingsRow { title: I18n.settings.screenTitle; AppComboBox { model: page.screens; currentIndex: Math.min(page.values.screenIndex, count - 1); implicitWidth: 240; Accessible.name: I18n.settings.screenAccessible; onActivated: page.put("screenIndex", currentIndex) } }
        SettingsRow { title: I18n.settings.onTopTitle; AppComboBox { objectName: "onTopChoice"; model: I18n.settings.onTopOptions; currentIndex: page.values.onTop; implicitWidth: 160; Accessible.name: I18n.settings.onTopAccessible; onActivated: page.put("onTop", currentIndex) } }
        SettingsRow { title: I18n.settings.foregroundOnlyTitle; description: I18n.settings.foregroundOnlyDesc; Switch { checked: page.values.foregroundOnly; Accessible.name: I18n.settings.foregroundOnlyAccessible; onToggled: page.put("foregroundOnly", checked) } }
    }

    DanmakuServerSection { id: servers; settings: page.settings }

    SettingsSection {
        objectName: "cacheGroup"
        title: I18n.settings.cacheSection; Layout.fillWidth: true
        SettingsRow {
            title: I18n.settings.budgetModeTitle
            description: I18n.settings.budgetModeDesc
            AppComboBox { model: I18n.settings.budgetModeOptions; currentIndex: page.values.textureBudgetAuto ? 0 : 1; implicitWidth: 160; Accessible.name: I18n.settings.budgetModeAccessible; onActivated: page.put("textureBudgetAuto", currentIndex === 0) }
        }
        SettingsRow {
            title: page.values.textureBudgetAuto ? I18n.settings.limitTitleAuto : I18n.settings.limitTitleManual
            description: I18n.settings.limitDesc
            SpinBox { from: 32; to: 1024; stepSize: 32; value: page.values.textureBudgetMiB; editable: true; Accessible.name: I18n.settings.budgetMiBAccessible; onValueModified: page.put("textureBudgetMiB", value) }
        }
    }

    SettingsSection {
        objectName: "metadataCacheGroup"
        title: I18n.metadataCache.title
        Layout.fillWidth: true
        SettingsRow {
            title: I18n.metadataCache.jsonTitle
            description: I18n.format(I18n.metadataCache.usage, (page.metadata.jsonCacheBytes / 1048576).toFixed(2), 64)
        }
        SettingsRow {
            title: I18n.metadataCache.coverTitle
            description: I18n.format(I18n.metadataCache.usage, (page.metadata.coverCacheBytes / 1048576).toFixed(2), 512)
        }
        SettingsRow {
            title: I18n.metadataCache.clear
            description: page.metadata.clearingCache ? I18n.metadataCache.clearing : page.metadata.cacheError || (page.metadata.cacheCleared ? I18n.metadataCache.cleared : I18n.metadataCache.description)
            Button {
                objectName: "clearMetadataCacheCard"
                text: I18n.metadataCache.clearBtn
                enabled: !page.metadata.clearingCache
                Accessible.name: I18n.metadataCache.clear
                onClicked: page.metadata.clearMetadataCache()
            }
        }
    }

    SettingsSection {
        objectName: "diagnosticsGroup"
        title: I18n.settings.diagnosticsSection; Layout.fillWidth: true
        SettingsRow { title: I18n.settings.debugTitle; Switch { objectName: "diagnosticsDebugSwitch"; checked: page.values.debug; Accessible.name: I18n.settings.debugAccessible; onToggled: page.put("debug", checked) } }
        SettingsRow { title: I18n.settings.debugPosTitle; AppComboBox { model: I18n.settings.debugPosOptions; currentIndex: ["top_left","top_right","bottom_left","bottom_right"].indexOf(page.values.debugPosition); implicitWidth: 160; Accessible.name: I18n.settings.debugPosAccessible; onActivated: page.put("debugPosition", ["top_left","top_right","bottom_left","bottom_right"][currentIndex]) } }
        SettingsRow { title: I18n.settings.logLevelTitle; AppComboBox { model: I18n.settings.logLevelOptions; currentIndex: I18n.settings.logLevelOptions.indexOf(page.values.logLevel); implicitWidth: 160; Accessible.name: I18n.settings.logLevelAccessible; onActivated: page.put("logLevel", currentText) } }
        SettingsRow { title: I18n.settings.logToFileTitle; description: I18n.settings.logToFileDesc; Switch { checked: page.values.logToFile; Accessible.name: I18n.settings.logToFileAccessible; onToggled: page.put("logToFile", checked) } }
    }

    SettingsSection {
        title: I18n.settings.resetSection
        Layout.fillWidth: true
        SettingsRow {
            title: I18n.settings.resetDefaultsBtn
            description: I18n.settings.resetDefaultsDesc
            Button {
                text: I18n.settings.resetBtn
                Accessible.name: I18n.settings.resetDefaultsBtn
                onClicked: resetDialog.open()
            }
        }
    }

    AppDialog {
        id: resetDialog
        objectName: "resetSettingsDialog"
        title: I18n.settings.resetDialogTitle
        standardButtons: Dialog.NoButton
        footer: DialogButtonBox {
            Button {
                objectName: "confirmResetSettings"
                text: I18n.settings.resetBtn
                highlighted: true
                DialogButtonBox.buttonRole: DialogButtonBox.AcceptRole
            }
            Button {
                objectName: "cancelResetSettings"
                text: I18n.common.cancel
                DialogButtonBox.buttonRole: DialogButtonBox.RejectRole
            }
        }
        Label { text: I18n.settings.resetDialogContent; wrapMode: Text.WordWrap }
        onAccepted: page.settings.reset()
    }
}
