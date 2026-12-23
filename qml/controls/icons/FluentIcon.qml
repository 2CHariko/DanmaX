import QtQuick
import QtQuick.Effects
import "../../theme"

// Rasterize the SVG at the physical display size, including after a DPI change.
Item {
    id: glyph
    property url source
    property alias fillMode: image.fillMode
    property color contrastColor: Ui.colors.windowText
    readonly property bool useMask: Ui.highContrast && GraphicsInfo.api !== GraphicsInfo.Software
    Accessible.ignored: true

    Image {
        id: image
        anchors.fill: parent
        visible: !glyph.useMask
        layer.enabled: glyph.useMask
        source: {
            if (!Ui.highContrast || glyph.useMask || !glyph.source.toString())
                return glyph.source
            // The software renderer cannot run mask shaders.
            const c = glyph.contrastColor
            const light = c.r * 0.213 + c.g * 0.715 + c.b * 0.072 > 0.5
            return glyph.source.toString().replace(/(-dark)?\.svg$/, light ? "-dark.svg" : ".svg")
        }
        sourceSize.width: Math.ceil(width * Screen.devicePixelRatio)
        sourceSize.height: Math.ceil(height * Screen.devicePixelRatio)
        fillMode: Image.PreserveAspectFit
    }

    Loader {
        anchors.fill: parent
        active: glyph.useMask && image.status === Image.Ready
        sourceComponent: Rectangle {
            color: glyph.contrastColor
            layer.enabled: true
            layer.effect: MultiEffect {
                maskEnabled: true
                maskSource: image
            }
        }
    }
}
