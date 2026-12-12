import QtQuick
import QtQuick.Layouts
import "Theme.js" as T

// Shown on Jellyfin pages until an API key is saved.
ColumnLayout {
    signal openSettings()
    spacing: 10
    Text { text: "Jellyfin isn't connected yet"; color: T.text; font.pixelSize: 17; font.bold: true }
    Label2 { Layout.fillWidth: true; text: jellyfin.hasApiKey ? jellyfin.error : "Add a Jellyfin API key in Settings first." }
    ActionButton { text: "Open Settings"; primary: true; onClicked: parent.openSettings() }
}
