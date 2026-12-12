import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

Dialog {
    id: root
    title: qsTr("Settings")
    modal: true
    focus: true
    width: Math.round(Math.min(560 * backend.textSizePercent / 100,
                              parent ? parent.width - 32 : 560))
    height: Math.round(Math.min(760, parent ? parent.height - 32 : 760))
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

    // Dialogs live in the window overlay, so Material values do not inherit
    // from ApplicationWindow.
    Material.theme: Material.Dark
    Material.accent: theme.accent
    Material.background: theme.background
    Material.foreground: theme.foreground

    signal forgetRequested()
    signal changeLocationsRequested()
    signal toast(string kind, string detail)

    readonly property var idleOptions: [0, 5, 15, 30, 60]
    property string diagnosticsText: ""

    function refreshDiagnostics() {
        diagnosticsText = backend.copyDiagnostics()
    }

    Component.onCompleted: refreshDiagnostics()
    onOpened: refreshDiagnostics()

    Flickable {
        anchors.fill: parent
        contentWidth: width
        contentHeight: content.implicitHeight
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

        ColumnLayout {
            id: content
            width: parent.width
            spacing: 12

            RowLayout {
                Layout.fillWidth: true
                Layout.fillHeight: false
                Label {
                    Layout.fillWidth: true
                    text: qsTr("Notifications")
                    color: theme.foreground
                }
                Switch {
                    checked: backend.notificationsEnabled
                    onToggled: backend.setSetting("notifications", checked)
                    Accessible.name: qsTr("Notifications")
                }
            }
            RowLayout {
                Layout.fillWidth: true
                Layout.fillHeight: false
                Label {
                    Layout.fillWidth: true
                    text: qsTr("Lock when the screen locks")
                    color: theme.foreground
                    wrapMode: Text.WordWrap
                }
                Switch {
                    checked: backend.lockOnSessionLock
                    onToggled: backend.setSetting("lockOnSessionLock", checked)
                    Accessible.name: qsTr("Lock when the screen locks")
                }
            }
            RowLayout {
                Layout.fillWidth: true
                Layout.fillHeight: false
                Label {
                    Layout.fillWidth: true
                    text: qsTr("Keep vault open when closing")
                    color: theme.foreground
                    wrapMode: Text.WordWrap
                }
                Switch {
                    objectName: "keepOpenOnQuitSwitch"
                    checked: backend.keepOpenOnQuit
                    onToggled: backend.setSetting("keepOpenOnQuit", checked)
                    Accessible.name: qsTr("Keep vault open when closing")
                }
            }
            RowLayout {
                Layout.fillWidth: true
                Layout.fillHeight: false
                Label {
                    Layout.fillWidth: true
                    text: qsTr("Lock after inactivity")
                    color: theme.foreground
                }
                ComboBox {
                    model: [qsTr("Never"), qsTr("%n minutes", "", 5), qsTr("%n minutes", "", 15),
                            qsTr("%n minutes", "", 30), qsTr("%n minutes", "", 60)]
                    currentIndex: {
                        var idx = root.idleOptions.indexOf(backend.idleLockMinutes)
                        return idx < 0 ? 0 : idx
                    }
                    onActivated: backend.setSetting("idleLockMinutes", root.idleOptions[index])
                }
            }
            Label {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                color: theme.muted
                font.pixelSize: Math.round(11 * backend.textSizePercent / 100)
                text: qsTr("Idle lock applies on the next unlock. Open files can prevent idling.")
            }
            RowLayout {
                Layout.fillWidth: true
                Layout.fillHeight: false
                Label {
                    Layout.fillWidth: true
                    text: qsTr("Text size")
                    color: theme.foreground
                }
                Button {
                    objectName: "textSizeDecrease"
                    flat: true
                    text: "-"
                    Accessible.name: qsTr("Decrease text size")
                    onClicked: backend.setSetting("textSizePercent", backend.textSizePercent - 10)
                }
                Label {
                    objectName: "textSizeValue"
                    text: backend.textSizePercent + "%"
                    color: theme.foreground
                    Layout.minimumWidth: Math.round(46 * backend.textSizePercent / 100)
                    horizontalAlignment: Text.AlignHCenter
                }
                Button {
                    objectName: "textSizeIncrease"
                    flat: true
                    text: "+"
                    Accessible.name: qsTr("Increase text size")
                    onClicked: backend.setSetting("textSizePercent", backend.textSizePercent + 10)
                }
            }
            Label {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                color: theme.muted
                font.pixelSize: Math.round(11 * backend.textSizePercent / 100)
                text: qsTr("Use Ctrl+= and Ctrl+- to change text size from anywhere.")
            }

            Label {
                Layout.fillWidth: true
                visible: backend.hasVault
                color: theme.foreground
                font.pixelSize: Math.round(14 * backend.textSizePercent / 100)
                font.bold: true
                text: qsTr("Vault locations")
            }
            RowLayout {
                Layout.fillWidth: true
                Layout.fillHeight: false
                visible: backend.hasVault
                Label {
                    Layout.fillWidth: true
                    elide: Text.ElideMiddle
                    color: theme.muted
                    font.pixelSize: Math.round(12 * backend.textSizePercent / 100)
                    text: backend.cipherDir
                    MouseArea {
                        anchors.fill: parent
                        hoverEnabled: true
                        ToolTip.visible: containsMouse && parent.text.length > 0
                        ToolTip.text: parent.text
                    }
                }
                Button {
                    flat: true
                    text: qsTr("Change locations")
                    onClicked: root.changeLocationsRequested()
                }
            }
            Label {
                Layout.fillWidth: true
                visible: backend.hasVault
                elide: Text.ElideMiddle
                color: theme.muted
                font.pixelSize: Math.round(12 * backend.textSizePercent / 100)
                text: backend.mountDir
                MouseArea {
                    anchors.fill: parent
                    hoverEnabled: true
                    ToolTip.visible: containsMouse && parent.text.length > 0
                    ToolTip.text: parent.text
                }
            }
            Rectangle {
                Layout.fillWidth: true
                implicitHeight: warningLayout.implicitHeight + 20
                visible: backend.hasVault
                radius: Math.min(4, theme.radius)
                color: theme.elevated
                ColumnLayout {
                    id: warningLayout
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.top: parent.top
                    anchors.margins: 10
                    spacing: 3
                    Label {
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                        color: theme.warning
                        font.pixelSize: Math.round(12 * backend.textSizePercent / 100)
                        text: qsTr("Never edit files inside the cipher folder.")
                    }
                    Label {
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                        color: theme.muted
                        font.pixelSize: Math.round(12 * backend.textSizePercent / 100)
                        text: qsTr("If you lose this password, your files cannot be recovered. Back up gocryptfs.conf.")
                    }
                }
            }

            Label {
                Layout.fillWidth: true
                color: theme.foreground
                font.pixelSize: Math.round(14 * backend.textSizePercent / 100)
                font.bold: true
                text: qsTr("Diagnostics")
            }
            ScrollView {
                Layout.fillWidth: true
                Layout.preferredHeight: 130
                TextArea {
                    id: diagnostics
                    objectName: "diagnosticsText"
                    readOnly: true
                    wrapMode: Text.WordWrap
                    font.family: "monospace"
                    font.pixelSize: Math.round(11 * backend.textSizePercent / 100)
                    text: root.diagnosticsText
                    color: theme.foreground
                    onActiveFocusChanged: backend.textInputActive = activeFocus
                }
            }
            RowLayout {
                Layout.fillWidth: true
                Layout.fillHeight: false
                Button {
                    flat: true
                    text: qsTr("Copy command")
                    onClicked: {
                        backend.copyToClipboard(backend.copyDiagnostics())
                        root.toast("copied", "")
                    }
                }
                Item { Layout.fillWidth: true }
                Button {
                    flat: true
                    Material.foreground: theme.danger
                    text: qsTr("Forget vault")
                    onClicked: root.forgetRequested()
                }
            }
        }
    }
}
