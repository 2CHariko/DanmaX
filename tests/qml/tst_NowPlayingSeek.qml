import QtQuick
import QtTest
import "../../qml/features/playback"

Item {
    width: 640
    height: 100

    QtObject {
        id: playback
        property bool canSeek: true
        property double duration: 120
        property double seekPreviewPosition: 10
        property int contextId: 1
        signal seek(real position)
    }

    NowPlayingSeekRow {
        id: row
        width: parent.width
        anchors.verticalCenter: parent.verticalCenter
        player: playback
        watchingTheme: false
        formatTime: value => Math.floor(value).toString()
    }

    TestCase {
        name: "NowPlayingSeek"
        when: windowShown
        SignalSpy { id: seeks; target: playback; signalName: "seek" }
        function init() {
            playback.canSeek = true
            playback.seekPreviewPosition = 10
            seeks.clear()
        }
        function test_draft_data() {
            return [{tag: "release"}, {tag: "newTask"}, {tag: "newWindow"}, {tag: "releaseThenReparent"}, {tag: "disabled"}]
        }
        function test_draft(data) {
            const slider = findChild(row, "nowPlayingSeek")
            verify(slider)
            const y = slider.height / 2
            mousePress(slider, slider.width * 0.2, y)
            mouseMove(slider, slider.width * 0.55, y)
            verify(row.pressed)
            compare(seeks.count, 0)
            playback.seekPreviewPosition = 15
            if (data.tag === "newTask") playback.contextId++
            if (data.tag === "newWindow") row.cancelDraft()
            if (data.tag === "disabled") playback.canSeek = false
            mouseMove(slider, slider.width * 0.75, y)
            mouseRelease(slider, slider.width * 0.75, y)
            verify(!row.pressed)
            if (data.tag === "releaseThenReparent") row.cancelDraft()
            tryCompare(slider, "pendingCommit", false)
            compare(seeks.count, data.tag === "release" ? 1 : 0)
            if (data.tag === "release") verify(seeks.signalArguments[0][0] > 80)
            tryCompare(slider, "value", playback.seekPreviewPosition)
        }
    }
}
