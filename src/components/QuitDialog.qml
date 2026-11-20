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

    signal lockAndQuitRequested()
    signal cancelled()

    ColumnLayout {
        anchors.fill: parent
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
            Button {
                text: qsTr("Lock and quit")
                onClicked: root.lockAndQuitRequested()
            }
            Button {
                flat: true
                text: qsTr("Cancel")
                onClicked: root.cancelled()
            }
        }
    }
}
