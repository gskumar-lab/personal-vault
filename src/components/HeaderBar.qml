import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

Rectangle {
    id: root
    height: 64
    color: theme.surface

    property string title: qsTr("Vault")
    property string statusText: qsTr("Locked")
    property string statusTone: "muted"

    signal helpRequested()

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 20
        anchors.rightMargin: 16
        spacing: 12

        Image {
            source: "qrc:/gocryptfs-ui.svg"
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
                font.pixelSize: 11
                color: theme.muted
            }
            Label {
                text: root.title
                font.pixelSize: 16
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
            text: "?"
            font.pixelSize: 16
            flat: true
            Accessible.name: qsTr("Keyboard shortcuts")
            onClicked: root.helpRequested()
        }
    }
}
