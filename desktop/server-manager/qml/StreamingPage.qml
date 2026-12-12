import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import "Theme.js" as T

ScrollView {
    id: page
    signal goTo(string name)
    contentWidth: availableWidth
    clip: true

    ColumnLayout {
        width: page.availableWidth
        spacing: 14

        RowLayout {
            Layout.fillWidth: true
            Heading { text: "Now playing"; Layout.fillWidth: true }
            Label2 { visible: jellyfin.connected; text: jellyfin.clientCount + " devices connected in the last 15 minutes" }
            ActionButton { text: "Refresh"; enabled: jellyfin.hasApiKey; onClicked: jellyfin.refresh() }
        }
        NeedsKey { visible: !jellyfin.connected; onOpenSettings: page.goTo("Settings") }
        Label2 {
            visible: jellyfin.connected && jellyfin.sessions.length === 0
            text: "Nobody is watching right now."
            font.pixelSize: 15
        }
        Repeater {
            model: jellyfin.connected ? jellyfin.sessions : []
            Panel {
                Layout.fillWidth: true
                implicitHeight: sCol.implicitHeight + 28
                ColumnLayout {
                    id: sCol
                    anchors.fill: parent; anchors.margins: 14
                    spacing: 6
                    RowLayout {
                        Text { text: modelData.paused ? "❚❚" : "▶"; color: modelData.paused ? T.muted : T.yellow; font.pixelSize: 15 }
                        Text { text: modelData.title; color: T.text; font.pixelSize: 16; font.bold: true; Layout.fillWidth: true; elide: Text.ElideRight }
                        Pill { text: modelData.method; tone: modelData.method === "Transcoding" ? T.warn : T.ok }
                    }
                    Label2 {
                        Layout.fillWidth: true
                        text: modelData.user + "  ·  " + modelData.device + "  ·  " + modelData.client
                              + (modelData.reasons ? "  ·  Transcode reason: " + modelData.reasons : "")
                    }
                    Rectangle {
                        Layout.fillWidth: true
                        height: 6; radius: 3; color: "#0a1d3a"
                        Rectangle { width: parent.width * modelData.progress; height: parent.height; radius: 3; color: T.cyan }
                    }
                }
            }
        }
    }
}
