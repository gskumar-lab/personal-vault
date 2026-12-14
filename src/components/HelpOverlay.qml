import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

Dialog {
    id: root
    title: qsTr("Keyboard shortcuts")
    modal: true
    focus: true
    width: Math.round(Math.min(460 * backend.textSizePercent / 100,
                               parent ? parent.width - 32 : 460))
    anchors.centerIn: Overlay.overlay
    standardButtons: Dialog.Close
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

    readonly property var rows: [
        [qsTr("Primary action"), "Space"],
        [qsTr("Submit"), "Enter"],
        [qsTr("Lock vault"), "L"],
        [qsTr("Open in Files"), "O"],
        [qsTr("Create vault"), "C"],
        [qsTr("Change locations"), "E"],
        [qsTr("Migration"), "M"],
        [qsTr("Settings"), "S"],
        [qsTr("Larger text"), "Ctrl+="],
        [qsTr("Smaller text"), "Ctrl+-"],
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
                    implicitWidth: label.implicitWidth + Math.round(14 * backend.textSizePercent / 100)
                    implicitHeight: Math.round(24 * backend.textSizePercent / 100)
                    Label {
                        id: label
                        anchors.centerIn: parent
                        color: theme.muted
                        font.family: "monospace"
                        font.pixelSize: Math.round(12 * backend.textSizePercent / 100)
                        text: modelData[1]
                    }
                }
            }
        }
    }
}
