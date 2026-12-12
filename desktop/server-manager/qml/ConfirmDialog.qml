import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Basic
import QtQuick.Layouts
import "Theme.js" as T

Popup {
    id: d
    property string title
    property string message
    property string confirmText: "OK"
    signal confirmed()
    parent: Overlay.overlay
    Overlay.modal: Rectangle { color: "#a0020814" }
    anchors.centerIn: parent
    modal: true
    width: 420
    padding: 22
    background: Rectangle { color: T.panel; radius: 12; border.color: T.yellow; border.width: 2 }
    contentItem: ColumnLayout {
        spacing: 14
        Text { text: d.title; color: T.text; font.pixelSize: 18; font.bold: true; Layout.fillWidth: true; wrapMode: Text.WordWrap }
        Label2 { text: d.message; Layout.fillWidth: true; font.pixelSize: 14 }
        RowLayout {
            Layout.alignment: Qt.AlignRight
            spacing: 8
            ActionButton { text: "Cancel"; onClicked: d.close() }
            ActionButton { text: d.confirmText; dangerous: true; onClicked: { d.close(); d.confirmed() } }
        }
    }
}
