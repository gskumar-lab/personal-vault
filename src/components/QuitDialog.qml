import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

Dialog {
    id: root
    title: qsTr("Lock and quit")
    modal: true
    focus: true
    width: Math.min(420, parent ? parent.width - 32 : 420)
    standardButtons: Dialog.NoButton
    padding: 20

    Material.theme: Material.Dark
    Material.accent: theme.accent
    Material.background: theme.background
    Material.foreground: theme.foreground

    signal lockAndQuitRequested()
    signal cancelled()

    // Escape can be handled by the Dialog itself instead of the global
    // shortcut; route both paths through the same cleanup.
    onRejected: root.cancelled()

    // Width-only content lets the dialog derive its height from the labels and
    // buttons.
    ColumnLayout {
        width: parent.width
        spacing: 14
        Label {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            color: theme.foreground
            text: qsTr("Lock vault when the app closes")
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            Item { Layout.fillWidth: true }
            Button {
                objectName: "quitLockButton"
                text: qsTr("Lock and quit")
                highlighted: true
                focus: true
                onClicked: root.lockAndQuitRequested()
            }
            Button {
                objectName: "quitCancelButton"
                flat: true
                text: qsTr("Cancel")
                onClicked: root.cancelled()
            }
        }
    }
}
