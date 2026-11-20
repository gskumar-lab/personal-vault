import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

Dialog {
    id: root
    title: qsTr("Keyboard shortcuts")
    modal: true
    focus: true
    width: Math.min(460, parent ? parent.width - 32 : 460)
    standardButtons: Dialog.Close
    padding: 20

    Material.theme: Material.Dark
    Material.accent: theme.accent
    Material.background: theme.background
    Material.foreground: theme.foreground

    readonly property var rows: [
        [qsTr("Primary action"), "Space"],
        [qsTr("Submit"), "Enter"],
        [qsTr("Lock vault"), "L"],
        [qsTr("Open in Files"), "O"],
        [qsTr("Create vault"), "C"],
        [qsTr("Change locations"), "E"],
        [qsTr("Settings"), "S"],
        [qsTr("Keyboard shortcuts"), "? / F1"],
        [qsTr("Close"), "Esc"],
        [qsTr("Quit"), "Q"]
    ]

    // Let the dialog size itself from the rows instead of anchoring content to
    // the parent, which would clip the shortcut list.
    ColumnLayout {
        width: parent.width
        spacing: 6
        Repeater {
            model: root.rows
            RowLayout {
                Layout.fillWidth: true
                Label {
                    Layout.fillWidth: true
                    color: theme.foreground
                    text: modelData[0]
                }
                Rectangle {
                    radius: Math.min(4, theme.radius)
                    color: theme.elevated
                    implicitWidth: label.implicitWidth + 14
                    implicitHeight: 24
                    Label {
                        id: label
                        anchors.centerIn: parent
                        color: theme.muted
                        font.family: "monospace"
                        font.pixelSize: 12
                        text: modelData[1]
                    }
                }
            }
        }
    }
}
