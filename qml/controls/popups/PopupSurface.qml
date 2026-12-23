import QtQuick
import "../../theme"

Rectangle {
    id: surface
    objectName: "popupSurface"
    implicitWidth: 200
    implicitHeight: 30
    radius: Ui.layout.overlayRadius
    property bool watchingTheme: false
    property real chromaLimit: 0
    property Item anchorItem: null
    property real fullHeight: height
    property real revealTop: 0
    readonly property bool effectsAvailable: !Ui.highContrast && GraphicsInfo.api !== GraphicsInfo.Software
        && GraphicsInfo.api !== GraphicsInfo.Unknown && GraphicsInfo.api !== GraphicsInfo.Null
    readonly property Item backdrop: visible && effectsAvailable && Ui.transparencyEnabled && !Ui.embeddedVideoActive
        && anchorItem && Window.window && anchorItem.Window.window === Window.window ? Ui.popup.source(anchorItem) : null
    readonly property bool materialActive: materialLoader.active
    color: watchingTheme ? Ui.palette.playbackPopup : Ui.popup.surface
    border.width: Ui.highContrast ? 2 : 1
    border.color: Ui.highContrast ? Ui.colors.windowText : watchingTheme ? Ui.popup.flyoutStrokeDark : Ui.popup.flyoutStroke
    property bool shadowEnabled: effectsAvailable
    Loader {
        objectName: "popupShadowLoader"
        z: -1
        anchors.fill: parent
        active: surface.visible && surface.shadowEnabled && surface.effectsAvailable
        sourceComponent: PopupShadow { radius: surface.radius }
    }
    Loader {
        id: materialLoader
        anchors.fill: parent
        anchors.margins: surface.border.width
        active: surface.backdrop !== null && surface.width > 2 && surface.fullHeight > 2
        sourceComponent: PopupMaterial {
            chromaLimit: surface.chromaLimit
            backdrop: surface.backdrop
            radius: surface.radius - surface.border.width
            fullHeight: Math.max(1, surface.fullHeight - 2 * surface.border.width)
            revealTop: surface.revealTop
            watchingTheme: surface.watchingTheme
        }
    }
    Connections {
        target: surface.parent
        function onXChanged() { if (materialLoader.item) Qt.callLater(materialLoader.item.locate) }
        function onYChanged() { if (materialLoader.item) Qt.callLater(materialLoader.item.locate) }
    }
}
