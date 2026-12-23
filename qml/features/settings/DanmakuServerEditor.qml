import QtQuick
import "../../i18n"

QtObject {
    id: editor
    required property QtObject settings
    readonly property ListModel model: ListModel { id: serverModel }
    signal syncRequested()
    signal focusRequested(int index)
    Component.onCompleted: reload()
    readonly property Connections changes: Connections {
        target: editor.settings
        function onChanged() { if (!editor.committing) editor.reload() }
    }
    property bool committing: false
    property string initialSnapshot: ""
    property int revision: 0

    function currentEncoded() {
        const list = []
        for (let i = 0; i < serverModel.count; ++i)
            list.push(serverModel.get(i).address.trim())
        return JSON.stringify(list)
    }

    readonly property bool isDirty: {
        revision
        return currentEncoded() !== initialSnapshot
    }

    function reload() {
        initialSnapshot = JSON.stringify(settings.values.danmakuServers)
        serverModel.clear()
        for (const address of settings.values.danmakuServers)
            serverModel.append({address: address, saved: address, issue: ""})
        revision++
    }

    function canonicalAddress(raw) {
        let s = raw.trim().toLowerCase()
        while (s.endsWith("/")) s = s.slice(0, -1)
        return s
    }

    function validateAddress(raw) {
        const trimmed = raw.trim()
        if (!trimmed.length)
            return I18n.settings.serverEmptyIssue
        if (trimmed.length > 4096)
            return I18n.settings.serverSaveIssue
        const lower = trimmed.toLowerCase()
        if (!lower.startsWith("http://") && !lower.startsWith("https://"))
            return I18n.settings.serverInvalidProtocolIssue
        if (trimmed.includes("?") || trimmed.includes("#") || trimmed.includes(" ") || trimmed.includes("@"))
            return I18n.settings.serverInvalidHostIssue
        const afterScheme = trimmed.substring(trimmed.indexOf("://") + 3)
        const slashPos = afterScheme.indexOf("/")
        const hostPort = (slashPos >= 0 ? afterScheme.substring(0, slashPos) : afterScheme).trim()
        if (!hostPort.length)
            return I18n.settings.serverInvalidHostIssue
        return ""
    }

    function save() {
        syncRequested()
        const seen = []
        let firstFailedIndex = -1

        for (let i = 0; i < serverModel.count; ++i) {
            const text = serverModel.get(i).address.trim()
            const err = validateAddress(text)
            if (err.length > 0) {
                serverModel.setProperty(i, "issue", err)
                if (firstFailedIndex < 0) firstFailedIndex = i
                continue
            }
            const canon = canonicalAddress(text)
            if (seen.indexOf(canon) >= 0) {
                serverModel.setProperty(i, "issue", I18n.settings.serverDuplicateIssue)
                if (firstFailedIndex < 0) firstFailedIndex = i
                continue
            }
            seen.push(canon)
            serverModel.setProperty(i, "issue", "")
        }

        if (firstFailedIndex >= 0) {
            focusRequested(firstFailedIndex)
            return false
        }

        const addresses = []
        for (let i = 0; i < serverModel.count; ++i) {
            const addr = serverModel.get(i).address.trim()
            if (addr.length) addresses.push(addr)
        }
        committing = true
        const ok = settings.setDanmakuServers(addresses)
        committing = false
        if (!ok) {
            for (let i = 0; i < serverModel.count; ++i)
                serverModel.setProperty(i, "issue", I18n.settings.serverSaveIssue)
            return false
        }
        initialSnapshot = JSON.stringify(settings.values.danmakuServers)
        reload()
        return true
    }
    function edit(index, text) {
        if (index < 0 || index >= serverModel.count) return
        serverModel.setProperty(index, "address", text)
        if (!text.trim().length) {
            serverModel.setProperty(index, "issue", I18n.settings.serverEmptyIssue)
        } else {
            serverModel.setProperty(index, "issue", "")
        }
        revision++
    }

    function move(index, destination) {
        syncRequested()
        serverModel.move(index, destination, 1)
        revision++
    }

    function remove(index) {
        if (index < 0 || index >= serverModel.count) return
        syncRequested()
        const next = Math.min(index, serverModel.count - 2)
        serverModel.remove(index)
        revision++
        focusRequested(next)
    }

    function add() {
        syncRequested()
        serverModel.append({address: "", saved: "", issue: ""})
        revision++
        Qt.callLater(() => editor.focusRequested(serverModel.count - 1))
    }
}
