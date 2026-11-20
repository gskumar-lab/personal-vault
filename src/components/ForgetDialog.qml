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

    signal forgetRequested()
    signal cancelled()

    ColumnLayout {
        anchors.fill: parent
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
            font.pixelSize: 13
            text: qsTr("The encrypted files are not deleted. You can open the vault again with its paths and password.")
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            Button {
                text: qsTr("Forget vault")
                onClicked: root.forgetRequested()
            }
            Button {
                flat: true
                text: qsTr("Cancel")
                onClicked: root.cancelled()
            }
        }
    }
}
