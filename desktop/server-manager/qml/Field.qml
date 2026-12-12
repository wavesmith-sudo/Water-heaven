import QtQuick
import QtQuick.Controls.Basic
import "Theme.js" as T

TextField {
    font.pixelSize: 14
    color: T.text
    placeholderTextColor: "#5d7598"
    selectByMouse: true
    selectionColor: T.blue
    leftPadding: 10; rightPadding: 10
    background: Rectangle {
        implicitHeight: 36
        radius: 8
        color: "#0a1d3a"
        border.width: parent.activeFocus ? 2 : 1
        border.color: parent.activeFocus ? T.yellow : T.edge
    }
}
