import QtQuick
import QtQuick.Controls.Basic
import "Theme.js" as T

Button {
    id: b
    property bool primary: false
    property bool dangerous: false
    font.pixelSize: 13
    font.bold: true
    leftPadding: 14; rightPadding: 14; topPadding: 7; bottomPadding: 7
    hoverEnabled: true
    contentItem: Text {
        text: b.text; font: b.font
        color: !b.enabled ? "#5d7598" : b.primary ? "#04122a" : b.dangerous ? T.danger : T.text
        horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }
    background: Rectangle {
        radius: 8
        color: b.primary ? (b.enabled ? (b.down ? "#e0b52c" : T.yellow) : "#3a4a62")
                         : (b.down ? "#0a1d3a" : b.hovered ? T.panelHi : "#0a1d3a")
        border.width: b.visualFocus || b.hovered ? 2 : 1
        border.color: b.visualFocus ? T.yellow : b.dangerous ? "#7a3a4a" : T.blue
    }
}
