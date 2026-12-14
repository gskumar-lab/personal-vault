import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

Dialog {
    id: root
    title: qsTr("Migration")
    modal: true
    focus: true
    width: Math.round(Math.min(560 * backend.textSizePercent / 100,
                              parent ? parent.width - 32 : 560))
    height: Math.round(Math.min(content.implicitHeight + implicitHeaderHeight +
                               implicitFooterHeight + topPadding + bottomPadding + 12,
                               parent ? parent.height - 32 : 520))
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

    signal backupRequested()
    signal restoreRequested()

    readonly property bool dependenciesOk: backend.tarAvailable && backend.portalAvailable

    onOpened: backend.refresh()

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
            spacing: 14

        Rectangle {
            Layout.fillWidth: true
            implicitHeight: depLayout.implicitHeight + 20
            radius: Math.min(4, theme.radius)
            color: theme.elevated
            border.width: 1
            border.color: root.dependenciesOk ? theme.elevated : theme.warning

            RowLayout {
                id: depLayout
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.top: parent.top
                anchors.margins: 10
                spacing: 10
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 2
                    Label {
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                        color: root.dependenciesOk ? theme.foreground : theme.warning
                        font.pixelSize: Math.round(13 * backend.textSizePercent / 100)
                        font.bold: true
                        text: root.dependenciesOk
                              ? qsTr("Dependencies ready")
                              : qsTr("Missing migration dependencies")
                    }
                    Label {
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                        color: theme.muted
                        font.pixelSize: Math.round(12 * backend.textSizePercent / 100)
                        text: {
                            var missing = []
                            if (!backend.tarAvailable)
                                missing.push("tar")
                            if (!backend.portalAvailable)
                                missing.push("xdg-desktop-portal")
                            return missing.length === 0
                                   ? qsTr("tar and file chooser portal are available.")
                                   : qsTr("Required: %1").arg(missing.join(", "))
                        }
                    }
                }
                Button {
                    visible: !root.dependenciesOk
                    flat: true
                    text: qsTr("Refresh")
                    onClicked: backend.refresh()
                }
            }
        }

        Label {
            Layout.fillWidth: true
            color: theme.foreground
            font.pixelSize: Math.round(14 * backend.textSizePercent / 100)
            font.bold: true
            text: qsTr("Back up cipher folder")
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: 10
            Label {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                color: theme.muted
                font.pixelSize: Math.round(12 * backend.textSizePercent / 100)
                text: !backend.hasVault || backend.vaultMissing
                      ? qsTr("Configure or open a vault before creating a backup.")
                      : backend.state === "locked"
                        ? qsTr("Save a compressed archive of the encrypted cipher folder (including gocryptfs.conf) for moving to another system.")
                        : qsTr("Lock the vault before creating a backup.")
            }
            Button {
                objectName: "backupCipherButton"
                highlighted: backend.hasVault && !backend.vaultMissing && backend.state === "locked"
                text: qsTr("Back up cipher")
                enabled: root.dependenciesOk && backend.hasVault && !backend.vaultMissing &&
                         !backend.busy && backend.state === "locked"
                onClicked: root.backupRequested()
            }
        }

        Label {
            Layout.fillWidth: true
            color: theme.foreground
            font.pixelSize: Math.round(14 * backend.textSizePercent / 100)
            font.bold: true
            text: qsTr("Restore from backup")
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: 10
            Label {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                color: theme.muted
                font.pixelSize: Math.round(12 * backend.textSizePercent / 100)
                text: backend.state === "unlocked"
                      ? qsTr("Lock the vault before restoring a backup.")
                      : qsTr("Extract a cipher backup archive with your current user permissions so it can be opened on this system.")
            }
            Button {
                objectName: "restoreBackupButton"
                flat: true
                text: qsTr("Restore backup")
                enabled: root.dependenciesOk && !backend.busy && backend.state !== "unlocked"
                onClicked: root.restoreRequested()
            }
        }
        Button {
            visible: backend.state === "unlocked"
            flat: true
            text: qsTr("Lock vault now")
            enabled: !backend.busy
            onClicked: backend.lock()
        }
        }
    }
}
