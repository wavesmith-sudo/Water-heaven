import QtQuick
import QtQuick.Controls.Basic
import "Theme.js" as T

Switch {
    id: s
    font.pixelSize: 14
    contentItem: Text {
        text: s.text; font: s.font; color: T.text
        leftPadding: s.indicator.width + 10; verticalAlignment: Text.AlignVCenter
    }
    indicator: Rectangle {
        implicitWidth: 44; implicitHeight: 24
        x: s.leftPadding; y: parent.height / 2 - height / 2
        radius: 12
        color: s.checked ? T.yellow : "#0a1d3a"
        border.color: s.checked ? T.yellow : T.edge
        Rectangle {
            x: s.checked ? parent.width - width - 3 : 3; y: 3
            width: 18; height: 18; radius: 9
            color: s.checked ? "#04122a" : T.muted
            Behavior on x { NumberAnimation { duration: 120 } }
        }
    }
}
