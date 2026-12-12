import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import "Theme.js" as T

ScrollView {
    id: page
    contentWidth: availableWidth
    clip: true

    function fileUrl(p) { return "file:///" + p.replace(/\\/g, "/").replace(/^\/+/, "") }

    Connections {
        target: jellyfin
        function onKeySaved() { keyField.text = "" }
    }

    ColumnLayout {
        width: Math.min(page.availableWidth, 820)
        spacing: 14

        Heading { text: "Jellyfin" }
        Panel {
            Layout.fillWidth: true
            implicitHeight: jCol.implicitHeight + 32
            ColumnLayout {
                id: jCol
                anchors.fill: parent; anchors.margins: 16
                spacing: 10
                Label2 { text: "Server address"; color: T.text }
                RowLayout {
                    Layout.fillWidth: true
                    Field { id: urlField; Layout.fillWidth: true; text: jellyfin.url; placeholderText: "http://localhost:8096"; onAccepted: jellyfin.url = text }
                    ActionButton { text: "Save address"; enabled: urlField.text !== jellyfin.url; onClicked: jellyfin.url = urlField.text }
                }
                Label2 { text: "Use http://localhost:8096 when this app runs on the server itself."; Layout.fillWidth: true }

                Label2 { text: "API key"; color: T.text; Layout.topMargin: 6 }
                RowLayout {
                    Layout.fillWidth: true
                    Field {
                        id: keyField
                        Layout.fillWidth: true
                        echoMode: TextInput.Password
                        placeholderText: jellyfin.hasApiKey ? "A key is saved. Paste a new one to replace it." : "Paste the API key here"
                        onAccepted: jellyfin.saveApiKey(text)
                    }
                    ActionButton { text: "Check and save"; primary: true; enabled: keyField.text.length > 0; onClicked: jellyfin.saveApiKey(keyField.text) }
                    ActionButton { text: "Forget key"; dangerous: true; visible: jellyfin.hasApiKey; onClicked: jellyfin.forgetApiKey() }
                }
                Label2 {
                    Layout.fillWidth: true
                    visible: jellyfin.error !== "" || jellyfin.connected
                    text: jellyfin.error !== "" ? jellyfin.error : "Connected to " + (jellyfin.info.serverName || "Jellyfin") + "."
                    color: jellyfin.error !== "" ? T.danger : T.ok
                }
                Label2 {
                    Layout.fillWidth: true
                    text: "To make a key: open the Jellyfin dashboard, go to Administration > Dashboard > API Keys, press +, and name it \"Server Manager\". "
                          + (jellyfin.keyEncrypted ? "The key is stored encrypted for your Windows account."
                                                    : "The key is stored in this app's settings file, readable only by your user account.")
                }
                ActionButton { text: "Open Jellyfin API keys page"; onClicked: Qt.openUrlExternally(jellyfin.url + "/web/#/dashboard/keys") }
            }
        }

        Heading { text: "Services file"; Layout.topMargin: 6 }
        Panel {
            Layout.fillWidth: true
            implicitHeight: sCol.implicitHeight + 32
            ColumnLayout {
                id: sCol
                anchors.fill: parent; anchors.margins: 16
                spacing: 10
                Label2 {
                    Layout.fillWidth: true
                    text: "The services on the Overview page come from this file. Edit it to add, remove or change services, then press Reload. The README in desktop/server-manager lists every option."
                }
                Text { text: services.configPath; color: T.text; font.family: "Consolas, monospace"; font.pixelSize: 12; Layout.fillWidth: true; elide: Text.ElideMiddle }
                Label2 { visible: services.loadError !== ""; text: services.loadError; color: T.danger; Layout.fillWidth: true }
                RowLayout {
                    spacing: 8
                    ActionButton { text: "Open file"; onClicked: Qt.openUrlExternally(page.fileUrl(services.configPath)) }
                    ActionButton { text: "Open folder"; onClicked: Qt.openUrlExternally(page.fileUrl(services.configPath.substring(0, Math.max(services.configPath.lastIndexOf("/"), services.configPath.lastIndexOf("\\"))))) }
                    ActionButton { text: "Reload"; primary: true; onClicked: services.reload() }
                }
            }
        }

        Heading { text: "This app"; Layout.topMargin: 6 }
        Panel {
            Layout.fillWidth: true
            implicitHeight: aCol.implicitHeight + 32
            ColumnLayout {
                id: aCol
                anchors.fill: parent; anchors.margins: 16
                spacing: 10
                Toggle {
                    visible: appSettings.autostartSupported
                    text: "Start when I sign in to this computer"
                    checked: appSettings.startWithSystem
                    onToggled: appSettings.startWithSystem = checked
                }
                Toggle {
                    visible: desktop.trayAvailable
                    text: "Closing the window keeps the manager running in the system tray"
                    checked: appSettings.closeToTray
                    onToggled: appSettings.closeToTray = checked
                }
                Label2 { text: "Wave Culture Server Manager " + appSettings.version }
            }
        }
        Item { implicitHeight: 12 }
    }
}
