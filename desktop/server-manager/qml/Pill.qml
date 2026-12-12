import QtQuick
import "Theme.js" as T

Rectangle {
    property alias text: t.text
    property color tone: T.muted
    height: 26
    width: t.implicitWidth + 20
    radius: 13
    color: "transparent"
    border.color: tone
    border.width: 1
    Text { id: t; anchors.centerIn: parent; color: parent.tone; font.pixelSize: 12; font.bold: true }
}
