import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

import "../strings.js" as Strings

Rectangle {
    id: root
    implicitHeight: content.implicitHeight + 20
    color: "transparent"

    property string code: backend.errorKind
    property string detail: backend.errorDetail

    Rectangle {
        anchors.fill: parent
        radius: Math.min(4, theme.radius)
        color: theme.danger
        opacity: 0.16
        border.width: 1
        border.color: theme.danger
    }

    RowLayout {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.margins: 10
        spacing: 10
        ColumnLayout {
            id: content
            Layout.fillWidth: true
            spacing: 2
            Label {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                color: theme.foreground
                font.pixelSize: Math.round(14 * backend.textSizePercent / 100)
                text: Strings.errorText(root.code).replace("%1", root.detail)
                Accessible.name: text
            }
            Label {
                visible: backend.errorCanCopy && root.detail.length > 0 && root.detail.length < 300
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                color: theme.muted
                font.pixelSize: Math.round(11 * backend.textSizePercent / 100)
                text: root.detail
            }
        }
        ToolButton {
            flat: true
            text: qsTr("Dismiss")
            Accessible.name: text
            onClicked: backend.clearError()
        }
    }
}
