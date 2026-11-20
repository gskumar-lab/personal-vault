import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

Rectangle {
    id: root
    implicitWidth: row.implicitWidth + 20
    implicitHeight: 30
    radius: Math.min(4, theme.radius)
    color: theme.elevated
    border.width: 1
    border.color: theme.elevated

    property string text: qsTr("Locked")
    property string tone: "muted"

    RowLayout {
        id: row
        anchors.centerIn: parent
        spacing: 7
        Rectangle {
            width: 8
            height: 8
            radius: 4
            color: root.tone === "success" ? theme.success : root.tone === "warning" ? theme.warning : root.tone === "danger" ? theme.danger : theme.muted
        }
        Label {
            text: root.text
            font.pixelSize: Math.round(13 * backend.textSizePercent / 100)
            color: theme.foreground
            Accessible.name: root.text
        }
    }
}
