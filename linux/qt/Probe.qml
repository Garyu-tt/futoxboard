// FutoXBoard research harness, not the original keyboard layout.
// See LICENSE.md. Synthetic input only in automated tests.
import QtQuick
import QtQuick.Window

Window {
    id: root
    width: 360; height: 440; visible: true
    title: "FutoXBoard Linux research probe"
    color: "#20242b"
    property bool activeSession: false
    property bool sensitive: false
    function activate(secret) {
        input.text = ""
        sensitive = secret
        activeSession = true
        input.forceActiveFocus()
    }
    function deactivate() {
        activeSession = false
        input.text = ""
        sensitive = false
    }
    function commit(value) {
        if (!activeSession) return false
        let start = input.selectionStart
        let end = input.selectionEnd
        if (start !== end) input.remove(start,end)
        input.insert(input.cursorPosition,value)
        return true
    }
    function backspace() {
        if (!activeSession) return
        if (input.selectionStart !== input.selectionEnd) {
            input.remove(input.selectionStart,input.selectionEnd)
        } else if (input.cursorPosition > 0) {
            let end = input.cursorPosition
            input.remove(probeEngine.previousBoundary(input.text,end),end)
        }
    }
    function score() {
        return probeEngine.lookup(input.text,activeSession,sensitive)
    }
    function runProbe() {
        if (commit("blocked")) return false
        activate(false)
        commit("привіт")
        if (input.text !== "привіт" || score() < 0) return false
        input.select(0,input.length)
        commit("hello")
        if (input.text !== "hello" || score() < 0) return false
        input.cursorPosition = 2
        backspace()
        if (input.text !== "hllo") return false
        input.selectAll()
        commit("a\u0301")
        backspace()
        if (input.text !== "") return false
        commit("🙂")
        backspace()
        if (input.text !== "") return false
        deactivate()
        if (input.text !== "" || score() !== -1 || commit("blocked")) return false
        activate(true)
        commit("hello")
        if (score() !== -1) return false
        deactivate()
        return input.text === ""
    }
    Column {
        anchors.fill: parent; anchors.margins: 16; spacing: 12
        Text { text: "FutoXBoard • Qt integration probe"; color: "white"; font.pixelSize: 18 }
        Text { text: "Local synthetic dictionary, not a system IME"; color: "#bfc8d4"; font.pixelSize: 12 }
        Rectangle {
            width: parent.width; height: 52; radius: 8; color: "#343b46"
            TextInput {
                id: input
                anchors.fill: parent; anchors.margins: 10
                color: "white"; font.pixelSize: 20
                readOnly: !root.activeSession
                echoMode: root.sensitive ? TextInput.Password : TextInput.Normal
                inputMethodHints: root.sensitive ? Qt.ImhHiddenText | Qt.ImhSensitiveData | Qt.ImhNoPredictiveText : Qt.ImhNone
            }
        }
        Text { text: "Dictionary lookup: " + (root.score() >= 0 ? "match" : "unavailable / absent"); color: "white" }
        Repeater {
            model: ["Activate","Sensitive session","Deactivate","hello","привет","привіт","⌫"]
            delegate: Rectangle {
                required property string modelData
                width: parent.width; height: 36; radius: 6; color: "#475568"
                Text { anchors.centerIn: parent; text: modelData; color: "white" }
                MouseArea {
                    anchors.fill: parent
                    onClicked: {
                        if (modelData === "Activate") root.activate(false)
                        else if (modelData === "Sensitive session") root.activate(true)
                        else if (modelData === "Deactivate") root.deactivate()
                        else if (modelData === "⌫") root.backspace()
                        else root.commit(modelData)
                    }
                }
            }
        }
    }
}
