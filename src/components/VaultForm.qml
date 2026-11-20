import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

import "../strings.js" as Strings

Rectangle {
    id: root
    color: "transparent"

    property string mode: "create"
    property var validation: ({})

    signal cancelRequested()
    signal created(string cipher, string mount, string name, string password)
    signal opened(string cipher, string mount, string name)

    function setPath(purpose, path) {
        if (purpose === "cipher") cipherField.text = path
        else if (purpose === "mount") mountField.text = path
    }
    function focusFirst() {
        if (mode === "create") passwordField.focusField()
        else cipherField.forceActiveFocus()
    }

    function revalidate() {
        validation = backend.validateDraft(cipherField.text, mountField.text, mode === "create")
    }

    function submit() {
        if (backend.busy || root.validation.ok !== true)
            return
        if (root.mode === "create") {
            if (passwordField.text !== repeatField.text) {
                backend.clearError()
                errorText.text = qsTr("Passwords do not match.")
                return
            }
            errorText.text = ""
            root.created(cipherField.text, mountField.text, nameField.text, passwordField.text)
            passwordField.clear()
            repeatField.clear()
        } else {
            root.opened(cipherField.text, mountField.text, nameField.text)
        }
    }

    Component.onCompleted: revalidate()

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 24
        spacing: 10

        Label {
            Layout.fillWidth: true
            color: theme.foreground
            font.pixelSize: Math.round(20 * backend.textSizePercent / 100)
            font.bold: true
            text: root.mode === "create" ? qsTr("Create a vault") : qsTr("Open an existing vault")
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            radius: Math.min(4, theme.radius)
            color: theme.surface
            border.width: 1
            border.color: theme.elevated

            Flickable {
                anchors.fill: parent
                anchors.margins: 18
                contentWidth: width
                contentHeight: form.implicitHeight
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                flickableDirection: Flickable.VerticalFlick
                ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

                ColumnLayout {
                    id: form
                    width: parent.width
                    spacing: 10

                    TextField {
                        id: cipherField
                        Layout.fillWidth: true
                        placeholderText: qsTr("Cipher folder")
                        inputMethodHints: Qt.ImhNoPredictiveText
                        onTextChanged: root.revalidate()
                        onAccepted: root.submit()
                        onActiveFocusChanged: backend.textInputActive = activeFocus
                        Accessible.name: qsTr("Cipher folder")
                    }
                    Label {
                        visible: Strings.validationText(root.validation.cipherError || "").length > 0
                        color: theme.danger
                        font.pixelSize: Math.round(12 * backend.textSizePercent / 100)
                        text: Strings.validationText(root.validation.cipherError || "")
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        Layout.fillHeight: false
                        TextField {
                            id: mountField
                            Layout.fillWidth: true
                            placeholderText: qsTr("Mount folder")
                            inputMethodHints: Qt.ImhNoPredictiveText
                            onTextChanged: root.revalidate()
                            onAccepted: root.submit()
                            onActiveFocusChanged: backend.textInputActive = activeFocus
                            Accessible.name: qsTr("Mount folder")
                        }
                        Button {
                            flat: true
                            text: qsTr("Browse…")
                            onClicked: backend.browseDirectory("mount")
                        }
                    }
                    Label {
                        visible: Strings.validationText(root.validation.mountError || "").length > 0
                        color: theme.danger
                        font.pixelSize: Math.round(12 * backend.textSizePercent / 100)
                        text: Strings.validationText(root.validation.mountError || "")
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        Layout.fillHeight: false
                        Button {
                            flat: true
                            text: qsTr("Browse…")
                            onClicked: backend.browseDirectory("cipher")
                        }
                        Item { Layout.fillWidth: true }
                    }
                    TextField {
                        id: nameField
                        Layout.fillWidth: true
                        placeholderText: qsTr("Vault name")
                        onAccepted: root.submit()
                        onActiveFocusChanged: backend.textInputActive = activeFocus
                        Accessible.name: qsTr("Vault name")
                    }

                    PasswordField {
                        id: passwordField
                        visible: root.mode === "create"
                        Layout.fillWidth: true
                        Layout.fillHeight: false
                        onAccepted: root.submit()
                    }
                    PasswordField {
                        id: repeatField
                        visible: root.mode === "create"
                        Layout.fillWidth: true
                        Layout.fillHeight: false
                        onAccepted: root.submit()
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: warningLayout.implicitHeight + 24
                        visible: root.mode === "create"
                        radius: Math.min(4, theme.radius)
                        color: theme.elevated
                        ColumnLayout {
                            id: warningLayout
                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.top: parent.top
                            anchors.margins: 12
                            spacing: 4
                            Label {
                                Layout.fillWidth: true
                                wrapMode: Text.WordWrap
                                color: theme.warning
                                font.pixelSize: Math.round(12 * backend.textSizePercent / 100)
                                text: qsTr("Never edit files inside the cipher folder.")
                            }
                            Label {
                                Layout.fillWidth: true
                                wrapMode: Text.WordWrap
                                color: theme.muted
                                font.pixelSize: Math.round(12 * backend.textSizePercent / 100)
                                text: qsTr("If you lose this password, your files cannot be recovered.")
                            }
                            Label {
                                Layout.fillWidth: true
                                wrapMode: Text.WordWrap
                                color: theme.muted
                                font.pixelSize: Math.round(12 * backend.textSizePercent / 100)
                                text: qsTr("Back up gocryptfs.conf.")
                            }
                        }
                    }

                    Label {
                        visible: Strings.warningText(root.validation.warning || "").length > 0
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                        color: theme.warning
                        font.pixelSize: Math.round(12 * backend.textSizePercent / 100)
                        text: Strings.warningText(root.validation.warning || "")
                    }
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: false
            spacing: 10
            Button {
                Layout.fillWidth: true
                Layout.fillHeight: false
                text: root.mode === "create" ? qsTr("Create") : qsTr("Open")
                highlighted: true
                enabled: !backend.busy && root.validation.ok === true
                onClicked: root.submit()
            }
            Button {
                flat: true
                text: qsTr("Cancel")
                onClicked: root.cancelRequested()
            }
        }
        Label {
            id: errorText
            Layout.fillWidth: true
            visible: text.length > 0
            color: theme.danger
            font.pixelSize: Math.round(12 * backend.textSizePercent / 100)
            text: ""
        }
    }

    function prefills(cipher, mount, name) {
        cipherField.text = cipher
        mountField.text = mount
        nameField.text = name
        revalidate()
    }
}
