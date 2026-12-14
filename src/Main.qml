import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import "components"

ApplicationWindow {
    id: win
    width: 900
    height: 640
    minimumWidth: 720
    minimumHeight: 520
    visible: true
    title: qsTr("Personal Vault")
    color: theme.background

    Material.theme: Material.Dark
    Material.accent: theme.accent
    Material.background: theme.background
    Material.foreground: theme.foreground
    Material.roundedScale: theme.radius

    property string formMode: ""
    property bool helpVisible: false
    property bool migrationVisible: false
    property bool settingsVisible: false
    property bool quitVisible: false
    property bool lockBlockedVisible: false
    property bool forgetVisible: false
    property bool quitAfterLock: false
    property bool allowClose: false
    property string pendingRestoreArchive: ""
    property bool textInputActive: backend.textInputActive
    property bool modalOpen: win.helpVisible || win.migrationVisible || win.settingsVisible ||
                             win.quitVisible || win.lockBlockedVisible || win.forgetVisible ||
                             backend.busy
    // Space/Return must activate a focused control rather than firing the
    // global primary action underneath it.
    readonly property bool focusedControl: {
        var item = win.activeFocusItem
        return item instanceof Button || item instanceof ToolButton ||
               item instanceof TextField || item instanceof TextInput ||
               item instanceof ComboBox || item instanceof Switch ||
               item instanceof CheckBox || item instanceof ScrollBar
    }

    function showHelp() { win.helpVisible = !win.helpVisible }
    function showMigration() { win.migrationVisible = !win.migrationVisible }
    function showSettings() { win.settingsVisible = !win.settingsVisible }
    function showForget() { win.forgetVisible = !win.forgetVisible }

    function showForm(mode) {
        win.formMode = mode
        if (mode === "create") {
            form.prefills(backend.suggestedCipher || "~/.vault_cipher",
                          backend.suggestedMount || "~/Vault", "")
        } else {
            form.prefills(backend.cipherDir, backend.mountDir, backend.vaultName)
        }
        form.focusFirst()
    }
    function resetTextFocus() {
        // Hidden TextFields keep their focus flag in Qt Quick and can reclaim
        // focus later, leaving textInputActive stuck true and disabling the
        // single-key shortcuts. Clear the flags, then move focus explicitly.
        form.clearFocus()
        lockedView.clearFocus()
        contentRoot.forceActiveFocus()
        backend.textInputActive = false
    }
    function closeForm() {
        win.formMode = ""
        backend.clearError()
        win.resetTextFocus()
    }
    function primaryAction() {
        if (backend.state === "locked") lockedView.submit()
        else if (backend.state === "unlocked") unlockedView.openFolder()
    }
    function maybeCloseAfterLock() {
        if (!win.allowClose && win.quitAfterLock && backend.state === "locked" && !backend.busy) {
            win.allowClose = true
            win.close()
        }
    }
    function requestQuit() {
        if (backend.busy)
            return
        if (backend.state === "unlocked" && !backend.keepOpenOnQuit) {
            win.quitAfterLock = true
            win.quitVisible = true
            return
        }
        win.allowClose = true
        win.close()
    }
    function toastText(kind, detail) {
        switch (kind) {
        case "created": return qsTr("Vault created")
        case "locked": return qsTr("Vault locked")
        case "copied": return qsTr("Copied")
        case "installed": return qsTr("gocryptfs installed")
        case "forgotten": return qsTr("Vault forgotten")
        case "locations": return qsTr("Locations updated")
        case "backup": return qsTr("Backup saved: %1").arg(detail)
        case "restored": return qsTr("Restored to %1").arg(detail)
        default: return detail
        }
    }

    onClosing: (close) => {
        if (win.allowClose) {
            close.accepted = true
            return
        }
        if (backend.busy) {
            close.accepted = false
            return
        }
        if (backend.state === "unlocked" && !backend.keepOpenOnQuit) {
            close.accepted = false
            win.quitAfterLock = true
            win.quitVisible = true
            return
        }
        close.accepted = true
    }

    Shortcut {
        sequence: "Space"
        context: Qt.ApplicationShortcut
        enabled: !backend.textInputActive && !win.modalOpen && win.formMode === "" &&
                 !win.focusedControl
        onActivated: win.primaryAction()
    }
    Shortcut {
        sequence: "Return"
        context: Qt.ApplicationShortcut
        enabled: !backend.textInputActive && !win.modalOpen && backend.state === "locked" &&
                 win.formMode === "" && !win.focusedControl
        onActivated: lockedView.submit()
    }
    Shortcut {
        sequence: "L"
        context: Qt.ApplicationShortcut
        enabled: !backend.textInputActive && !win.modalOpen && backend.state === "unlocked"
        onActivated: backend.lock()
    }
    Shortcut {
        sequence: "O"
        context: Qt.ApplicationShortcut
        enabled: !backend.textInputActive && !win.modalOpen && backend.state === "unlocked"
        onActivated: backend.openVaultFolder()
    }
    Shortcut {
        sequence: "C"
        context: Qt.ApplicationShortcut
        enabled: !backend.textInputActive && !win.modalOpen && win.formMode === ""
        onActivated: win.showForm("create")
    }
    Shortcut {
        sequence: "E"
        context: Qt.ApplicationShortcut
        enabled: !backend.textInputActive && !win.modalOpen && win.formMode === ""
        onActivated: backend.hasVault ? win.showForm("locations") : win.showForm("open")
    }
    Shortcut {
        sequence: "S"
        context: Qt.ApplicationShortcut
        enabled: !backend.textInputActive && !win.modalOpen
        onActivated: win.settingsVisible = true
    }
    Shortcut {
        sequence: "M"
        context: Qt.ApplicationShortcut
        enabled: !backend.textInputActive && !win.modalOpen
        onActivated: win.migrationVisible = true
    }
    Shortcut {
        sequences: ["Ctrl+=", "Ctrl++"]
        context: Qt.ApplicationShortcut
        onActivated: backend.setSetting("textSizePercent", backend.textSizePercent + 10)
    }
    Shortcut {
        sequence: "Ctrl+-"
        context: Qt.ApplicationShortcut
        onActivated: backend.setSetting("textSizePercent", backend.textSizePercent - 10)
    }
    Shortcut {
        sequence: "?"
        context: Qt.ApplicationShortcut
        enabled: !win.modalOpen
        onActivated: win.helpVisible = !win.helpVisible
    }
    Shortcut {
        sequence: "F1"
        context: Qt.ApplicationShortcut
        enabled: !win.modalOpen
        onActivated: win.helpVisible = !win.helpVisible
    }
    Shortcut {
        sequence: "Esc"
        context: Qt.ApplicationShortcut
        onActivated: {
            if (win.helpVisible) win.helpVisible = false
            else if (win.migrationVisible) win.migrationVisible = false
            else if (win.settingsVisible) win.settingsVisible = false
            else if (win.lockBlockedVisible) {
                win.lockBlockedVisible = false
                win.quitAfterLock = false
            } else if (win.quitVisible) {
                win.quitVisible = false
                win.quitAfterLock = false
                backend.cancelDeferredActions()
            } else if (win.forgetVisible) {
                win.forgetVisible = false
                backend.cancelDeferredActions()
            } else if (win.formMode !== "") win.closeForm()
            else backend.clearError()
        }
    }
    Shortcut {
        sequence: "Q"
        context: Qt.ApplicationShortcut
        enabled: !backend.textInputActive && !win.modalOpen
        onActivated: win.requestQuit()
    }

    Item {
        id: contentRoot
        anchors.fill: parent
        LayoutMirroring.enabled: Qt.application.layoutDirection === Qt.RightToLeft
        LayoutMirroring.childrenInherit: true

        ColumnLayout {
            anchors.fill: parent
            spacing: 0

            HeaderBar {
                Layout.fillWidth: true
                title: backend.hasVault ? backend.vaultName : qsTr("Personal Vault")
                statusText: backend.state === "unlocked" ? qsTr("Unlocked")
                            : backend.state === "unlocking" ? qsTr("Unlocking…")
                            : backend.state === "locking" ? qsTr("Locking…")
                            : backend.state === "broken" ? qsTr("Needs repair")
                            : backend.state === "noVault" ? (backend.vaultMissing
                                                             ? qsTr("Vault missing") : qsTr("No vault"))
                            : qsTr("Locked")
                statusTone: backend.state === "unlocked" ? "success"
                            : backend.state === "broken" ? "danger"
                            : backend.state === "noVault" ? (backend.vaultMissing ? "warning" : "muted")
                            : backend.state === "unlocking" || backend.state === "locking" ? "warning" : "muted"
                onHelpRequested: win.helpVisible = true
                onMigrationRequested: win.migrationVisible = true
                onSettingsRequested: win.settingsVisible = true
            }

            ColumnLayout {
                id: bannerArea
                Layout.fillWidth: true
                // Without an explicit false this nested layout claims all
                // remaining height and pushes the views down to nothing.
                Layout.fillHeight: false
                // Reference backend state directly: a child's visible binding is
                // not re-evaluated while its parent is invisible, which would
                // leave these banners stuck closed on the first error or
                // missing dependency.
                visible: !backend.gocryptfsAvailable || !backend.fuseAvailable ||
                         backend.errorKind.length > 0
                spacing: 8
                Layout.margins: visible ? 16 : 0

                SetupBanner {
                    id: setupBanner
                    Layout.fillWidth: true
                    visible: !backend.gocryptfsAvailable || !backend.fuseAvailable
                    onToast: (kind, detail) => toast.show(win.toastText(kind, detail))
                }
                ErrorBanner {
                    id: errorBanner
                    objectName: "mainErrorBanner"
                    Layout.fillWidth: true
                    visible: backend.errorKind.length > 0
                }
            }

            Item {
                id: views
                Layout.fillWidth: true
                Layout.fillHeight: true
                property int currentIndex: win.formMode === "create" || win.formMode === "open" ||
                                           win.formMode === "locations" ? 3
                                          : backend.state === "unlocked" ? 2
                                          : backend.hasVault && !backend.vaultMissing ? 1 : 0

                NoVaultView {
                    id: noVaultView
                    anchors.fill: parent
                    visible: views.currentIndex === 0
                    onCreateRequested: win.showForm("create")
                    onOpenRequested: win.showForm("open")
                    onRestoreRequested: backend.browseBackupFile()
                    onUseExistingRequested: {
                        backend.openVault(backend.suggestedCipher, backend.suggestedMount, "")
                        backend.dismissExistingNotice()
                    }
                    onForgetRequested: {
                        win.forgetVisible = true
                    }
                    onQuitRequested: win.requestQuit()
                }
                LockedView {
                    id: lockedView
                    anchors.fill: parent
                    visible: views.currentIndex === 1
                    onChangeRequested: win.showForm("locations")
                    onToast: (kind, detail) => toast.show(win.toastText(kind, detail))
                }
                UnlockedView {
                    id: unlockedView
                    anchors.fill: parent
                    visible: views.currentIndex === 2
                    onLockRequested: backend.lock()
                    onToast: (kind, detail) => toast.show(win.toastText(kind, detail))
                }
                VaultForm {
                    id: form
                    anchors.fill: parent
                    visible: views.currentIndex === 3
                    mode: win.formMode
                    onCancelRequested: win.closeForm()
                    onCreated: (cipher, mount, name, password) =>
                              backend.createVault(cipher, mount, name, password)
                    onOpened: (cipher, mount, name) => {
                        backend.openVault(cipher, mount, name)
                        win.closeForm()
                    }
                    onLocationsSaved: (cipher, mount, name) => {
                        backend.openVault(cipher, mount, name)
                        win.closeForm()
                        toast.show(win.toastText("locations", ""))
                    }
                }
            }
        }

        BusyOverlay { anchors.fill: parent }

        SettingsDialog {
            id: settingsDialog
            visible: win.settingsVisible
            onRejected: win.settingsVisible = false
            onChangeLocationsRequested: {
                win.settingsVisible = false
                win.showForm("locations")
            }
            onForgetRequested: {
                win.settingsVisible = false
                win.forgetVisible = true
            }
            onToast: (kind, detail) => toast.show(win.toastText(kind, detail))
        }
        MigrationDialog {
            id: migrationDialog
            visible: win.migrationVisible
            onRejected: win.migrationVisible = false
            onBackupRequested: {
                win.migrationVisible = false
                backend.browseDirectory("backup")
            }
            onRestoreRequested: {
                win.migrationVisible = false
                backend.browseBackupFile()
            }
        }
        ForgetDialog {
            id: forgetDialog
            visible: win.forgetVisible
            onForgetRequested: {
                win.forgetVisible = false
                backend.forgetVault()
            }
            onCancelled: {
                win.forgetVisible = false
                backend.cancelDeferredActions()
            }
        }
        HelpOverlay {
            id: helpOverlay
            visible: win.helpVisible
            onRejected: win.helpVisible = false
        }
        QuitDialog {
            id: quitDialog
            visible: win.quitVisible
            onLockAndQuitRequested: {
                win.quitVisible = false
                backend.lock()
            }
            onKeepOpenAndQuitRequested: {
                win.quitVisible = false
                win.quitAfterLock = false
                win.allowClose = true
                win.close()
            }
            onCancelled: {
                win.quitVisible = false
                win.quitAfterLock = false
                backend.cancelDeferredActions()
            }
        }
        LockBlockedDialog {
            id: lockBlockedDialog
            visible: win.lockBlockedVisible
            onRetryRequested: {
                win.lockBlockedVisible = false
                backend.lock()
            }
            onForceRequested: {
                win.lockBlockedVisible = false
                backend.forceLock()
            }
            onCancelled: {
                win.lockBlockedVisible = false
                win.quitAfterLock = false
                backend.cancelDeferredActions()
            }
        }
        Toast { id: toast }
    }

    Connections {
        target: backend
        function onStateChanged() {
            win.maybeCloseAfterLock()
            if (backend.state === "unlocked") {
                if (form.mode !== "")
                    win.formMode = ""
                win.resetTextFocus()
            }
        }
        function onBusyChanged() { win.maybeCloseAfterLock() }
        function onLockBlocked() { win.lockBlockedVisible = true }
        function onVaultCreated() {
            if (win.formMode === "create")
                win.closeForm()
        }
        function onFilePicked(purpose, path) {
            if (purpose === "restoreArchive") {
                win.pendingRestoreArchive = path
                backend.browseDirectory("restoreDest")
            }
        }
        function onDirectoryPicked(purpose, path) {
            if (purpose === "backup") {
                backend.backupCipher(path)
            } else if (purpose === "restoreDest") {
                var archive = win.pendingRestoreArchive
                win.pendingRestoreArchive = ""
                if (archive.length > 0)
                    backend.restoreBackup(archive, path)
            } else if (win.formMode !== "") {
                form.setPath(purpose, path)
            }
        }
        function onBackupRestored(cipherPath) {
            if (!backend.hasVault) {
                win.formMode = "open"
                form.prefills(cipherPath, backend.suggestedMount || "~/Vault", "")
                form.focusFirst()
            }
        }
        function onPickFailed(purpose, message) {
            if (purpose === "restoreDest" || purpose === "restoreArchive")
                win.pendingRestoreArchive = ""
            toast.show(message)
        }
        function onToast(kind, detail) { toast.show(win.toastText(kind, detail)) }
        function onActivateRequested() {
            win.showNormal()
            win.raise()
            win.requestActivate()
        }
    }

    Component.onCompleted: {
        if (backend.state === "locked")
            lockedView.focusPassword()
    }
}
