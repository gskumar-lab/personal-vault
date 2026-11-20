import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

RowLayout {
    id: root
    spacing: 8

    property string labelText: ""
    property string pathText: ""
    signal copied()

    Label {
        text: root.labelText
        color: theme.muted
        font.pixelSize: Math.round(13 * backend.textSizePercent / 100)
        Layout.preferredWidth: Math.round(62 * backend.textSizePercent / 100)
    }
    TextInput {
        Layout.fillWidth: true
        text: root.pathText
        color: theme.foreground
        font.pixelSize: Math.round(13 * backend.textSizePercent / 100)
        font.family: "monospace"
        readOnly: true
        selectByMouse: true
        Accessible.name: root.labelText + " " + root.pathText
    }
    ToolButton {
        objectName: "pathCopyButton"
        text: qsTr("Copy")
        flat: true
        Layout.preferredWidth: Math.round(70 * backend.textSizePercent / 100)
        Accessible.name: qsTr("Copy")
        onClicked: {
            backend.copyToClipboard(root.pathText)
            root.copied()
        }
    }
}
