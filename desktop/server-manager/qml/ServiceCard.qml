import QtQuick
import QtQuick.Layouts
import QtQuick.Dialogs
import "Theme.js" as T

Panel {
    id: card
    property var svc
    signal showLogs(var svc)
    implicitHeight: col.implicitHeight + 32

    ColumnLayout {
        id: col
        anchors.fill: parent; anchors.margins: 16
        spacing: 10

        RowLayout {
            spacing: 12
            StatusDot { tone: T.stateColor(svc.state, svc.health) }
            Text { text: svc.name; color: T.text; font.pixelSize: 19; font.bold: true; Layout.fillWidth: true; elide: Text.ElideRight }
            Text { text: T.stateLabel(svc.state, svc.health); color: T.stateColor(svc.state, svc.health); font.pixelSize: 14; font.bold: true }
        }
        Label2 {
            Layout.fillWidth: true
            text: ({"windows-service": "Windows service", "systemd": "systemd unit", "docker-compose": "Docker Compose",
                    "process": "Program", "command": "Custom commands"}[svc.kind] || svc.kind)
                  + (svc.target ? "  ·  " + svc.target : "")
            elide: Text.ElideMiddle; wrapMode: Text.NoWrap
        }
        Label2 {
            Layout.fillWidth: true
            visible: text !== ""
            text: svc.detail
            color: svc.state === "missing" || svc.state === "unknown" ? T.warn : T.muted
        }
        RowLayout {
            spacing: 8
            ActionButton {
                text: "Start"; primary: true
                enabled: svc.canControl && !svc.busy && svc.state !== "running" && svc.state !== "missing"
                onClicked: svc.start()
            }
            ActionButton {
                text: "Restart"
                enabled: svc.canControl && !svc.busy && svc.state === "running"
                onClicked: svc.restart()
            }
            ActionButton {
                text: "Stop"; dangerous: true
                enabled: svc.canControl && !svc.busy && svc.state === "running"
                onClicked: confirmStop.open()
            }
            Item { Layout.fillWidth: true }
            ActionButton {
                text: "Choose folder"; visible: svc.kind === "docker-compose"
                primary: svc.state === "missing"
                onClicked: folderPicker.open()
            }
            ActionButton { text: "Logs"; visible: svc.hasLogs() && svc.state !== "missing"; onClicked: card.showLogs(svc) }
            ActionButton { text: "Open"; visible: svc.openUrl !== ""; onClicked: Qt.openUrlExternally(svc.openUrl) }
        }
    }

    FolderDialog {
        id: folderPicker
        title: "Choose the " + svc.name + " folder (the one with docker-compose.yml)"
        onAccepted: services.setServiceField(svc.serviceId, "directory", selectedFolder.toString())
    }

    ConfirmDialog {
        id: confirmStop
        title: "Stop " + svc.name + "?"
        message: "Anyone watching or using " + svc.name + " right now will be cut off."
        confirmText: "Stop"
        onConfirmed: svc.stop()
    }
}
