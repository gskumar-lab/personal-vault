import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

Dialog {
    id: root
    title: qsTr("The vault is in use")
    modal: true
    focus: true
    width: Math.round(Math.min(520 * backend.textSizePercent / 100,
                              parent ? parent.width - 32 : 520))
    height: Math.min(480, parent ? parent.height - 32 : 480)
    anchors.centerIn: Overlay.overlay
    standardButtons: Dialog.NoButton
    padding: 20

    background: Rectangle {
        color: theme.surface
        radius: Math.min(8, theme.radius)
        border.width: 1
        border.color: theme.elevated
    }
    Overlay.modal: Rectangle { color: Qt.rgba(0, 0, 0, 0.65) }

    Material.theme: Material.Dark
    Material.accent: theme.accent
    Material.background: theme.background
    Material.foreground: theme.foreground

    signal retryRequested()
    signal forceRequested()
    signal cancelled()

    onRejected: root.cancelled()

    ColumnLayout {
        anchors.fill: parent
        spacing: 10

        Label {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            color: theme.foreground
            text: qsTr("Close the apps using the vault and try again.")
        }
        Label {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            color: theme.muted
            font.pixelSize: Math.round(12 * backend.textSizePercent / 100)
            text: backend.holderCount > backend.holders.length
                  ? qsTr("%1 processes are using the vault.").arg(backend.holderCount)
                  : ""
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            color: theme.surface
            border.width: 1
            border.color: theme.elevated
            radius: Math.min(4, theme.radius)

            ListView {
                anchors.fill: parent
                anchors.margins: 8
                clip: true
                model: backend.holders
                delegate: Item {
                    width: ListView.view.width
                    height: 36
                    RowLayout {
                        anchors.fill: parent
                        Label {
                            text: modelData.pid
                            color: theme.muted
                            font.family: "monospace"
                            font.pixelSize: Math.round(12 * backend.textSizePercent / 100)
                            Layout.preferredWidth: 56
                        }
                        Label {
                            Layout.fillWidth: true
                            text: modelData.name
                            color: theme.foreground
                            elide: Text.ElideRight
                        }
                    }
                }
            }
        }

        CheckBox {
            id: understood
            Layout.fillWidth: true
            text: qsTr("I understand")
            checked: false
        }
        Label {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            color: theme.warning
            font.pixelSize: Math.round(12 * backend.textSizePercent / 100)
            text: qsTr("A forced unmount can interrupt apps and lose unsaved data.")
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: false
            spacing: 8
            Button {
                objectName: "lockBlockedRetryButton"
                text: qsTr("Retry")
                highlighted: true
                focus: true
                onClicked: root.retryRequested()
            }
            Button {
                objectName: "lockBlockedForceButton"
                flat: true
                Material.foreground: theme.danger
                text: qsTr("Force lock")
                enabled: understood.checked
                onClicked: root.forceRequested()
            }
            Item { Layout.fillWidth: true }
            Button {
                objectName: "lockBlockedCancelButton"
                flat: true
                text: qsTr("Cancel")
                onClicked: root.cancelled()
            }
        }
    }
}
