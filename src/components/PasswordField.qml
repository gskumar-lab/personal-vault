import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

RowLayout {
    id: root
    spacing: 4

    property alias text: field.text
    property bool revealed: false
    signal accepted()

    function clear() {
        field.text = ""
        revealed = false
    }
    function focusField() { field.forceActiveFocus() }
    function clearFocus() { field.focus = false }

    TextField {
        id: field
        objectName: "passwordTextField"
        Layout.fillWidth: true
        placeholderText: qsTr("Password")
        echoMode: root.revealed ? TextInput.Normal : TextInput.Password
        inputMethodHints: Qt.ImhHiddenText | Qt.ImhSensitiveData |
                          Qt.ImhNoPredictiveText | Qt.ImhNoAutoUppercase
        Accessible.name: qsTr("Password")
        onAccepted: root.accepted()
        onActiveFocusChanged: backend.textInputActive = activeFocus
    }
    ToolButton {
        flat: true
        text: root.revealed ? qsTr("Hide password") : qsTr("Show password")
        Accessible.name: text
        onClicked: root.revealed = !root.revealed
    }
}
