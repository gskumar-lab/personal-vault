import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

Dialog {
    id: root
    title: qsTr("Settings")
    modal: true
    focus: true
    width: Math.min(560, parent ? parent.width - 32 : 560)
    height: Math.min(560, parent ? parent.height - 32 : 560)
    standardButtons: Dialog.Close
    padding: 20

    signal forgetRequested()
    signal toast(string kind, string detail)

    readonly property var idleOptions: [0, 5, 15, 30, 60]

    ColumnLayout {
        anchors.fill: parent
        spacing: 12

        RowLayout {
            Layout.fillWidth: true
            Label {
                Layout.fillWidth: true
                text: qsTr("Notifications")
                color: theme.foreground
            }
            Switch {
                checked: backend.notificationsEnabled
                onToggled: backend.setSetting("notifications", checked)
                Accessible.name: qsTr("Notifications")
            }
        }
        RowLayout {
            Layout.fillWidth: true
            Label {
                Layout.fillWidth: true
                text: qsTr("Lock when the screen locks")
                color: theme.foreground
                wrapMode: Text.WordWrap
            }
            Switch {
                checked: backend.lockOnSessionLock
                onToggled: backend.setSetting("lockOnSessionLock", checked)
                Accessible.name: qsTr("Lock when the screen locks")
            }
        }
        RowLayout {
            Layout.fillWidth: true
            Label {
                Layout.fillWidth: true
                text: qsTr("Lock after inactivity")
                color: theme.foreground
            }
            ComboBox {
                model: [qsTr("Never"), qsTr("%n minutes", "", 5), qsTr("%n minutes", "", 15),
                        qsTr("%n minutes", "", 30), qsTr("%n minutes", "", 60)]
                currentIndex: {
                    var idx = root.idleOptions.indexOf(backend.idleLockMinutes)
                    return idx < 0 ? 0 : idx
                }
                onActivated: backend.setSetting("idleLockMinutes", root.idleOptions[index])
            }
        }
        Label {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            color: theme.muted
            font.pixelSize: 11
            text: qsTr("Idle lock applies on the next unlock. Open files can prevent idling.")
        }

        Label {
            Layout.fillWidth: true
            color: theme.foreground
            font.pixelSize: 14
            font.bold: true
            text: qsTr("Diagnostics")
        }
        ScrollView {
            Layout.fillWidth: true
            Layout.fillHeight: true
            TextArea {
                id: diagnostics
                readOnly: true
                wrapMode: Text.WordWrap
                font.family: "monospace"
                font.pixelSize: 11
                text: backend.copyDiagnostics()
                color: theme.foreground
                onActiveFocusChanged: backend.textInputActive = activeFocus
            }
        }
        RowLayout {
            Layout.fillWidth: true
            Button {
                flat: true
                text: qsTr("Copy command")
                onClicked: {
                    backend.copyToClipboard(backend.copyDiagnostics())
                    root.toast("copied", "")
                }
            }
            Item { Layout.fillWidth: true }
            Button {
                flat: true
                text: qsTr("Forget vault")
                onClicked: root.forgetRequested()
            }
        }
    }
}
