import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

Dialog {
    id: root
    title: qsTr("Forget vault")
    modal: true
    focus: true
    width: Math.min(440, parent ? parent.width - 32 : 440)
    standardButtons: Dialog.NoButton
    padding: 20

    Material.theme: Material.Dark
    Material.accent: theme.accent
    Material.background: theme.background
    Material.foreground: theme.foreground

    signal forgetRequested()
    signal cancelled()

    onRejected: root.cancelled()

    // Auto-sized dialogs need a width-only layout; anchoring to the parent
    // would collapse the content and leave only the title visible.
    ColumnLayout {
        width: parent.width
        spacing: 14
        Label {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            color: theme.foreground
            text: qsTr("Forget this vault in the app?")
        }
        Label {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            color: theme.muted
            font.pixelSize: Math.round(13 * backend.textSizePercent / 100)
            text: qsTr("The encrypted files are not deleted. You can open the vault again with its paths and password.")
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            Item { Layout.fillWidth: true }
            Button {
                objectName: "forgetConfirmButton"
                flat: true
                focus: true
                Material.foreground: theme.danger
                text: qsTr("Forget vault")
                onClicked: root.forgetRequested()
            }
            Button {
                objectName: "forgetCancelButton"
                flat: true
                text: qsTr("Cancel")
                onClicked: root.cancelled()
            }
        }
    }
}
