import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

Rectangle {
    id: root
    color: "transparent"

    signal changeRequested()
    signal toast(string kind, string detail)

    function submit() {
        if (passwordField.text.length === 0) {
            backend.clearError()
            passwordField.focusField()
            return
        }
        backend.unlock(passwordField.text)
        passwordField.clear()
    }
    function focusPassword() { passwordField.focusField() }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 24
        spacing: 14

        Label {
            Layout.fillWidth: true
            color: theme.foreground
            font.pixelSize: 20
            font.bold: true
            text: backend.vaultName
        }

        Rectangle {
            Layout.fillWidth: true
            radius: Math.min(4, theme.radius)
            color: theme.surface
            border.width: 1
            border.color: theme.elevated

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 18
                spacing: 12

                PathRow {
                    Layout.fillWidth: true
                    labelText: qsTr("Cipher")
                    pathText: backend.cipherDir
                    onCopied: root.toast("copied", "")
                }
                PathRow {
                    Layout.fillWidth: true
                    labelText: qsTr("Mount")
                    pathText: backend.mountDir
                    onCopied: root.toast("copied", "")
                }

                Rectangle {
                    Layout.fillWidth: true
                    visible: backend.errorKind.length > 0
                    implicitHeight: errorBanner.implicitHeight
                    color: "transparent"
                    ErrorBanner { id: errorBanner; anchors.fill: parent }
                }

                Rectangle {
                    Layout.fillWidth: true
                    visible: backend.state === "broken"
                    radius: Math.min(4, theme.radius)
                    color: theme.danger
                    border.width: 1
                    border.color: theme.danger
                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 14
                        spacing: 8
                        Label {
                            Layout.fillWidth: true
                            wrapMode: Text.WordWrap
                            color: theme.foreground
                            text: qsTr("The mount is stale.")
                        }
                        Label {
                            Layout.fillWidth: true
                            wrapMode: Text.WordWrap
                            color: theme.muted
                            font.pixelSize: 12
                            text: qsTr("Repair only unmounts the stale view. It does not touch encrypted data.")
                        }
                        Button {
                            text: qsTr("Repair")
                            onClicked: backend.repairMount()
                        }
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    visible: backend.state !== "broken"
                    spacing: 8
                    PasswordField {
                        id: passwordField
                        Layout.fillWidth: true
                        onAccepted: root.submit()
                    }
                }

                Button {
                    Layout.fillWidth: true
                    visible: backend.state !== "broken"
                    text: qsTr("Unlock vault")
                    enabled: !backend.busy
                    onClicked: root.submit()
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 10
            Label {
                Layout.fillWidth: true
                color: theme.muted
                font.pixelSize: 13
                text: qsTr("Locked · files are encrypted")
            }
            Button {
                flat: true
                text: qsTr("Change locations")
                onClicked: root.changeRequested()
            }
        }
    }
}
