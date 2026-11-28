// FutoXBoard non-commercial research port; see LICENSE.md.
// No system input, networking, text collection or payment replacement.
import QtQuick
import QtQuick.Window

Window {
    id: root
    width: 410; height: 390; visible: true
    title: "FutoXBoard • layout research"
    color: "#20242b"
    property string locale: "uk"
    property var current: previewLayouts[locale]
    property string localText: ""
    function selectLocale(value) {
        if (!previewLayouts[value]) return false
        locale = value
        localText = ""
        return true
    }
    function selectKey(key) {
        if (!key.enabled || !key.text) return false
        localText += key.text
        return true
    }
    function runProbe() {
        for (let lang of ["en_US", "ru", "uk", "lt"]) {
            if (!selectLocale(lang) || !current.rows.length) return false
            let k = current.rows.find(r => r.kind === "letters").keys.find(k => k.enabled)
            if (!k || !selectKey(k) || localText !== k.text) return false
        }
        selectLocale("uk")
        let yi = null
        for (let row of current.rows) {
            for (let key of row.keys) {
                if (key.text === "ї") yi = key
            }
        }
        if (!yi || !selectKey(yi) || localText !== "ї") return false
        return !selectKey({enabled:false,text:"blocked"}) && localText === "ї"
    }
    Column {
        anchors.fill: parent; anchors.margins: 8; spacing: 6
        Text { text: "Layout preview • " + root.current.name; color: "white"; font.pixelSize: 17 }
        Row {
            spacing: 5
            Repeater {
                model: ["en_US","ru","uk","lt"]
                Rectangle {
                    required property string modelData
                    width: 75; height: 32; radius: 6
                    color: root.locale === modelData ? "#53799e" : "#39434e"
                    Text { anchors.centerIn: parent; text: modelData; color: "white" }
                    MouseArea { anchors.fill: parent; onClicked: root.selectLocale(modelData) }
                }
            }
        }
        Rectangle {
            width: parent.width; height: 48; radius: 8; color: "#343b46"
            Text { anchors.fill: parent; anchors.margins: 8; color: "white"; text: root.localText; elide: Text.ElideLeft; verticalAlignment: Text.AlignVCenter }
        }
        Repeater {
            model: root.current.rows
            Row {
                required property var modelData
                id: keyRow
                width: parent.width; spacing: 3
                Repeater {
                    model: keyRow.modelData.keys
                    Rectangle {
                        required property var modelData
                        width: (keyRow.width - (keyRow.modelData.keys.length - 1) * keyRow.spacing) / keyRow.modelData.keys.length
                        height: 46; radius: 5
                        color: modelData.enabled ? "#48576a" : "#30343b"
                        Text { anchors.centerIn: parent; text: modelData.label; color: modelData.enabled ? "white" : "#9099a4"; font.pixelSize: 15 }
                        Text { anchors.right: parent.right; anchors.top: parent.top; anchors.margins: 2; text: modelData.more.length ? "·" : ""; color: "white" }
                        MouseArea { anchors.fill: parent; enabled: modelData.enabled; onClicked: root.selectKey(modelData) }
                    }
                }
            }
        }
        Text { text: "Disabled: system actions, shift and long-press."; color: "#bbc3ce"; font.pixelSize: 11 }
    }
}
