import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

Dialog {
    id: root
    title: qsTr("Lock and quit")
    modal: true
    focus: true
    width: Math.round(Math.min(520 * backend.textSizePercent / 100,
                              parent ? parent.width - 32 : 520))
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

    signal lockAndQuitRequested()
    signal keepOpenAndQuitRequested()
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
            text: qsTr("Lock the vault before closing, or leave it unlocked in the background?")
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
                objectName: "quitKeepOpenButton"
                flat: true
                text: qsTr("Keep open and quit")
                onClicked: root.keepOpenAndQuitRequested()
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
