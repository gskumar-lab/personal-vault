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
    readonly property real fieldLabelWidth: Math.round(100 * backend.textSizePercent / 100)
    readonly property real fieldButtonWidth: Math.round(92 * backend.textSizePercent / 100)

    signal cancelRequested()
    signal created(string cipher, string mount, string name, string password)
    signal opened(string cipher, string mount, string name)
    signal locationsSaved(string cipher, string mount, string name)

    function clearFocus() {
        cipherField.focus = false
        mountField.focus = false
        nameField.focus = false
        passwordField.clearFocus()
        repeatField.clearFocus()
    }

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
        } else if (root.mode === "locations") {
            root.locationsSaved(cipherField.text, mountField.text, nameField.text)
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
            id: titleLabel
            objectName: "formTitle"
            Layout.fillWidth: true
            color: theme.foreground
            font.pixelSize: Math.round(20 * backend.textSizePercent / 100)
            font.bold: true
            text: root.mode === "create" ? qsTr("Create a vault")
                  : root.mode === "locations" ? qsTr("Change vault locations")
                  : qsTr("Open an existing vault")
        }
        Label {
            Layout.fillWidth: true
            visible: root.mode === "locations"
            wrapMode: Text.WordWrap
            color: theme.muted
            font.pixelSize: Math.round(12 * backend.textSizePercent / 100)
            text: qsTr("Choose the existing cipher folder and where it should be mounted.")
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

                    ColumnLayout {
                        Layout.fillWidth: true
                        Layout.fillHeight: false
                        spacing: 4
                        RowLayout {
                            Layout.fillWidth: true
                            Layout.fillHeight: false
                            spacing: 8
                            Label {
                                text: qsTr("Cipher folder")
                                color: theme.foreground
                                Layout.preferredWidth: root.fieldLabelWidth
                            }
                            TextField {
                                id: cipherField
                                objectName: "cipherTextField"
                                Layout.fillWidth: true
                                placeholderText: qsTr("Cipher folder")
                                inputMethodHints: Qt.ImhNoPredictiveText
                                onTextChanged: root.revalidate()
                                onAccepted: root.submit()
                                onActiveFocusChanged: backend.textInputActive = activeFocus
                                Accessible.name: qsTr("Cipher folder")
                            }
                            Button {
                                objectName: "cipherBrowseButton"
                                flat: true
                                text: qsTr("Browse…")
                                Layout.preferredWidth: root.fieldButtonWidth
                                onClicked: backend.browseDirectory("cipher")
                            }
                        }
                        Label {
                            visible: Strings.validationText(root.validation.cipherError || "").length > 0
                            color: theme.danger
                            font.pixelSize: Math.round(12 * backend.textSizePercent / 100)
                            Layout.leftMargin: root.fieldLabelWidth + 8
                            text: Strings.validationText(root.validation.cipherError || "")
                        }
                    }
                    ColumnLayout {
                        Layout.fillWidth: true
                        Layout.fillHeight: false
                        spacing: 4
                        RowLayout {
                            Layout.fillWidth: true
                            Layout.fillHeight: false
                            spacing: 8
                            Label {
                                text: qsTr("Mount folder")
                                color: theme.foreground
                                Layout.preferredWidth: root.fieldLabelWidth
                            }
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
                                objectName: "mountBrowseButton"
                                flat: true
                                text: qsTr("Browse…")
                                Layout.preferredWidth: root.fieldButtonWidth
                                onClicked: backend.browseDirectory("mount")
                            }
                        }
                        Label {
                            visible: Strings.validationText(root.validation.mountError || "").length > 0
                            color: theme.danger
                            font.pixelSize: Math.round(12 * backend.textSizePercent / 100)
                            Layout.leftMargin: root.fieldLabelWidth + 8
                            text: Strings.validationText(root.validation.mountError || "")
                        }
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        Layout.fillHeight: false
                        spacing: 8
                        Label {
                            text: qsTr("Vault name")
                            color: theme.foreground
                            Layout.preferredWidth: root.fieldLabelWidth
                        }
                        TextField {
                            id: nameField
                            Layout.fillWidth: true
                            placeholderText: qsTr("Vault name")
                            onAccepted: root.submit()
                            onActiveFocusChanged: backend.textInputActive = activeFocus
                            Accessible.name: qsTr("Vault name")
                        }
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
                objectName: "formPrimaryButton"
                Layout.fillWidth: true
                Layout.fillHeight: false
                Layout.preferredWidth: Math.round(180 * backend.textSizePercent / 100)
                text: root.mode === "create" ? qsTr("Create")
                      : root.mode === "locations" ? qsTr("Save locations")
                      : qsTr("Open")
                highlighted: true
                enabled: !backend.busy && root.validation.ok === true
                onClicked: root.submit()
            }
            Button {
                objectName: "formSecondaryButton"
                Layout.fillWidth: true
                Layout.fillHeight: false
                Layout.preferredWidth: Math.round(180 * backend.textSizePercent / 100)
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
