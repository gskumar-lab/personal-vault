import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

Rectangle {
    id: root
    color: "transparent"

    signal lockRequested()
    signal toast(string kind, string detail)

    function openFolder() { backend.openVaultFolder() }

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
            Layout.fillHeight: true
            radius: Math.min(4, theme.radius)
            color: theme.surface
            border.width: 1
            border.color: theme.success

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 20
                spacing: 14

                RowLayout {
                    Layout.fillWidth: true
                    Layout.fillHeight: false
                    Rectangle {
                        width: 10
                        height: 10
                        radius: 5
                        color: theme.success
                    }
                    Label {
                        Layout.fillWidth: true
                        color: theme.success
                        font.pixelSize: Math.round(15 * backend.textSizePercent / 100)
                        text: qsTr("Unlocked for %1").arg(formatDuration(backend.unlockedSeconds))
                    }
                }

                PathRow {
                    Layout.fillWidth: true
                    Layout.fillHeight: false
                    labelText: qsTr("Mount")
                    pathText: backend.mountDir
                    onCopied: root.toast("copied", "")
                }

                Label {
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    color: theme.muted
                    font.pixelSize: Math.round(13 * backend.textSizePercent / 100)
                    text: qsTr("Files are decrypted on the fly. Changes are written back encrypted.")
                }

                Item { Layout.fillHeight: true }

                Button {
                    Layout.fillWidth: true
                    Layout.fillHeight: false
                    text: qsTr("Open in Files")
                    highlighted: true
                    onClicked: root.openFolder()
                }
                Button {
                    Layout.fillWidth: true
                    flat: true
                    text: qsTr("Lock vault")
                    enabled: !backend.busy
                    onClicked: root.lockRequested()
                }
            }
        }
    }

    function formatDuration(seconds) {
        var minutes = Math.floor(seconds / 60)
        var remainder = seconds % 60
        if (minutes === 0)
            return remainingText(remainder)
        return qsTr("%1 min %2 s").arg(minutes).arg(remainder)
    }
    function remainingText(seconds) { return qsTr("%1 s").arg(seconds) }
}
