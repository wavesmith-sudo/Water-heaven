import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import "Theme.js" as T

ApplicationWindow {
    id: root
    width: 1120; height: 740
    minimumWidth: 760; minimumHeight: 520
    visible: !startMinimized
    title: "Wave Culture Server Manager"
    color: T.bg

    property string page: "Overview"
    readonly property var pages: ["Overview", "Streaming", "Libraries", "Logs", "Settings"]

    function goTo(name) { page = name }
    function toast(msg, bad) { toastText.text = msg; toastBox.bad = !!bad; toastBox.opacity = 1; toastTimer.restart() }

    onClosing: (close) => {
        if (desktop.trayAvailable && appSettings.closeToTray) {
            close.accepted = false
            root.hide()
            if (!root.toldAboutTray) {
                desktop.notify("Still running", "Server Manager keeps watching your services from the tray. Right-click the icon to quit.")
                root.toldAboutTray = true
            }
        }
    }
    property bool toldAboutTray: false

    Connections {
        target: services
        function onActionFailed(message) { root.toast(message, true); if (!root.visible) desktop.notify("Server Manager", message) }
    }
    Connections {
        target: jellyfin
        function onNotice(message) { root.toast(message, false) }
    }

    // Tray alert when a service that was running goes down.
    property var lastStates: ({})
    Timer {
        interval: 5000; running: true; repeat: true
        onTriggered: {
            var next = {}
            for (var i = 0; i < services.services.length; ++i) {
                var s = services.services[i]
                next[s.serviceId] = s.state
                if (root.lastStates[s.serviceId] === "running" && s.state === "stopped" && !s.busy)
                    desktop.notify(s.name + " stopped", s.name + " is no longer running on this server.")
            }
            root.lastStates = next
        }
    }

    RowLayout {
        anchors.fill: parent
        spacing: 0

        // Sidebar
        Rectangle {
            Layout.fillHeight: true
            Layout.preferredWidth: 210
            color: "#061936"
            Rectangle { anchors.right: parent.right; width: 1; height: parent.height; color: T.edge }
            ColumnLayout {
                anchors.fill: parent; anchors.margins: 14
                spacing: 4
                Column {
                    Layout.bottomMargin: 18; Layout.topMargin: 6
                    spacing: 2
                    Text { text: "WAVE CULTURE"; color: T.text; font.pixelSize: 19; font.bold: true; font.letterSpacing: 2 }
                    Text { text: "SERVER MANAGER"; color: T.cyan; font.pixelSize: 12; font.bold: true; font.letterSpacing: 3 }
                }
                Repeater {
                    model: root.pages
                    NavButton {
                        Layout.fillWidth: true
                        text: modelData === "Streaming" ? "Now playing" : modelData
                        selected: root.page === modelData
                        badge: modelData === "Streaming" && jellyfin.sessions.length > 0 ? String(jellyfin.sessions.length) : ""
                        onClicked: root.page = modelData
                    }
                }
                Item { Layout.fillHeight: true }
                Column {
                    spacing: 6
                    Repeater {
                        model: services.services
                        Row {
                            spacing: 8
                            StatusDot { tone: T.stateColor(modelData.state, modelData.health); width: 8; height: 8; anchors.verticalCenter: parent.verticalCenter }
                            Text { text: modelData.name; color: T.muted; font.pixelSize: 12 }
                        }
                    }
                }
            }
        }

        // Page area
        StackLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.margins: 24
            currentIndex: root.pages.indexOf(root.page)
            OverviewPage { onGoTo: (n) => root.goTo(n); onShowServiceLogs: (s) => { root.goTo("Logs"); logsPage.showService(s) } }
            StreamingPage { onGoTo: (n) => root.goTo(n) }
            LibrariesPage { onGoTo: (n) => root.goTo(n) }
            LogsPage { id: logsPage }
            SettingsPage { }
        }
    }

    Rectangle {
        id: toastBox
        property bool bad: false
        anchors.bottom: parent.bottom; anchors.bottomMargin: 22
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.horizontalCenterOffset: 105
        width: Math.min(toastText.implicitWidth + 36, root.width - 280)
        height: toastText.implicitHeight + 20
        radius: 10
        color: T.panelHi
        border.color: bad ? T.danger : T.yellow
        border.width: 2
        opacity: 0
        visible: opacity > 0
        Behavior on opacity { NumberAnimation { duration: 200 } }
        Text {
            id: toastText
            anchors.centerIn: parent
            width: parent.width - 36
            color: T.text; font.pixelSize: 14
            wrapMode: Text.WordWrap
            horizontalAlignment: Text.AlignHCenter
        }
        Timer { id: toastTimer; interval: 5000; onTriggered: toastBox.opacity = 0 }
    }
}
