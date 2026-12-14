import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

Rectangle {
    id: root
    visible: backend.busy
    color: theme.background

    property string label: {
        switch (backend.busyAction) {
        case "unlock": return qsTr("Unlocking…")
        case "lock": return qsTr("Locking…")
        case "create": return qsTr("Creating…")
        case "repair": return qsTr("Repairing…")
        case "backup": return qsTr("Creating backup…")
        case "restore": return qsTr("Restoring backup…")
        default: return qsTr("Please wait…")
        }
    }

    ColumnLayout {
        anchors.centerIn: parent
        spacing: 16
        BusyIndicator {
            Layout.alignment: Qt.AlignHCenter
            running: root.visible
            Material.accent: theme.accent
        }
        Label {
            Layout.alignment: Qt.AlignHCenter
            color: theme.foreground
            font.pixelSize: Math.round(15 * backend.textSizePercent / 100)
            text: root.label
        }
    }
}
