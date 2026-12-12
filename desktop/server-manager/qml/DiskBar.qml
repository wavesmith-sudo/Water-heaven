import QtQuick
import QtQuick.Layouts
import "Theme.js" as T

Panel {
    id: d
    property string label
    property real freeBytes: -1
    property real totalBytes: -1
    readonly property real used: totalBytes > 0 ? 1 - freeBytes / totalBytes : 0
    implicitHeight: 66
    ColumnLayout {
        anchors.fill: parent; anchors.margins: 12
        spacing: 8
        RowLayout {
            Text { text: d.label; color: T.text; font.pixelSize: 14; font.bold: true; Layout.fillWidth: true }
            Label2 { text: jellyfin.formatBytes(d.freeBytes) + " free of " + jellyfin.formatBytes(d.totalBytes) }
        }
        Rectangle {
            Layout.fillWidth: true
            height: 8; radius: 4; color: "#0a1d3a"
            Rectangle {
                width: parent.width * d.used; height: parent.height; radius: 4
                color: d.used > 0.9 ? T.danger : d.used > 0.75 ? T.warn : T.cyan
            }
        }
    }
}
