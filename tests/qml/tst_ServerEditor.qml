import QtQuick
import QtTest
import "../../qml/features/settings"

TestCase {
    name: "ServerEditor"
    QtObject {
        id: store
        property var values: ({danmakuServers: ["https://one.test", "https://two.test"]})
        property bool fail: false
        signal changed()
        function setDanmakuServers(addresses) {
            if (fail) return false
            values = {danmakuServers: addresses}
            changed()
            return true
        }
    }
    DanmakuServerEditor { id: editor; settings: store }
    SignalSpy { id: focus; target: editor; signalName: "focusRequested" }
    function test_validateReorderAndRetry() {
        compare(editor.model.count, 2)
        verify(!editor.isDirty)
        editor.edit(1, "https://ONE.test/")
        verify(editor.isDirty)
        verify(!editor.save())
        compare(focus.signalArguments[0][0], 1)
        verify(editor.model.get(1).issue.length > 0)
        compare(store.values.danmakuServers[1], "https://two.test")
        editor.reload()
        editor.move(0, 1)
        editor.remove(1)
        editor.add()
        verify(!editor.save())
        editor.edit(1, "https://three.test")
        store.fail = true
        verify(!editor.save())
        verify(editor.isDirty)
        store.fail = false
        verify(editor.save())
        compare(store.values.danmakuServers, ["https://two.test", "https://three.test"])
        verify(!editor.isDirty)
    }
}
