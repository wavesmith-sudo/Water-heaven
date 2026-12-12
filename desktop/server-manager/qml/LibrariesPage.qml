import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import "Theme.js" as T

ScrollView {
    id: page
    signal goTo(string name)
    contentWidth: availableWidth
    clip: true

    readonly property var countLabels: [["MovieCount", "Movies"], ["SeriesCount", "Shows"], ["EpisodeCount", "Episodes"],
                                        ["SongCount", "Songs"], ["MusicVideoCount", "Music videos"]]

    ColumnLayout {
        width: page.availableWidth
        spacing: 14

        RowLayout {
            Layout.fillWidth: true
            Heading { text: "Libraries"; Layout.fillWidth: true }
            ActionButton { text: "Refresh"; enabled: jellyfin.connected; onClicked: jellyfin.refreshLibraries() }
            ActionButton { text: "Scan all libraries"; primary: true; enabled: jellyfin.connected && jellyfin.scanProgress < 0; onClicked: jellyfin.scanLibraries() }
        }
        NeedsKey { visible: !jellyfin.connected; onOpenSettings: page.goTo("Settings") }

        Panel {
            visible: jellyfin.scanProgress >= 0
            Layout.fillWidth: true
            implicitHeight: 64
            ColumnLayout {
                anchors.fill: parent; anchors.margins: 12
                Text { text: "Scanning libraries… " + Math.round(jellyfin.scanProgress) + "%"; color: T.yellow; font.pixelSize: 14; font.bold: true }
                Rectangle {
                    Layout.fillWidth: true; height: 8; radius: 4; color: "#0a1d3a"
                    Rectangle { width: parent.width * jellyfin.scanProgress / 100; height: 8; radius: 4; color: T.yellow }
                }
            }
        }

        Flow {
            Layout.fillWidth: true
            spacing: 12
            visible: jellyfin.connected
            Repeater {
                model: page.countLabels
                Panel {
                    visible: (jellyfin.counts[modelData[0]] || 0) > 0
                    width: 140; height: 74
                    Column {
                        anchors.centerIn: parent
                        Text { anchors.horizontalCenter: parent.horizontalCenter; text: (jellyfin.counts[modelData[0]] || 0).toLocaleString(Qt.locale(), "f", 0); color: T.cyan; font.pixelSize: 24; font.bold: true }
                        Label2 { anchors.horizontalCenter: parent.horizontalCenter; text: modelData[1] }
                    }
                }
            }
        }

        Repeater {
            model: jellyfin.connected ? jellyfin.libraries : []
            Panel {
                Layout.fillWidth: true
                implicitHeight: lCol.implicitHeight + 28
                ColumnLayout {
                    id: lCol
                    anchors.fill: parent; anchors.margins: 14
                    spacing: 6
                    RowLayout {
                        Text { text: modelData.name; color: T.text; font.pixelSize: 16; font.bold: true; Layout.fillWidth: true }
                        Pill { text: modelData.type; tone: T.blue }
                    }
                    Repeater {
                        model: modelData.paths
                        Label2 { text: modelData; font.family: "monospace"; Layout.fillWidth: true; elide: Text.ElideMiddle; wrapMode: Text.NoWrap }
                    }
                    Label2 {
                        visible: modelData.totalBytes > 0
                        text: "Drive " + modelData.drive + ": " + jellyfin.formatBytes(modelData.freeBytes) + " free of " + jellyfin.formatBytes(modelData.totalBytes)
                    }
                }
            }
        }
    }
}
