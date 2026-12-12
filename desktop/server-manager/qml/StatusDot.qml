import QtQuick

Rectangle {
    property color tone: "gray"
    width: 12; height: 12; radius: 6
    color: tone
    Rectangle {
        anchors.centerIn: parent
        width: parent.width + 8; height: width; radius: width / 2
        color: "transparent"; border.color: parent.tone; border.width: 2; opacity: 0.35
    }
}
