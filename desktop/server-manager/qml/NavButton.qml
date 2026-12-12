import QtQuick
import QtQuick.Controls.Basic
import "Theme.js" as T

Button {
    id: b
    property bool selected: false
    property string badge: ""
    implicitHeight: 42
    hoverEnabled: true
    font.pixelSize: 14
    font.bold: true
    contentItem: Item {
        Text {
            anchors.verticalCenter: parent.verticalCenter
            x: 6
            text: b.text; font: b.font
            color: b.selected ? T.yellow : b.hovered ? T.text : T.muted
        }
        Rectangle {
            visible: b.badge !== ""
            anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter
            width: Math.max(22, badgeText.implicitWidth + 12); height: 20; radius: 10
            color: T.blue
            Text { id: badgeText; anchors.centerIn: parent; text: b.badge; color: T.text; font.pixelSize: 11; font.bold: true }
        }
    }
    background: Rectangle {
        radius: 8
        color: b.selected ? T.panelHi : b.hovered ? "#0a1d3a" : "transparent"
        Rectangle {
            visible: b.selected
            width: 4; radius: 2; height: parent.height - 14
            anchors.left: parent.left; anchors.verticalCenter: parent.verticalCenter
            color: T.yellow
        }
    }
}
