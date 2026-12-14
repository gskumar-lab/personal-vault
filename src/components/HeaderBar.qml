import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

Rectangle {
    id: root
    height: Math.round(64 * backend.textSizePercent / 100)
    color: theme.surface

    property string title: qsTr("Vault")
    property string statusText: qsTr("Locked")
    property string statusTone: "muted"

    signal helpRequested()
    signal migrationRequested()
    signal settingsRequested()

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 20
        anchors.rightMargin: 16
        spacing: 12

        Image {
            source: "qrc:/personal-vault.svg"
            width: 30
            height: 30
            sourceSize.width: 60
            sourceSize.height: 60
            fillMode: Image.PreserveAspectFit
            Accessible.name: qsTr("Vault")
        }
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 0
            Label {
                text: qsTr("Vault")
                font.pixelSize: Math.round(11 * backend.textSizePercent / 100)
                color: theme.muted
            }
            Label {
                text: root.title
                font.pixelSize: Math.round(16 * backend.textSizePercent / 100)
                font.bold: true
                color: theme.foreground
                elide: Text.ElideRight
                Layout.fillWidth: true
            }
        }
        StatusPill {
            text: root.statusText
            tone: root.statusTone
        }
        ToolButton {
            objectName: "migrationButton"
            text: qsTr("Migration")
            font.pixelSize: Math.round(12 * backend.textSizePercent / 100)
            flat: true
            Accessible.name: qsTr("Migration")
            onClicked: root.migrationRequested()
        }
        ToolButton {
            objectName: "settingsButton"
            text: qsTr("Settings")
            font.pixelSize: Math.round(12 * backend.textSizePercent / 100)
            flat: true
            Accessible.name: qsTr("Settings")
            onClicked: root.settingsRequested()
        }
        ToolButton {
            text: "?"
            font.pixelSize: Math.round(16 * backend.textSizePercent / 100)
            flat: true
            Accessible.name: qsTr("Keyboard shortcuts")
            onClicked: root.helpRequested()
        }
    }
}
