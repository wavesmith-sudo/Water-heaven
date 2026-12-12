import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import "Theme.js" as T

Item {
    id: page
    property var currentService: null
    property string text: ""
    property bool loading: false

    function sources() {
        var out = []
        for (var i = 0; i < services.services.length; ++i) {
            var s = services.services[i]
            if (s.hasLogs()) out.push({label: s.name + " (service log)", svc: s, file: ""})
        }
        if (jellyfin.connected)
            for (var j = 0; j < jellyfin.logFiles.length; ++j)
                out.push({label: "Jellyfin  ·  " + jellyfin.logFiles[j].name, svc: null, file: jellyfin.logFiles[j].name})
        return out
    }

    function showService(svc) {
        var list = sources()
        for (var i = 0; i < list.length; ++i)
            if (list[i].svc === svc) { picker.currentIndex = i; break }
        load()
    }

    function load() {
        var src = picker.model[picker.currentIndex]
        if (!src) { text = ""; return }
        loading = true
        if (src.svc) {
            currentService = src.svc
            src.svc.fetchLogs(300)
        } else {
            currentService = null
            jellyfin.loadLog(src.file)
        }
    }

    onVisibleChanged: if (visible) { if (jellyfin.connected) jellyfin.loadLogFiles(); if (picker.count > 0 && text === "") load() }

    Connections {
        target: page.currentService
        ignoreUnknownSignals: true
        function onLogsReady(t) { page.text = t; page.loading = false; view.scrollToEnd() }
    }
    Connections {
        target: jellyfin
        function onLogTextChanged() {
            if (page.currentService === null) { page.text = jellyfin.logText; page.loading = false; view.scrollToEnd() }
        }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 12
        RowLayout {
            Layout.fillWidth: true
            spacing: 10
            Heading { text: "Logs" }
            ComboBox {
                id: picker
                Layout.fillWidth: true
                model: page.sources()
                textRole: "label"
                onActivated: page.load()
                font.pixelSize: 13
                palette.button: T.panel
                palette.buttonText: T.text
                palette.window: T.panel
                palette.text: T.text
                palette.base: T.panel
                palette.highlight: T.panelHi
                palette.highlightedText: T.yellow
            }
            ActionButton { text: page.loading ? "Loading…" : "Reload"; enabled: picker.count > 0; onClicked: { if (jellyfin.connected) jellyfin.loadLogFiles(); page.load() } }
        }
        Label2 {
            visible: picker.count === 0
            text: "No logs to show yet. Jellyfin logs appear once an API key is added in Settings, and Docker or systemd services show their own logs."
            Layout.fillWidth: true
        }
        Panel {
            Layout.fillWidth: true
            Layout.fillHeight: true
            ScrollView {
                id: view
                anchors.fill: parent; anchors.margins: 8
                clip: true
                function scrollToEnd() { Qt.callLater(function() { area.cursorPosition = area.length }) }
                TextArea {
                    id: area
                    readOnly: true
                    selectByMouse: true
                    text: page.text
                    color: "#d6e4f5"
                    font.family: "Consolas, monospace"
                    font.pixelSize: 12
                    wrapMode: TextEdit.NoWrap
                    background: null
                    selectionColor: T.blue
                }
            }
        }
    }
}
