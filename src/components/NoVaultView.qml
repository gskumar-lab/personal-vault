import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

Rectangle {
    id: root
    color: "transparent"

    signal createRequested()
    signal openRequested()
    signal restoreRequested()
    signal useExistingRequested()
    signal forgetRequested()
    signal quitRequested()

    ColumnLayout {
        anchors.centerIn: parent
        width: Math.min(520, parent.width - 48)
        spacing: 14

        Label {
            Layout.alignment: Qt.AlignHCenter
            text: "🔒"
            font.pixelSize: Math.round(52 * backend.textSizePercent / 100)
            Accessible.name: qsTr("No vault")
        }
        Label {
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
            color: theme.foreground
            font.pixelSize: Math.round(26 * backend.textSizePercent / 100)
            font.bold: true
            text: backend.vaultMissing ? qsTr("Vault not found") : qsTr("No vault here")
        }
        Label {
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
            color: theme.muted
            font.pixelSize: Math.round(14 * backend.textSizePercent / 100)
            text: backend.vaultMissing
                  ? qsTr("The vault folder may be on an unmounted drive.")
                  : qsTr("Create a new encrypted vault or open one that already exists.")
        }

        Rectangle {
            visible: backend.existingVaultDetected
            Layout.fillWidth: true
            implicitHeight: existingRow.implicitHeight + 24
            radius: Math.min(4, theme.radius)
            color: theme.elevated
            border.width: 1
            border.color: theme.accent
            RowLayout {
                id: existingRow
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.top: parent.top
                anchors.margins: 12
                Label {
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    color: theme.foreground
                    text: qsTr("Existing vault found")
                }
                Button {
                    flat: true
                    text: qsTr("Use it")
                    onClicked: root.useExistingRequested()
                }
                Button {
                    flat: true
                    text: qsTr("Dismiss")
                    onClicked: backend.dismissExistingNotice()
                }
            }
        }

        Rectangle {
            visible: backend.legacyImported
            Layout.fillWidth: true
            implicitHeight: legacyRow.implicitHeight + 24
            radius: Math.min(4, theme.radius)
            color: theme.elevated
            border.width: 1
            border.color: theme.accent
            RowLayout {
                id: legacyRow
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.top: parent.top
                anchors.margins: 12
                Label {
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    color: theme.foreground
                    text: qsTr("Imported locations from gocryptfs-tui.")
                }
                Button {
                    flat: true
                    text: qsTr("Dismiss")
                    onClicked: backend.dismissLegacyNotice()
                }
            }
        }

        RowLayout {
            Layout.alignment: Qt.AlignHCenter
            spacing: 10
            Button {
                text: qsTr("Create a vault")
                highlighted: true
                onClicked: root.createRequested()
            }
            Button {
                flat: true
                text: qsTr("Open an existing vault")
                onClicked: root.openRequested()
            }
            Button {
                flat: true
                text: qsTr("Quit")
                onClicked: root.quitRequested()
            }
        }
        Button {
            objectName: "noVaultRestoreButton"
            Layout.alignment: Qt.AlignHCenter
            flat: true
            text: qsTr("Restore from backup")
            onClicked: root.restoreRequested()
        }
        Button {
            visible: backend.vaultMissing
            Layout.alignment: Qt.AlignHCenter
            flat: true
            text: qsTr("Forget vault")
            onClicked: root.forgetRequested()
        }
    }
}
