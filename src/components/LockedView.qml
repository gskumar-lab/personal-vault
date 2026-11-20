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
    function clearFocus() { passwordField.clearFocus() }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 24
        spacing: 14

        Label {
            Layout.fillWidth: true
            color: theme.foreground
            font.pixelSize: Math.round(20 * backend.textSizePercent / 100)
            font.bold: true
            text: backend.vaultName
        }

        Rectangle {
            Layout.fillWidth: true
            implicitHeight: cardLayout.implicitHeight + 36
            radius: Math.min(4, theme.radius)
            color: theme.surface
            border.width: 1
            border.color: theme.elevated

            ColumnLayout {
                id: cardLayout
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.top: parent.top
                anchors.margins: 18
                spacing: 12

                PathRow {
                    Layout.fillWidth: true
                    Layout.fillHeight: false
                    labelText: qsTr("Cipher")
                    pathText: backend.cipherDir
                    onCopied: root.toast("copied", "")
                }
                PathRow {
                    Layout.fillWidth: true
                    Layout.fillHeight: false
                    labelText: qsTr("Mount")
                    pathText: backend.mountDir
                    onCopied: root.toast("copied", "")
                }

                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: brokenLayout.implicitHeight + 28
                    visible: backend.state === "broken"
                    radius: Math.min(4, theme.radius)
                    color: theme.danger
                    border.width: 1
                    border.color: theme.danger
                    ColumnLayout {
                        id: brokenLayout
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.top: parent.top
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
                            font.pixelSize: Math.round(12 * backend.textSizePercent / 100)
                            text: qsTr("Repair only unmounts the stale view. It does not touch encrypted data.")
                        }
                        Button {
                            text: qsTr("Repair")
                            highlighted: true
                            onClicked: backend.repairMount()
                        }
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    Layout.fillHeight: false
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
                    Layout.fillHeight: false
                    visible: backend.state !== "broken"
                    text: qsTr("Unlock vault")
                    highlighted: true
                    enabled: !backend.busy
                    onClicked: root.submit()
                }
            }
        }

        Item { Layout.fillHeight: true }

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: false
            spacing: 10
            Label {
                Layout.fillWidth: true
                color: theme.muted
                font.pixelSize: Math.round(13 * backend.textSizePercent / 100)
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
