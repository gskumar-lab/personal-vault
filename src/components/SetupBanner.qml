import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

Rectangle {
    id: root
    implicitHeight: content.implicitHeight + 24
    radius: Math.min(4, theme.radius)
    color: theme.surface
    border.width: 1
    border.color: theme.warning

    property string command: "omarchy pkg add gocryptfs"

    ColumnLayout {
        id: content
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.margins: 12
        spacing: 8
        Label {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            color: theme.foreground
            font.pixelSize: Math.round(14 * backend.textSizePercent / 100)
            text: !backend.gocryptfsAvailable
                  ? qsTr("gocryptfs is not installed.")
                  : qsTr("FUSE is not available.")
        }
        TextEdit {
            visible: !backend.gocryptfsAvailable
            Layout.fillWidth: true
            readOnly: true
            color: theme.muted
            font.family: "monospace"
            font.pixelSize: Math.round(12 * backend.textSizePercent / 100)
            selectByMouse: true
            text: root.command
        }
        RowLayout {
            spacing: 8
            Button {
                visible: !backend.gocryptfsAvailable
                text: qsTr("Open terminal to install")
                highlighted: true
                onClicked: backend.launchInstaller()
            }
            Button {
                visible: !backend.gocryptfsAvailable
                flat: true
                text: qsTr("Copy command")
                onClicked: {
                    backend.copyToClipboard(root.command)
                    root.toast("copied", "")
                }
            }
            Button {
                flat: true
                text: qsTr("Refresh")
                onClicked: backend.refresh()
            }
        }
    }

    signal toast(string kind, string detail)
}
