import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

Popup {
    id: root
    width: Math.min(360, parent ? parent.width - 40 : 360)
    height: 42
    modal: false
    focus: false
    padding: 0
    closePolicy: Popup.NoAutoClose

    property string message: ""

    function show(text) {
        root.message = text
        open()
        timer.restart()
    }

    Timer {
        id: timer
        interval: 2400
        onTriggered: root.close()
    }

    Rectangle {
        anchors.fill: parent
        radius: Math.min(4, theme.radius)
        color: theme.elevated
        border.width: 1
        border.color: theme.accent
        Label {
            anchors.centerIn: parent
            width: parent.width - 20
            horizontalAlignment: Text.AlignHCenter
            elide: Text.ElideRight
            color: theme.foreground
            font.pixelSize: Math.round(13 * backend.textSizePercent / 100)
            text: root.message
        }
    }

    Component.onCompleted: {
        x = (parent ? parent.width : 0) / 2 - width / 2
        y = (parent ? parent.height : 0) - height - 24
    }
}
