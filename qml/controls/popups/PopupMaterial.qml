import QtQuick
import QtQuick.Effects
import "../../theme"

// The sampled subtree is a sibling of the overlay. Capture the final area
// once per layout, even while the visible portion opens around the anchor.
Item {
    id: material
    required property Item backdrop
    required property real radius
    required property real fullHeight
    required property real revealTop
    required property bool watchingTheme
    required property real chromaLimit
    property rect sampleArea
    function locate() {
        if (!backdrop || !parent || width <= 0 || fullHeight <= 0) return
        const p = mapToItem(backdrop, 0, -revealTop)
        sampleArea = Qt.rect(p.x, p.y, width, fullHeight)
    }
    onBackdropChanged: Qt.callLater(locate)
    onWidthChanged: Qt.callLater(locate)
    onFullHeightChanged: Qt.callLater(locate)
    Component.onCompleted: Qt.callLater(locate)

    ShaderEffectSource {
        id: snapshot
        objectName: "popupSnapshot"
        width: material.width
        height: material.fullHeight
        visible: false
        sourceItem: material.sampleArea.width > 0 ? material.backdrop : null
        sourceRect: material.sampleArea
        textureSize: Qt.size(Math.max(1, Math.ceil(material.width / 2)),
                             Math.max(1, Math.ceil(material.fullHeight / 2)))
        live: false
        smooth: true
        onSourceRectChanged: scheduleUpdate()
        onSourceItemChanged: scheduleUpdate()
    }
    MultiEffect {
        id: blurred
        width: material.width
        height: material.fullHeight
        visible: false
        layer.enabled: true
        layer.smooth: true
        source: snapshot
        autoPaddingEnabled: false
        blurEnabled: true
        blurMax: Ui.popup.blurMax
        blurMultiplier: Ui.popup.blurMultiplier
        blur: 1
    }
    ShaderEffect {
        anchors.fill: parent
        readonly property bool dark: material.watchingTheme || Ui.dark
        property var source: blurred
        property vector4d viewport: Qt.vector4d(width, height, material.revealTop, material.fullHeight)
        property real cornerRadius: material.radius
        property real chromaLimit: material.chromaLimit
        property color baseColor: material.watchingTheme ? Ui.palette.playbackPopup : Ui.palette.solidSurface
        property color tint: material.watchingTheme ? Ui.palette.playbackPopup : Ui.popup.tint
        property real luminosityOpacity: dark ? Ui.popup.darkLuminosityOpacity : Ui.popup.lightLuminosityOpacity
        property real tintOpacity: dark ? Ui.popup.darkTintOpacity : Ui.popup.lightTintOpacity
        fragmentShader: "qrc:/shaders/popup.frag.qsb"
    }
}
