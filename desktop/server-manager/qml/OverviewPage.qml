import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import "Theme.js" as T

ScrollView {
    id: page
    signal goTo(string name)
    signal showServiceLogs(var svc)
    contentWidth: availableWidth
    clip: true

    function drives() {
        var seen = {}, out = []
        for (var i = 0; i < jellyfin.libraries.length; ++i) {
            var l = jellyfin.libraries[i]
            if (!l.drive || seen[l.drive]) continue
            seen[l.drive] = true
            out.push(l)
        }
        return out
    }

    ColumnLayout {
        width: page.availableWidth
        spacing: 18

        RowLayout {
            Layout.fillWidth: true
            Heading { text: "Services"; Layout.fillWidth: true }
            ActionButton { text: "Refresh"; onClicked: { services.refreshAll(); jellyfin.refresh() } }
        }
        Label2 {
            visible: services.loadError !== ""
            text: services.loadError
            color: T.danger
            Layout.fillWidth: true
        }
        Label2 {
            visible: services.services.length === 0 && services.loadError === ""
            text: "No services set up yet. Add them in Settings > Services file."
            Layout.fillWidth: true
        }
        GridLayout {
            Layout.fillWidth: true
            columns: page.availableWidth > 820 ? 2 : 1
            columnSpacing: 14; rowSpacing: 14
            Repeater {
                model: services.services
                ServiceCard {
                    svc: modelData
                    Layout.fillWidth: true
                    Layout.preferredWidth: 300
                    onShowLogs: (s) => page.showServiceLogs(s)
                }
            }
        }

        Heading { text: "Jellyfin server"; Layout.topMargin: 6 }
        Panel {
            Layout.fillWidth: true
            implicitHeight: jfCol.implicitHeight + 32
            ColumnLayout {
                id: jfCol
                anchors.fill: parent; anchors.margins: 16
                spacing: 10

                ColumnLayout {
                    visible: !jellyfin.hasApiKey
                    spacing: 10
                    Text { text: "Connect the manager to Jellyfin"; color: T.text; font.pixelSize: 17; font.bold: true }
                    Label2 {
                        Layout.fillWidth: true
                        text: "Add a Jellyfin API key to see who is watching, scan libraries, read logs and restart the server from here."
                    }
                    ActionButton { text: "Add API key"; primary: true; onClicked: page.goTo("Settings") }
                }

                ColumnLayout {
                    visible: jellyfin.hasApiKey
                    spacing: 10
                    Layout.fillWidth: true
                    RowLayout {
                        spacing: 12
                        StatusDot { tone: jellyfin.connected ? T.ok : T.danger }
                        Text {
                            text: jellyfin.connected ? (jellyfin.info.serverName || "Jellyfin") : "Not connected"
                            color: T.text; font.pixelSize: 19; font.bold: true
                        }
                        Label2 {
                            visible: jellyfin.connected
                            text: "Version " + jellyfin.info.version + (jellyfin.info.os ? "  ·  " + jellyfin.info.os : "")
                        }
                        Item { Layout.fillWidth: true }
                    }
                    Label2 { visible: jellyfin.error !== ""; text: jellyfin.error; color: T.danger; Layout.fillWidth: true }
                    Flow {
                        Layout.fillWidth: true
                        spacing: 8
                        visible: jellyfin.connected
                        Pill { text: jellyfin.sessions.length + (jellyfin.sessions.length === 1 ? " stream" : " streams") + " now"; tone: jellyfin.sessions.length ? T.cyan : T.muted }
                        Pill { text: jellyfin.clientCount + (jellyfin.clientCount === 1 ? " device" : " devices") + " connected"; tone: T.muted }
                        Pill { visible: jellyfin.scanProgress >= 0; text: "Scanning libraries " + Math.round(jellyfin.scanProgress) + "%"; tone: T.yellow }
                        Pill { visible: !!jellyfin.info.pendingRestart; text: "Restart needed"; tone: T.warn }
                        Pill { visible: !!jellyfin.info.updateAvailable; text: "Update available"; tone: T.warn }
                    }
                    RowLayout {
                        spacing: 8
                        visible: jellyfin.connected
                        ActionButton { text: "Scan all libraries"; primary: true; enabled: jellyfin.scanProgress < 0; onClicked: jellyfin.scanLibraries() }
                        ActionButton { text: "Who's watching"; onClicked: page.goTo("Streaming") }
                        ActionButton { text: "Restart Jellyfin"; visible: !!jellyfin.info.canSelfRestart; onClicked: confirmRestart.open() }
                        ActionButton { text: "Open dashboard"; onClicked: Qt.openUrlExternally(jellyfin.url + "/web/#/dashboard") }
                    }
                }
            }
        }

        Heading { text: "Storage"; visible: page.drives().length > 0; Layout.topMargin: 6 }
        Repeater {
            model: page.drives()
            DiskBar {
                Layout.fillWidth: true
                label: modelData.drive
                freeBytes: modelData.freeBytes
                totalBytes: modelData.totalBytes
            }
        }
        Item { implicitHeight: 12 }
    }

    ConfirmDialog {
        id: confirmRestart
        title: "Restart Jellyfin?"
        message: "Everyone watching will be interrupted for about a minute while the server restarts."
        confirmText: "Restart"
        onConfirmed: jellyfin.restartServer()
    }
}
