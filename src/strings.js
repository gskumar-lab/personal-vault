// Error and validation codes come from C++ as codes, never sentences, so a
// live language switch re-translates everything.
function errorText(code) {
    switch (code) {
    case "missingGocryptfs": return qsTr("gocryptfs is not installed.");
    case "missingFuse": return qsTr("FUSE is not available.");
    case "missingConfig": return qsTr("No gocryptfs.conf found in this folder.");
    case "cipherMissing": return qsTr("The vault folder is missing.");
    case "cipherNotEmpty": return qsTr("The cipher folder is not empty.");
    case "mountMissing": return qsTr("Choose a folder.");
    case "mountNotEmpty": return qsTr("The mount folder is not empty.");
    case "mountBusy": return qsTr("The vault is in use.");
    case "wrongPassword": return qsTr("Wrong password. Try again.");
    case "passwordEmpty": return qsTr("Password cannot be empty.");
    case "passwordMismatch": return qsTr("Passwords do not match.");
    case "passwordTooLong": return qsTr("Password is too long.");
    case "passwordNewline": return qsTr("Password cannot contain a newline.");
    case "readPassword": return qsTr("Could not read the password.");
    case "processFailed": return qsTr("gocryptfs exited unexpectedly.");
    case "fuseFailed": return qsTr("FUSE is not available.");
    case "permission": return qsTr("Permission denied.");
    case "nestedPaths": return qsTr("The selected folders cannot be used.");
    case "samePath": return qsTr("The selected folders cannot be used.");
    case "systemPath": return qsTr("The selected folders cannot be used.");
    case "differentVaultMounted": return qsTr("A different vault is mounted at %1.");
    case "alreadyMountedElsewhere": return qsTr("The vault is already mounted at %1.");
    case "brokenMount": return qsTr("The mount is stale.");
    case "notGocryptfsMount": return qsTr("Refusing to unmount a folder that is not a gocryptfs vault.");
    case "sessionLockDeferred": return qsTr("The screen locked during an operation. Locking now.");
    case "configCorrupt": return qsTr("The configuration file is damaged.");
    case "configUnreadable": return qsTr("Permission denied.");
    case "repairFailed": return qsTr("Repair failed.");
    case "backupWhileUnlocked": return qsTr("Lock the vault before creating a backup.");
    case "backupFailed": return qsTr("Could not create backup.");
    case "restoreFailed": return qsTr("Could not restore backup.");
    case "restoreInvalidArchive": return qsTr("This archive does not contain a gocryptfs.conf file.");
    case "restoreTargetExists": return qsTr("A folder already exists at %1.");
    case "invalidPath": return qsTr("Use an absolute path.");
    default: return qsTr("Something went wrong.");
    }
}

function validationText(code) {
    switch (code) {
    case "cipherMissing": return qsTr("Folder not found.");
    case "mountMissing": return qsTr("Choose a folder.");
    case "missingConfig": return qsTr("No gocryptfs.conf found in this folder.");
    case "cipherNotEmpty": return qsTr("Folder is not empty.");
    case "mountNotEmpty": return qsTr("Folder is not empty.");
    case "systemPath": return qsTr("Use an absolute path.");
    case "samePath": return qsTr("The selected folders cannot be used.");
    case "nestedPaths": return qsTr("The selected folders cannot be used.");
    case "permission": return qsTr("Folder is not writable.");
    case "brokenMount": return qsTr("The mount is stale.");
    default: return "";
    }
}

function warningText(code) {
    switch (code) {
    case "permissionsLoose": return qsTr("This folder is readable by other users.");
    case "alreadyMounted": return qsTr("The vault is already mounted at %1.");
    case "weakPassword": return qsTr("If you lose this password, your files cannot be recovered.");
    default: return "";
    }
}
