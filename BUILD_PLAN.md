# gocryptfs-gui — Native Omarchy Vault Manager

**Build plan only. No application code has been written or built yet.**

Source of truth for behavior: [`legacy/gocryptfs-tui.sh`](legacy/gocryptfs-tui.sh)

This document is written to be handed to implementation agents. It specifies
what to build, the exact contracts between the C++ backend and QML frontend,
the gocryptfs integration details that are easy to get wrong, the test plan,
and the order of work. Follow it top to bottom; do not skip the integration
tests.

---

## How to use this plan

- Read §2–§9 before writing code; they contain the behavior contract, the
  architecture, and the exact backend/QML API.
- Work in the phase order in §17. Backend and UI can run in parallel after
  Phase 0 if the UI is developed against the §8 contract using
  `tests/fakes/fakegocryptfsrunner.h` and the other fakes.
- Do not mark a phase done without its tests. The real gocryptfs integration
  test in §16 is the gate for unlock/lock.
- Install `gocryptfs` before the integration test (`omarchy pkg add
  gocryptfs`); the app itself must still run and explain the missing
  dependency when it is absent.
- Keep the security rules in §11 intact even when simplifying the UI.
- Commit at the end of each phase with a short imperative message.

---

## 1. Goal

Replace the Bash TUI with a native Omarchy desktop app that:

- Creates, unlocks, locks, and monitors one gocryptfs vault.
- Never exposes the password through argv, environment variables, config
  files, logs, or notifications.
- Handles the ugly real-world cases the shell script already handles: a busy
  mount, a stale/“Transport endpoint is not connected” mount, unencrypted
  files sitting in the mount folder, and missing dependencies.
- Looks and behaves like an Omarchy app: Qt Quick, Material Dark, live theme
  accent, live language, Hyprland corner radius, keyboard-first.
- Is installable as an Arch package and appears in the Omarchy launcher.

**Name decision:** `gocryptfs-gui` for the binary, package, desktop file, icon,
Qt desktop file name, and Wayland app id. The working directory and legacy
script already use this name. If a shorter name (`vault`, `crypt`) is preferred,
decide **before** writing files; it is a mechanical rename across the plan.

---

## 2. Behavior contract from the legacy script

Every legacy behavior must have a GUI equivalent. Nothing should silently
disappear.

| Legacy behavior | Native equivalent |
|---|---|
| `check_dependencies` offers to install gocryptfs | Setup banner with install-in-terminal, copy-command, retry |
| Config at `~/.config/gsk/gocryptfs-tui/gocryptfs-tui.conf` | Import once into `~/.config/gocryptfs-gui/config.json`; never modify the old file |
| Defaults `~/.vault_cipher` and `~/Vault` | Same suggested defaults; only create on user action |
| `do_init`: `mkdir -p`, `chmod 700`, `gocryptfs -init` | Create-vault form, 0700 directories, init via secure askpass channel |
| “Never manually edit files inside CIPHER_DIR” | Permanent warning in the create form and Settings |
| `do_open`: broken-mount cleanup, contamination check | Broken-mount banner with explicit Repair; preflight refuses non-empty mount dir |
| `do_open`: success notification with “Open Vault” action | D-Bus notification with Open action |
| `do_status` | Always-visible status pill + vault card |
| `do_change_location` | “Change locations” form; validates and persists |
| Auto-lock on exit | Lock-and-quit dialog, lock failure dialog, force only after confirmation |
| Busy mount → lazy unmount | Show holder processes; Retry / Force lock with warning |
| `rmdir` mount dir after lock | Do not delete user directories; only remove an empty dir the app created in this operation |
| Status menu: Lock & Quit / Status / Open in File Manager | Lock, Open in Files, visible status |
| No-vault menu: Initialize / Open Existing / Quit | Create / Open existing / Quit |

Legacy extras that must not be lost:

- Refuse to mount over a non-empty folder.
- Detect and clean stale FUSE mounts.
- Warn that the cipher directory must never be edited manually.
- Notify on unlock/lock/error.
- Keep the vault encrypted at rest.

---

## 3. Decisions and scope

These are the defaults this plan assumes. Change them before coding if needed.

| Decision | Default | Notes |
|---|---|---|
| App name | `gocryptfs-gui` | See §1 |
| Vault model | One active vault | Legacy parity; schema designed for a later list |
| Multi-vault library | Out of v1 | Phase 5 |
| Password storage | None | No keyring, no “remember me” |
| Password change | Out of v1 | gocryptfs quirk; Phase 4 only after an integration test |
| Session-lock auto-lock | In v1.1 | Phase 4 |
| Idle auto-lock | Off by default, setting | Uses `gocryptfs -idle` |
| Lock on quit | Always | No “quit without locking”; PDEATHSIG also stops the decryptor |
| Tray icon / background daemon | None | Omarchy does not require one |
| Notifications | On by default | D-Bus `org.freedesktop.Notifications` |
| File picker | xdg-desktop-portal | Never `QFileDialog` |
| Install action | Open terminal with `omarchy pkg add gocryptfs` | No `pkexec` (no polkit agent is running in this environment) |
| Translations | Infrastructure + English in v1 | 50 catalogs in Phase 5 |
| Advanced init options | None in v1 | Defaults only: AES-GCM, scrypt 2^16 |
| Reverse mode / plaintext names / FIDO2 | Out of scope | Not in the legacy script |

### Non-goals for v1

- Browsing vault contents inside the app (open Nautilus instead).
- Recovering a lost password or showing the master key.
- Mounting several vaults at once.
- Mounting at login.
- A CLI that accepts a password (only read-only `status`/`doctor`).
- Editing the legacy shell script or its config.

---

## 4. Environment audit (this machine)

Verified before writing the plan:

- Omarchy, Hyprland, Wayland; `hyprctl` available.
- Qt **6.12.0**, `qmake6`, `make`, `g++` present.
- `gocryptfs` is **not installed** (`pacman -Si` shows 2.6.1 in `extra`).
  Install it before running the real integration test:
  `omarchy pkg add gocryptfs` or `sudo pacman -S --needed gocryptfs`.
- `fuse3`, `/dev/fuse` (`crw-rw-rw-`), `fusermount3` present.
- `xdg-desktop-portal`, `-gtk`, `-hyprland` running; Nautilus is the default
  file manager.
- `org.freedesktop.Notifications` is provided by Omarchy’s Quickshell.
- `polkit` installed, but **no polkit agent is running**; do not use `pkexec`.
- `xdg-terminal-exec` and `foot` are available for the installer action.
- `lsof` and `fuser` are available.
- Current theme: accent `#89b4fa`, background `#1e1e2e`, language `en`,
  Hyprland `decoration:rounding` = `0`.
- Working directory is **not** a git repo yet.
- Omarchy’s locale registry is `/usr/share/omarchy/default/i18n/locales.json`;
  the language file is `~/.config/omarchy/language`.

---

## 5. Project layout

Match the Omarchy app conventions: flat `src/`, qmake6, one binary, resources
compiled in, tests beside the app.

```text
gocryptfs-gui.pro
bin/build
bin/test
bin/install
src/main.cpp
src/backend.h / backend.cpp
src/configstore.h / configstore.cpp
src/mounttable.h / mounttable.cpp
src/gocryptfsrunner.h / gocryptfsrunner.cpp
src/askpassserver.h / askpassserver.cpp
src/notifier.h / notifier.cpp
src/filepicker.h
src/portalfilepicker.h / portalfilepicker.cpp
src/singleinstance.h / singleinstance.cpp
src/sessionmonitor.h / sessionmonitor.cpp   (Phase 4)
src/theme.h / theme.cpp
src/translator.h / translator.cpp
src/cli.h / cli.cpp                          (status/doctor)
src/Main.qml
src/components/HeaderBar.qml
src/components/StatusPill.qml
src/components/PathRow.qml
src/components/PasswordField.qml
src/components/ErrorBanner.qml
src/components/SetupBanner.qml
src/components/NoVaultView.qml
src/components/LockedView.qml
src/components/UnlockedView.qml
src/components/VaultForm.qml
src/components/SettingsDialog.qml
src/components/HelpOverlay.qml
src/components/BusyOverlay.qml
src/components/LockBlockedDialog.qml
src/components/QuitDialog.qml
src/components/Toast.qml
src/i18n/en.json
src/resources.qrc
src/gocryptfs-gui.svg
tests/gocryptfs_gui_tests.pro
tests/gocryptfs_gui_tests.cpp
tests/fakes/fakegocryptfsrunner.h
tests/fakes/fakemounttable.h
tests/fakes/fakenotifier.h
tests/fakes/fakefilepicker.h
tests/ui_preview.cpp                         (offscreen screenshot harness)
pkgbuild/PKGBUILD
pkgbuild/gocryptfs-gui.desktop
pkgbuild/gocryptfs-gui.svg
README.md
LICENSE
.gitignore
```

Rules:

- Keep `src/` flat. No CMake, no generated files committed.
- Do not name a QML file after a Qt Quick type (`Dialog.qml`, `Button.qml`,
  `PathView.qml` would fail). The names above are safe.
- Attribution: the template patterns come from Omacut/Monologue
  (MIT, David Heinemeier Hansson). Keep that notice in `LICENSE`.

---

## 6. Architecture

```text
QML (Main.qml + components)
        │  properties / invokables / signals
        ▼
Backend (state machine, orchestration, validation)
   ├── ConfigStore        JSON config, atomic writes, legacy import
   ├── GocryptfsRunner    QProcess + AskpassServer + fusermount3
   ├── MountTable         /proc/self/mountinfo + stat(ENOTCONN)
   ├── Notifier           org.freedesktop.Notifications
   ├── FilePicker         org.freedesktop.portal.FileChooser
   ├── SingleInstance     QLocalServer/QLocalSocket
   └── SessionMonitor     logind Lock/PrepareForSleep (Phase 4)
Theme / Translator         context properties, watched live
```

**Ownership:** `main.cpp` constructs `ConfigStore`, `GocryptfsRunner`,
`MountTable`, `Notifier`, `PortalFilePicker`, `Theme`, `Translator` on the
stack, passes pointers to `Backend`, then hands `backend`, `theme`, and
`translator` to QML as context properties. Backend does **not** own its
dependencies, which makes fakes trivial.

**Threading:** everything is asynchronous on the GUI thread via `QProcess` and
timers. Never call `waitForFinished()` from the UI. Local `stat`/config reads
are fast; acceptable synchronously.

**Operation guard:** Backend allows one of
`unlock | lock | create | repair` at a time. Every action clears the previous
error. Ignore or disable actions while `busy`.

---

## 7. Component specifications

### 7.1 `src/main.cpp`

Order matters:

1. Parse `argv` **before** creating a GUI:
   - `gocryptfs-gui askpass <socket>` → run the minimal helper and exit.
     Must not create `QGuiApplication`, theme, or translator.
   - `gocryptfs-gui status [--json]`, `doctor [--json]`, `--version` → CLI,
     no GUI, no display required.
2. Create `QGuiApplication`.
3. `setApplicationName("gocryptfs-gui")`, `setApplicationVersion("0.1.3")`,
   `setDesktopFileName("gocryptfs-gui")`, `setWindowIcon(...)`.
   Use the installed theme icon, with `:/gocryptfs-gui.svg` as fallback.
4. `QQuickStyle::setStyle("Material")` before the engine.
5. Install `Translator` (before anything is translated), create `Theme`.
6. Single-instance check: if a primary instance is running, send `activate`
   and exit 0. Skip this for CLI/askpass.
7. Construct dependencies, `Backend`, `QQmlApplicationEngine`.
8. Connect `translator.changed → engine.retranslate`.
9. Context properties: `translator`, `theme`, `backend`.
10. `engine.load(QUrl("qrc:/Main.qml"))`; return 1 if no root objects.
11. `backend.start()` after the window exists (detect deps/mount state async).
12. `app.exec()`.

Hardening: set `RLIMIT_CORE` to 0 at startup so a crash cannot dump a process
containing a password. Do not use `PR_SET_DUMPABLE` in v1 (it can interfere
with portal/D-Bus behavior and debugging).

### 7.2 `ConfigStore`

Path: `${XDG_CONFIG_HOME:-$HOME/.config}/gocryptfs-gui/config.json`, mode 0600,
directory 0700. Atomic writes with `QSaveFile`.

Schema (v1):

```json
{
  "version": 1,
  "vault": {
    "cipherDir": "/home/user/.vault_cipher",
    "mountDir": "/home/user/Vault",
    "name": "Personal vault"
  },
  "settings": {
    "notifications": true,
    "idleLockMinutes": 0,
    "lockOnSessionLock": true,
    "textSizePercent": 100
  },
  "notice": {
    "legacyImported": false
  }
}
```

No secrets, ever. If `vault` is absent, the app is in `noVault`.

API:

- `load()`, `save()`, `isLoaded()`, `hasVault()`.
- `vault()`, `setVault()`, `clearVault()`.
- `settings()`, `setSetting()`.
- `path()`, `configDirectory()`.
- `importLegacyIfNeeded()` — called once by `main` before `Backend.start()`.
- Static helpers for testing: `expandPath()`, `parseLegacyConfig()`.

Validation and normalization:

- Expand a leading `~` and `~/`, plus literal `$HOME` / `${HOME}` for legacy
  import only. Do not evaluate any other shell syntax.
- Require absolute, cleaned paths; reject NUL/newline/carriage return.
- Store canonical paths for existing directories; for non-existent targets,
  canonicalize the nearest existing parent and append the rest.
- Config errors must not overwrite the user’s file. If JSON is corrupt, rename
  it to `config.json.corrupt-<timestamp>` only when the user next saves, and
  show an error banner first. Never silently reset.

Legacy import:

- Read `~/.config/gsk/gocryptfs-tui/gocryptfs-tui.conf` (legacy hardcodes
  `$HOME/.config`; do not honor `XDG_CONFIG_HOME` for this file).
- Parse only `CIPHER_DIR="..."` and `MOUNT_DIR="..."` (single or double
  quotes) with a regex. **Never source or execute it.**
- Import only when both are present and non-empty. Set
  `notice.legacyImported=true`.
- Do not modify or delete the legacy file.
- If no config and no legacy config, check `~/.vault_cipher/gocryptfs.conf`.
  If it exists, show a “existing vault found” notice and prefill paths; do not
  auto-save until the user accepts.

### 7.3 `MountTable`

Pure parser + real system checks.

- `static QList<MountEntry> parseMountInfo(const QByteArray &)`.
  Parse `/proc/self/mountinfo`: fields 1–6, optional fields, ` - `, fstype,
  source, super options. Decode octal escapes (`\040` space, `\011` tab,
  `\012` newline, `\134` backslash).
- `bool isMountPoint(path)` and `bool isGocryptfsAt(path)` (fstype
  `fuse.gocryptfs`).
- `QString sourceAt(path)`.
- `QList<MountEntry> all()`.
- `MountState probe(path)`:
  - `stat(path)` succeeds + gocryptfs entry → `Mounted`.
  - `stat` fails with `ENOTCONN` → `Stale`.
  - `stat` fails `ENOENT` → `Missing`.
  - gocryptfs entry exists but stat fails otherwise → `Broken`.
  - no entry + stat succeeds → `Unmounted`.
  - any other filesystem mounted at path → `OtherFilesystem`.
- `bool isSamePath(a, b)` using canonical/clean comparisons.
- `QStringList mountedElsewhere(cipherDir)` to detect the same vault mounted
  at another path.

Do not shell out to `mountpoint` for the main logic. `mountpoint -q` is only a
secondary diagnostic if needed.

### 7.4 `AskpassServer` and the askpass helper

This is the security-critical piece. The password must go from QML to
gocryptfs without touching argv, env, disk, or logs.

**Mechanism:** gocryptfs `-extpass` runs a program and reads the first line of
its stdout. Use our own binary as that program and a private Unix socket as
the channel.

- `AskpassServer::start()`:
  - Runtime dir `${XDG_RUNTIME_DIR}/gocryptfs-gui`, mode 0700. Fallback to
    `QStandardPaths::RuntimeLocation`, then a 0700 dir under `QTemporaryDir`.
  - Socket `askpass-<pid>-<random>.sock`, `QLocalServer::UserAccessOption`,
    mode 0600.
  - Reject a path longer than the Unix socket limit; fall back to a shorter
    temp dir.
- `enqueue(QByteArray secret)`: one password per expected prompt.
- On `newConnection`: take the next secret, write `secret + "\n"`, close; if
  the queue is empty, close without data (helper exits non-zero). Clear the
  secret immediately after writing.
- `stop()`: close server, remove socket file, clear the queue.
- The server lives only for the operation; never across attempts.

**Helper mode** (`gocryptfs-gui askpass <socket>`):

- Minimal `QCoreApplication`; `QLocalSocket` needs an event-loop-capable
  application object, but `waitForConnected`/`waitForReadyRead` work without
  `exec()`.
- Connect with a 2 s timeout, read all, strip exactly one trailing `\n`, write
  to stdout with `fwrite`, flush, clear the buffer, exit 0.
- On any error, write a short message to **stderr** and exit 1. Never write
  anything else to stdout; gocryptfs would treat it as part of the password.
- Do not log the secret or the socket contents.

**Command line:**

```text
gocryptfs ... -extpass <self> -extpass askpass -extpass <socket> ...
```

Three separate `-extpass` arguments matter: when only one is given, gocryptfs
splits it on spaces; when two or more are given, they are used literally.
This avoids quoting and paths with spaces. The socket path and binary path
must not start with `-` (they are absolute paths).

**Prompt counts (verified against gocryptfs 2.6.1 source):**

- Mount: `readpassword.Once()` → one extpass invocation.
- Init: `readpassword.Twice()` → **one** extpass invocation; gocryptfs does not
  ask for confirmation when extpass is used. The GUI confirms locally.
- Password change: old password uses extpass; the new password is read via
  `readpassword.Twice(nil, nil)`, which falls back to stdin when there is no
  TTY (one line, no confirmation). See §13 and §18 before implementing.

Enqueue two copies for mount/init so a future gocryptfs version that prompts
twice still works; the unused copy is cleared when the operation ends. For
password change, enqueue the old secret only and write the new password to
stdin.

### 7.5 `GocryptfsRunner`

Owns the foreground mount process and the short-lived commands.

- Detect `gocryptfs`, `fusermount3`, `lsof` with `QStandardPaths::findExecutable`.
- `available()`, `version()` (async `gocryptfs -version`; parse the field before
  the first `;`).
- `mount(cipher, mount, secrets, idleMinutes)`:
  - Start askpass server, enqueue secrets.
  - Build args (§13).
  - `QProcess`, separate channels, working directory `$HOME`.
  - `setChildProcessModifier` on Linux to call
    `prctl(PR_SET_PDEATHSIG, SIGTERM)`: if the GUI dies, gocryptfs is told to
    stop instead of leaving a decrypting process behind. Verify manually that
    gocryptfs handles SIGTERM by unmounting; if it leaves a stale mount, the
    app’s repair flow still handles it.
  - Keep the process alive for the lifetime of the mount (`-fg`).
- `init(cipher, secrets)` / `passwd(...)` (Phase 4): short-lived processes.
- `unmount(mount, lazy)` → `fusermount3 -u` / `-uz`; timeout 8 s.
- Signals: `operationFinished(op, exitCode, stderr, crash)`,
  `processStarted(op)`, `processError(op, errorString)`.
- Capture at most 64 KiB of stderr/stdout for diagnostics. Never store or log
  secrets.
- Timeouts: 120 s for unlock/init (strong scrypt settings can be slow), 15 s
  for unmount, 10 s for version/info/lsof. Kill with `terminate()` then
  `kill()` after a grace period.
- On Backend destruction: stop the process only after attempting a normal
  unmount; if it cannot be unmounted, do not leave the app hanging—log and
  exit. The PDEATHSIG is the backstop.

### 7.6 `Backend`

The only object QML talks to. Exact contract in §8. Responsibilities:

- State machine (§9).
- Path/draft validation (`validateDraft`).
- Preflight checks before unlock/init.
- Orchestrate runner, mount table, config, notifier.
- Poll mount state every 1.5 s when idle; 250 ms while unlocking.
- Reconcile external mounts/unmounts.
- Emit translated-by-QML error **codes**, not sentences.
- Track elapsed unlocked time with `QElapsedTimer` + 1 s timer.
- Collect lock holders on demand.

`lsof` holder collection:

```text
lsof -w -Fpcn +f -- <mount>
```

Parse records: `p<pid>` starts a record, `c<command>`, `n<path>`. Keep the
first name per PID. Limit to 20 rows; expose total. Resolve `/proc/<pid>/comm`
and `/proc/<pid>/cmdline` for a friendly name, truncate to 120 chars. If
`lsof` is missing, return an empty list and show a generic busy message. Do
not kill processes.

### 7.7 File picker

- `FilePicker` abstract: `pickDirectory(title, startPath, callback)`.
- `PortalFilePicker`: `org.freedesktop.portal.FileChooser.OpenFile` on the
  session bus, options `{multiple:false, directory:true, modal:true,
  handle_token:<unique>}`. Connect to `org.freedesktop.portal.Request.Response`
  on the returned handle. Response 0 = selected; parse `uris`, convert with
  `QUrl::toLocalFile`, reject non-local.
- Use an empty `parent_window` for Wayland; Omarchy apps do this. Do not block
  the UI; the callback is async.
- Timeout after 120 s; emit `pickFailed` and let the user type the path
  manually. The form always has editable path fields, so the picker is a
  convenience, not a requirement.
- Copy the Omacut portal picker pattern with its attribution.
- Never use `QFileDialog`.

### 7.8 `Notifier`

- D-Bus `org.freedesktop.Notifications`, object
  `/org/freedesktop/Notifications`.
- `notify(summary, body, urgency, actions)` returns an id; keep the id for the
  unlock notification’s `open` action.
- Connect `ActionInvoked(uint, QString)`; emit `actionInvoked(key)`.
- Hints: `desktop-entry: "gocryptfs-gui"`, `urgency` (0/1/2).
- Strings come from `tr()`; the language can change, but existing
  notifications are ephemeral.
- If the service is absent, silently no-op (or disable the setting with a
  note).
- Notify only on unlock, lock, auto-lock, and critical lock failure. No spam.

### 7.9 `SingleInstance`

- `QLocalServer` name `gocryptfs-gui-<uid>` in the runtime dir.
- Second launch sends `activate\n` and exits 0.
- First instance raises/activates the window:
  `win.showNormal(); win.raise(); win.requestActivate()`.
- On a stale socket (crash), try to connect; if that fails, remove the socket
  file and listen again.
- Bypass for `askpass`, `status`, `doctor`.

### 7.10 `Theme`

Start from the Omarchy template and extend it with the full palette. Watch
`~/.local/state/omarchy/current/theme/colors.toml` and re-arm the watcher after
every change (theme switches replace files/symlinks). Read:

- `accent` (fallback `#FFD60A`)
- `background` (fallback `#0e0e10`)
- `dark_background` → `surface` (fallback `#17171a`)
- `lighter_background` → `elevated` (fallback `#222226`)
- `foreground` (fallback `#f5f5f5`)
- `muted` (fallback `#8a8a8f`)
- `red` → `danger` (fallback `#ff5f57`)
- `green` → `success` (fallback `#34c759`)
- `yellow` → `warning` (fallback `#ffb020`)

Also expose `accentForeground` (WCAG luminance: black or white) and `radius`
from `hyprctl -j getoption decoration:rounding`. Poll every second when
Hyprland is present; no Hyprland → radius 0. Tests inject a temp theme dir and
a fake `hyprctl`.

### 7.11 `Translator`

Use the Omarchy template verbatim in behavior:

- Read `~/.config/omarchy/language`; fall back to `en`.
- Catalogs are flat JSON maps from English source text to translation, in
  `src/i18n/<code>.json`, compiled into the binary.
- English is the key, so untranslated text falls back gracefully.
- Load `en`, then the base language, then the regional file (`pt`, then
  `pt-BR`).
- Counted strings use `qsTr("%n ...", "", count)` and CLDR plural categories.
- Set the default `QLocale` and `QGuiApplication::setLayoutDirection` from
  Omarchy’s registry (`/usr/share/omarchy/default/i18n/locales.json`), with
  Qt’s locale as fallback.
- `changed` → `engine.retranslate()`.

v1 ships `en.json` (needed for plural forms). Phase 5 adds the rest.

### 7.12 `SessionMonitor` (Phase 4)

- Watch `org.freedesktop.login1` system bus:
  - `Lock` signal.
  - `PrepareForSleep(bool)`.
- Emit `sessionLocked` / `sleeping`.
- Backend locks the vault if unlocked. If busy, send a critical notification
  and show a banner on resume.
- Setting `lockOnSessionLock`, default true.

---

## 8. Backend ↔ QML contract

Use these names exactly. UI and backend can be developed in parallel against
this contract.

### Properties

| Property | Type | Meaning |
|---|---|---|
| `state` | string | `noVault`, `locked`, `unlocking`, `unlocked`, `locking`, `broken` |
| `busy` | bool | An operation is in progress |
| `busyAction` | string | `unlock`, `lock`, `create`, `repair`, `install` |
| `vaultName` | string | Display name; defaults to cipher dir basename |
| `cipherDir` | string | Absolute configured cipher path |
| `mountDir` | string | Absolute configured mount path |
| `hasVault` | bool | Config has a vault |
| `vaultMissing` | bool | Config exists but `gocryptfs.conf`/cipher dir is missing |
| `mounted` | bool | `state === "unlocked"` |
| `externalMount` | bool | Mounted by another process/terminal, not this app |
| `gocryptfsAvailable` | bool | Binary found |
| `gocryptfsVersion` | string | e.g. `2.6.1`, empty if unknown |
| `fuseAvailable` | bool | `/dev/fuse` + `fusermount3` |
| `portalAvailable` | bool | File chooser portal present |
| `notificationsAvailable` | bool | Notification service present |
| `errorKind` | string | Code from §10; empty when none |
| `errorDetail` | string | Path, process stderr, or extra context |
| `errorCanCopy` | bool | True when stderr/details are worth copying |
| `holders` | list<object> | `{pid:int, name:string, cmd:string}` |
| `holderCount` | int | Total holders (may exceed the 20 shown) |
| `unlockedSeconds` | int | Seconds since unlock |
| `notificationsEnabled` | bool | Setting |
| `idleLockMinutes` | int | 0 = never |
| `lockOnSessionLock` | bool | Setting (Phase 4) |
| `textSizePercent` | int | UI text size, 80–160 |
| `legacyImported` | bool | One-time notice |
| `existingVaultDetected` | bool | Suggested `~/.vault_cipher` found |
| `lastExitCode` | int | Last gocryptfs/fusermount exit code |
| `appVersion` | string | |

### Invokables

| Method | Behavior |
|---|---|
| `start()` | Called once after load; detect deps, config, mount state |
| `refresh()` | Re-probe deps and mount state |
| `unlock(QString password)` | Preflight + start gocryptfs |
| `lock()` | Normal unmount |
| `forceLock()` | Lazy unmount; only after UI confirmation |
| `repairMount()` | `fusermount3 -uz` for a stale mount, then verify |
| `createVault(cipher, mount, name, password)` | Validate, mkdir 0700, init, save |
| `openVault(cipher, mount, name)` | Validate, save, go to locked |
| `validateDraft(cipher, mount, create)` | Returns `{ok, cipherError, mountError, warning}` codes |
| `browseDirectory(purpose)` | `purpose` = `cipher`/`mount`; async result |
| `openVaultFolder()` | Only when unlocked; `QDesktopServices::openUrl` |
| `forgetVault()` | Clear config after UI confirmation; never delete data |
| `setSetting(QString key, QVariant value)` | Persist + emit `settingsChanged` |
| `copyDiagnostics()` | Return a sanitized text block (no secrets) |
| `launchInstaller()` | Open terminal with `omarchy pkg add gocryptfs`, then poll for 60 s |
| `dismissLegacyNotice()` | |
| `dismissExistingNotice()` | |

### Signals

| Signal | Fired when |
|---|---|
| `stateChanged()` | Any state transition |
| `vaultChanged()` | Paths/name changed |
| `errorChanged()` | Error set or cleared |
| `holdersChanged()` | Holder list updated |
| `settingsChanged()` | Setting changed |
| `directoryPicked(QString purpose, QString path)` | Portal success |
| `pickFailed(QString purpose, QString message)` | Portal failure/cancel |
| `lockBlocked()` | Unmount failed because the mount is busy |
| `toast(QString kind, QString detail)` | `created`, `locked`, `copied`, `installed` |
| `activateRequested()` | Second instance asked to focus |
| `noticeChanged()` | Legacy/existing notices changed |

QML maps error/validation **codes** to `qsTr(...)` so live language switching
works. Backend never emits a translated sentence for the GUI.

### Error / validation codes

`missingGocryptfs`, `missingFuse`, `missingConfig`, `cipherMissing`,
`cipherNotEmpty`, `mountMissing`, `mountNotEmpty`, `mountBusy`, `wrongPassword`,
`passwordEmpty`, `passwordMismatch`, `passwordTooLong`, `passwordNewline`,
`readPassword`, `processFailed`, `fuseFailed`, `permission`, `nestedPaths`,
`samePath`, `systemPath`, `differentVaultMounted`, `alreadyMountedElsewhere`,
`brokenMount`, `configCorrupt`, `configUnreadable`, `unknown`.

`validateDraft` returns these same codes in `cipherError` / `mountError`, plus
`warning` (`alreadyMounted`, `weakPassword`, `permissionsLoose`).

---

## 9. State machine and flows

### States

```text
noVault ──create success──▶ locked
noVault ──open existing───▶ locked
locked ──unlock───────────▶ unlocking ──mount visible──▶ unlocked
unlocking ──exit 12───────▶ locked (+ wrongPassword)
unlocking ──other failure─▶ locked (+ error)
unlocked ──lock───────────▶ locking ──unmounted──▶ locked
locking ──busy────────────▶ unlocked (+ mountBusy + holders)
unlocked ──mount gone─────▶ locked (+ notification)
any ──stale mount─────────▶ broken
broken ──repair───────────▶ locked
locked ──config gone──────▶ noVault
```

`errorKind` is orthogonal to state; do not add an `error` state.

### Unlock sequence

1. QML calls `unlock(password)`.
2. If already mounted:
   - same cipher → adopt/refresh, no password needed.
   - different cipher → `differentVaultMounted`, stop.
   - other filesystem → `mountNotEmpty`/error, stop.
3. Preflight: binary, `/dev/fuse`, config exists/readable, mount dir exists or
   can be created 0700, mount dir empty, paths not nested, cipher not mounted
   elsewhere.
4. Clear error; `state=unlocking`, `busy=true`, `busyAction=unlock`.
5. Runner starts askpass server + gocryptfs in foreground.
6. Poll mount table every 250 ms; timeout 120 s.
7. Mount visible and source matches → `state=unlocked`, `busy=false`, start
   elapsed timer, notify, clear secret.
8. Process exits before mount:
   - 12 → `wrongPassword` (clear password field, keep focus).
   - 9 → `readPassword` (internal channel).
   - 6/10/19/23/24/1/11 → mapped code + stderr detail.
   - crash signal → `processFailed`.
9. Timeout → terminate/kill, `processFailed` with “gocryptfs did not finish
   mounting”.
10. Never transition to `unlocked` on exit code alone; always confirm with
    mountinfo.

### Lock sequence

1. `state=locking`, `busy=true`.
2. If not mounted: reconcile to `locked`; done.
3. Verify the mount is gocryptfs; never unmount another filesystem.
4. Run `fusermount3 -u <mount>`.
5. Success → wait for gocryptfs to exit (5 s), then verify mountinfo gone.
   If still mounted, fall back to `fusermount3 -uz` **only with user
   confirmation**; otherwise error.
6. Busy → keep `state=unlocked`, collect holders, set `errorKind=mountBusy`,
   emit `lockBlocked`.
7. `forceLock()` → `fusermount3 -uz`, verify, stop process, `state=locked`.
   The UI must require an explicit “I understand” confirmation before calling
   this.
8. On success: clear error/holders, stop elapsed timer, notify, optionally
   `rmdir` an empty mount dir that this operation created.

### Create sequence

1. Validate draft in create mode.
2. `mkdir -p` cipher and mount; chmod 0700. Track which dirs were created.
3. If cipher dir is non-empty → `cipherNotEmpty`; if mount dir non-empty →
   `mountNotEmpty`.
4. `gocryptfs -init` with one askpass secret.
5. Success → verify `gocryptfs.conf`, save config, `state=locked`, toast
   “Vault created”, clear form. Do not auto-unlock; focus the password field.
6. Failure → keep `noVault`, mapped error + stderr. Do not delete user data.
   Remove only empty directories this operation created, and only on failure.

### Open-existing sequence

1. Validate in open mode: cipher dir exists, is a dir, contains
   `gocryptfs.conf`; mount dir is empty/creatable; paths not nested.
2. Save config, `state=locked`, focus password. If the vault is already
   mounted at the chosen mount, adopt and go straight to `unlocked`.
3. Never read the vault contents without the password; `-info` is allowed
   because it strips secrets.

### Quit sequence (QML-owned)

- `onClosing`: if `busy` → reject close and keep the busy overlay. If
  `state=unlocked` → reject close, open `QuitDialog`. Otherwise allow close.
- `QuitDialog` “Lock and quit” → set `quitAfterLock=true`, call `backend.lock()`.
- On `stateChanged` to `locked` with `quitAfterLock` → `allowClose=true; win.close()`.
- If `lockBlocked` → open `LockBlockedDialog`; Cancel resets `quitAfterLock`.
- `Q` runs the same `requestQuit()` function as the window close button.
- Never quit while the vault is unlocked. There is no “quit without locking”
  option; PDEATHSIG would stop gocryptfs anyway.

### Broken mount / repair

- Detect via `stat` → `ENOTCONN`, or mountinfo entry + stat failure.
- `state=broken`; show the repair banner and disable unlock.
- `repairMount()` → `fusermount3 -uz <mount>`; verify stat/mountinfo; then
  `locked` (or `noVault` if config vanished).
- Do not auto-repair silently. Explain that repair only unmounts the stale
  view and does not touch encrypted data.
- If repair fails, show the exact command for manual recovery.

### External mount reconciliation

- On startup and every idle poll: if mountinfo shows `fuse.gocryptfs` at the
  configured mount with the matching cipher source, set `unlocked`,
  `externalMount=true`.
- If the mount disappears, set `locked`, notify “Vault locked”, stop the timer.
- If the user mounts the same cipher elsewhere, show a warning and do not
  mount twice.

---

## 10. UI specification

One window, one job. Dimensions 900×640, minimum 720×520. Material Dark,
theme background, accent for primary actions.

### Layout

```text
┌──────────────────────────────────────────────────────┐
│  [mark]  Vault · Personal vault          [Locked]  ? │
│                                                      │
│  ┌────────────────────────────────────────────────┐  │
│  │  Cipher   /home/user/.vault_cipher      [copy] │  │
│  │  Mount    /home/user/Vault              [copy] │  │
│  │                                                │  │
│  │  [ Password                              (o) ] │  │
│  │  [            Unlock  (Space)               ]  │  │
│  └────────────────────────────────────────────────┘  │
│                                                      │
│  Locked · files are encrypted                        │
│  Change locations                                 S  │
└──────────────────────────────────────────────────────┘
```

### Views (StackLayout inside `Main.qml`)

1. **NoVaultView**
   - Hero padlock icon, “No vault here”.
   - Suggested cipher/mount paths.
   - Primary: “Create a vault” (C). Secondary: “Open an existing vault” (E).
   - If `existingVaultDetected`, a banner: “Existing vault found at …” with
     “Use it”.
   - If `vaultMissing`, title “Vault not found”, body explains the folder may
     be on an unmounted drive; actions Locate / Create new / Forget.
2. **LockedView**
   - Vault name, cipher/mount rows with copy buttons.
   - Password field focused; unlock primary.
   - Inline `ErrorBanner` for wrong password/busy/process errors.
   - “Change locations” secondary.
   - If `state=broken`, replace the password area with the repair banner.
3. **UnlockedView**
   - “Unlocked for 12 min”, green status.
   - Mount path prominent.
   - Primary: “Open in Files” (Space). Secondary: “Lock vault” (L).
   - Explanation: “Files are decrypted on the fly. Changes are written back
     encrypted.”
4. **VaultForm** (create/open/locations modes, replaces the content area)
   - Material `TextField`s: cipher path + Browse, mount path + Browse, optional
     name, password + repeat (create only).
   - Field labels, Browse buttons, and action buttons share aligned columns.
   - Inline validation under each field.
   - Warning block for create: never edit the cipher folder; lost password =
     lost data; back up `gocryptfs.conf`.
   - Create/Open primary, Cancel/Back secondary.
5. **Overlays/dialogs**
   - `SettingsDialog`: locations, idle lock, session lock, text size,
     notifications, diagnostics, Forget vault. Changing idle lock while
     mounted applies on the next unlock; show a note.
   - `HelpOverlay`: shortcut table.
   - `BusyOverlay`: spinner + “Unlocking…” / “Locking…” / “Creating…”.
   - `LockBlockedDialog`: holder list, Retry, Force lock (checkbox).
   - `QuitDialog`: Lock and quit / Cancel.
   - `Toast`: transient bottom-center message.

### Shortcuts

| Key | Action |
|---|---|
| `Space` | Primary action: unlock when locked, open folder when unlocked |
| `Enter` | Submit password / form |
| `L` | Lock |
| `O` | Open in Files |
| `C` | Create vault |
| `E` | Open existing / change locations |
| `S` | Settings |
| `?` / `F1` | Help overlay |
| `Esc` | Close overlay/dialog, clear error |
| `Q` | Quit (lock first if unlocked) |
| `Tab` / `Shift+Tab` | Focus navigation |

**Critical trap:** single-letter `Shortcut`s with
`context: Qt.ApplicationShortcut` fire while a `TextField` has focus. Every
single-key shortcut must be `enabled: !win.textInputActive`. Each text field
sets a shared `textInputActive` property on focus changes. `Escape` and the
password field’s `Enter` are handled locally. Otherwise typing `s` in a
password triggers Settings, and `Space` opens a folder while typing.

### Visual tokens

- Window: `theme.background`.
- Cards: `theme.surface`, 1 px border `theme.elevated`.
- Primary: `theme.accent` with `theme.accentForeground`.
- Danger: `theme.danger`; success: `theme.success`; warning: `theme.warning`.
- Corner radius: `theme.radius` on cards/dialogs/panels; small controls
  `Math.min(4, theme.radius)`. Omarchy default is 0 → sharp.
- Typography: default system font; title 26 px DemiBold, body 15 px, paths
  13 px monospace.
- Status: colored dot + text, never color alone.
- Animations: 120–160 ms opacity/scale; no distracting motion.
- Focus: visible 2 px accent ring; keyboard users must always see focus.

### QML implementation notes

- `ApplicationWindow` with `Material.theme: Material.Dark`,
  `Material.accent: theme.accent`, `Material.roundedScale: theme.radius`.
- Every file using `Material.*` imports `QtQuick.Controls.Material`.
- Material `TextField` floats its `placeholderText` as the label. Do not add a
  separate label above it.
- Use `QsTr` for every visible string; `%1` placeholders, no sentence
  concatenation; counted strings with `%n`.
- Mirror the root item for RTL (`LayoutMirroring.enabled` based on
  `Qt.application.layoutDirection`). Keep file paths left-to-right inside a
  non-mirrored child; use plain text, selectable, with a copy button.
- `font.pixelSize` is an integer.
- A `MouseArea` inside a `Flickable` needs `preventStealing: true` (only if a
  scroll area is used).
- `ListView` pins delegates to `x: 0`; center content inside a full-width
  delegate (only if a list is used).
- Dialogs: `modal: true`, `focus: true`, focus the password field on open.
- Password field:
  `echoMode: TextInput.Password`,
  `inputMethodHints: Qt.ImhHiddenText | Qt.ImhSensitiveData |
  Qt.ImhNoPredictiveText | Qt.ImhNoAutoUppercase`.
  Reveal toggle; clear immediately after calling `backend.unlock()`. Reject
  newlines. Show a Caps Lock hint if the key event modifiers indicate it.
- Do not put the password in any other QML property, `Settings`, or log.

### Accessibility

- `Accessible.name` on icon-only buttons, password field, and status pill.
- Logical tab order; focus visible.
- Status text is explicit (“Locked”, “Unlocked”, “Needs repair”), not only a
  color.
- Contrast: `accentForeground` is computed, not hardcoded.
- Long paths wrap or elide in the middle with a tooltip and copy button.

---

## 11. Security model

**Guarantees**

- Password never in argv, environment, config, logs, notifications, or crash
  dumps (core dumps disabled).
- Password travels QML → C++ `QByteArray` → private 0700 Unix socket → extpass
  helper → gocryptfs stdout. It never touches disk.
- Socket directory 0700, socket 0600, random name, one operation lifetime.
- Secrets cleared after use; queue cleared; helper clears its buffer.
- No shell interpolation: all commands use `QProcess` argument lists.
- Config contains paths only, mode 0600.
- gocryptfs runs with `-fg -nosyslog`; no `-allow_other`, no `-suid`, no
  `-dev`.
- PDEATHSIG stops the decryptor if the GUI dies.
- Never unmount a filesystem that is not gocryptfs.
- Never force/lazy unmount without explicit confirmation.
- Never delete encrypted data, even on “Forget vault”.

**Limits (document in README)**

- The password exists in process memory while unlocking; a same-user attacker
  with ptrace/memory access can read it. This design prevents the common
  leaks, not a compromised user session.
- QML `TextField` uses a `QString` (UTF-16) for input; the field is cleared
  immediately, but copies may exist in Qt’s memory. A fully hardened password
  widget would need a custom C++ control; out of scope.
- If the app is killed with SIGKILL, PDEATHSIG asks gocryptfs to stop; if the
  mount becomes stale, the repair flow handles it. The files remain encrypted
  at rest.

**Permission checks**

- Create dirs 0700.
- Warn if an existing cipher dir is group/other readable, with a “Fix
  permissions” action that runs `chmod 700` only on explicit user request.
- Do not chmod `$HOME` or system paths.

---

## 12. Config, paths, and migration details

### Path validation

Reject:

- Empty, relative, NUL/newline, root `/`, `$HOME`, `/home`, `/boot`, `/etc`,
  `/usr`, `/proc`, `/sys`, `/dev`.
- `mountDir == cipherDir`.
- Either path an ancestor of the other (`/a` and `/a/b`).
- Mount path currently holding a non-gocryptfs filesystem.
- Cipher already mounted at a different path.
- Mount dir non-empty when unmounted (for create and unlock).
- Missing `gocryptfs.conf` in open mode.
- Unreadable/unwritable where needed.

Allow:

- `/mnt/...`, `/run/media/...` (external drives), hidden home dirs.
- A mount dir that does not exist yet; create it 0700.
- A cipher dir that does not exist in create mode; create it 0700.

### Name

- Default: basename of cipher dir, without a leading dot.
- Trim; max 64 chars; no control characters or `/`.
- Editable in create/open; stored in config.

### Legacy import details

- Legacy paths may use `~`; expand.
- `$HOME` / `${HOME}` expansion is supported for import only.
- Any other `$`/backtick/command substitution is left literal and will fail
  validation; never execute.
- Preserve the legacy file; do not write it.
- Show a dismissible notice: “Imported locations from gocryptfs-tui.”

### Default detection

- If no config and `~/.vault_cipher/gocryptfs.conf` exists, prefill and show
  “Existing vault found”. Do not auto-save.
- If `~/Vault` exists and is empty, suggest it; if non-empty, suggest
  `~/Vault` but validation will require the user to choose another folder.

---

## 13. gocryptfs integration reference

Verified against the gocryptfs 2.6.1 man page and source; re-verify after
upgrading.

### Commands

```text
# Version
gocryptfs -version

# Init (one extpass call; no confirmation)
gocryptfs -init \
  -extpass /usr/bin/gocryptfs-gui -extpass askpass -extpass /run/user/1000/gocryptfs-gui/askpass-...sock \
  -- /home/user/.vault_cipher

# Mount (one extpass call; stays in foreground)
gocryptfs -fg -nosyslog \
  -extpass /usr/bin/gocryptfs-gui -extpass askpass -extpass /run/user/1000/gocryptfs-gui/askpass-...sock \
  -- /home/user/.vault_cipher /home/user/Vault

# Optional idle auto-unmount
gocryptfs ... -idle 15m ...

# Info (no password, strips sensitive data)
gocryptfs -info -- /home/user/.vault_cipher

# Unmount
fusermount3 -u /home/user/Vault
fusermount3 -uz /home/user/Vault   # lazy, only with confirmation
```

### Exit codes

| Code | Meaning | UI code |
|---|---|---|
| 0 | success | — |
| 1 | usage | `processFailed` |
| 6 | cipher dir missing/not empty/not a dir | `cipherNotEmpty`/`cipherMissing` |
| 7 | init error | `processFailed` |
| 8 | load config error | `configUnreadable` |
| 9 | password read error (extpass failed) | `readPassword` |
| 10 | mount point invalid/not empty | `mountNotEmpty` |
| 11 | other | `processFailed` |
| 12 | password incorrect | `wrongPassword` |
| 13 | scrypt params | `processFailed` |
| 15 | SIGINT | `processFailed` |
| 19 | fuse.NewServer failed (fusermount) | `fuseFailed` |
| 22 | empty password | `passwordEmpty` |
| 23 | open config failed | `missingConfig` |
| 24 | write config failed | `permission` |
| 26 | fsck errors | `processFailed` |
| 27 | deprecated filesystem | `processFailed` |
| 31 | FIDO2 error | `processFailed` |

### Quirks that must be encoded in tests

1. **Default mode daemonizes.** Without `-fg`, the process exits while the
   mount remains; error capture and lifecycle are lost. Always use `-fg` and
   keep the `QProcess`.
2. **`-extpass` argument splitting.** One `-extpass "cmd args"` is split on
   spaces; two or more are literal. Use three: binary, `askpass`, socket.
3. **Init calls extpass once**, not twice, even though the terminal flow asks
   for confirmation. Confirm in the UI.
4. **Password change is different.** `-passwd` reads the old password via
   extpass, then calls `readpassword.Twice(nil, nil)` for the new one. With no
   TTY it falls back to one line on stdin, no confirmation. Implement only
   with a real integration test; otherwise use a PTY. Do not ship it on
   source-reading alone.
5. **Single-dash long options** are rewritten to double-dash; an `-extpass`
   value starting with `-` needs `-extpass=-X`. Our absolute paths avoid it.
6. **`-info` is safe** and strips sensitive config fields. Do not read/print
   the encrypted key or scrypt salt.
7. **Do not use `-masterkey`, `-passfile`, or `-zerokey`** in the app.
8. **`-nosyslog`** keeps diagnostics on stderr when foreground.
9. **`-idle`** only counts activity through the mount; open files/cwd prevent
   idling. Document this in Settings.
10. **FUSE unmounts are unprivileged** via `fusermount3`; do not use `sudo` or
    `umount`.

---

## 14. Omarchy integration

### Theme

- `~/.local/state/omarchy/current/theme/colors.toml`.
- Watch the theme dir and re-arm after every switch.
- Fallback accent `#FFD60A`.
- Radius: `hyprctl -j getoption decoration:rounding` → `int`.
- Do not modify Omarchy config.

### Language

- `~/.config/omarchy/language` (e.g. `en`, `da`, `pt-BR`).
- Locale registry: `/usr/share/omarchy/default/i18n/locales.json`.
- Use `Qt.locale()` for numbers/dates; read `translator.language` in bindings
  that format values so they re-render on a switch.
- Right-to-left mirroring for `ar`, `he`, `fa`, `ur`.
- Translate the `.desktop` `Name`/`Comment` with underscore region codes
  (`pt_BR`).

### Notifications

- D-Bus only; no `notify-send` subprocess.
- Action “Open” on unlock.
- Critical urgency for lock failure.

### File manager

- `QDesktopServices::openUrl(QUrl::fromLocalFile(mountDir))`.
- Nautilus is the default here. If it fails, show the path with a copy button.
- Never open the cipher dir as the primary action; offer it only in Settings
  with the “never edit” warning.

### Installer action

- If gocryptfs is missing:
  - Show the package command: `omarchy pkg add gocryptfs`.
  - “Open terminal to install” runs
    `xdg-terminal-exec --app-id=gocryptfs-gui-install -e omarchy pkg add gocryptfs`.
  - Poll `QStandardPaths::findExecutable("gocryptfs")` every 2 s for 60 s,
    then refresh.
  - “Copy command” fallback.
- Do not use `pkexec`; no polkit agent is running.

### Packaging

`pkgbuild/PKGBUILD`:

```sh
pkgname=gocryptfs-gui
pkgver=0.1.3
pkgrel=1
pkgdesc='Unlock encrypted gocryptfs vaults from the desktop'
arch=('x86_64' 'aarch64')
license=('MIT')
depends=(
  'gocryptfs' 'fuse3'
  'qt6-base' 'qt6-declarative' 'qt6-wayland' 'qt6-svg'
  'xdg-desktop-portal' 'hicolor-icon-theme' 'lsof'
)
makedepends=('gcc' 'make')
source=()
sha256sums=()

build() {
  cd "$startdir/.."
  ./bin/build
}

package() {
  cd "$startdir/.."
  install -Dm755 build/gocryptfs-gui "$pkgdir/usr/bin/gocryptfs-gui"
  install -Dm644 LICENSE "$pkgdir/usr/share/licenses/$pkgname/LICENSE"
  install -Dm644 pkgbuild/gocryptfs-gui.svg \
    "$pkgdir/usr/share/icons/hicolor/scalable/apps/gocryptfs-gui.svg"
  install -Dm644 pkgbuild/gocryptfs-gui.desktop \
    "$pkgdir/usr/share/applications/gocryptfs-gui.desktop"
}
```

`.desktop`:

```ini
[Desktop Entry]
Type=Application
Name=Vault
GenericName=Encrypted Vault
Comment=Unlock encrypted gocryptfs vaults
Exec=gocryptfs-gui
TryExec=gocryptfs-gui
Icon=gocryptfs-gui
Terminal=false
Categories=Utility;Security;
Keywords=gocryptfs;encryption;vault;crypt;lock;
StartupWMClass=gocryptfs-gui
StartupNotify=true
```

Icon: square 64×64 SVG, accent rounded square, dark padlock with keyhole.
Starting point:

```svg
<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 64 64" width="64" height="64">
  <rect width="64" height="64" rx="14" fill="#FFD60A"/>
  <path d="M22 29v-4a10 10 0 0 1 20 0v4" fill="none" stroke="#1a1a1a"
        stroke-width="5" stroke-linecap="round"/>
  <rect x="17" y="28" width="30" height="23" rx="4" fill="#1a1a1a"/>
  <circle cx="32" cy="38" r="3.5" fill="#FFD60A"/>
  <rect x="30.5" y="39" width="3" height="7" rx="1.5" fill="#FFD60A"/>
</svg>
```

Build scripts exactly as the Omarchy template:

- `bin/build`: `qmake6`, `make -j$(nproc)`, print the binary path.
- `bin/test`: build tests offscreen, run with
  `QT_QPA_PLATFORM=offscreen`.
- `bin/install`: `bin/build` then `makepkg -fsi`.

`.gitignore`:

```text
/build/
/pkgbuild/pkg/
/pkgbuild/src/
*.pkg.tar.*
```

---

## 15. CLI (read-only, no display)

Useful for agents/diagnostics, not a second UI.

```text
gocryptfs-gui                  # GUI
gocryptfs-gui --version
gocryptfs-gui status [--json]
gocryptfs-gui doctor [--json]
gocryptfs-gui askpass <socket> # internal
```

- `status`: read config + mount table; report vault paths, state, mount source,
  gocryptfs availability/version. No password. Exit 0 if it can report; 1 on
  internal error. `--json` is stable.
- `doctor`: checks binary, `/dev/fuse`, `fusermount3`, config readability,
  cipher/config existence, mount dir writability/emptiness, nesting, portal,
  notifications, Hyprland. Exit 1 if a required check fails; `--json` with
  `{ok, checks:[{id,status,detail}]}`.
- Use `QCoreApplication`; no `QGuiApplication`, no `QT_QPA_PLATFORM` needed.
- Never add an unlock/CLI password path.

---

## 16. Testing strategy

### Unit tests (`tests/gocryptfs_gui_tests.cpp`)

Config:

- Defaults; round-trip; atomic save; mode 0600; corrupt file preserved.
- Legacy parse: quotes, `~`, `$HOME`, malicious `$(...)` not executed; partial
  config ignored.
- Path expansion and normalization.

Validation:

- Reject root/home/system paths, same path, nested paths.
- Create mode: missing/empty dirs allowed; non-empty rejected.
- Open mode: missing `gocryptfs.conf` rejected; unreadable rejected.
- Mount dir holding another filesystem rejected.
- Non-empty mount dir rejected.

MountTable:

- Parse fixtures with normal mount, spaces (`\040`), unicode, nested mounts,
  optional fields, other filesystems.
- `isGocryptfsAt`, source comparison, `mountedElsewhere`.
- `probe`: mounted, unmounted, stale (injected `stat` result if practical),
  missing.

Askpass:

- Serves secrets in order; one connection per secret.
- Refuses extra connections/empty queue.
- Socket mode 0600, dir 0700.
- Rejects newline-containing secrets.
- Helper writes only the password to stdout; errors go to stderr.

Runner:

- `buildMountArgs`: no secret in args; `-fg`, `-nosyslog`, three `-extpass`
  args, `--`, cipher, mount, optional `-idle`.
- `buildInitArgs`.
- Exit-code mapping (6, 9, 10, 12, 19, 22, 23, 24).
- Stderr capture capped.

Backend with fakes:

- Unlock success: `locked → unlocking → unlocked`, notification, timer.
- Wrong password: stays `locked`, `wrongPassword`, secret cleared.
- Init success: config saved, `locked`, toast; failure keeps `noVault`.
- Lock success: `unlocking → locked`.
- Lock busy: stays `unlocked`, `mountBusy`, holders populated; `forceLock`
  uses lazy and reaches `locked`.
- Broken mount detected and repaired.
- External mount adopted; external unmount reconciles to `locked`.
- Different vault mounted at path is refused.
- Quit flow is QML-owned; test `lock()` transitions and `lockBlocked`.

Theme/Translator:

- Accent fallback and palette parsing; radius from fake `hyprctl`.
- Language fallback (`pt-BR` → `pt` → `en`), plurals, RTL direction.

Notifier/portal:

- Extract pure parsers (`parseLsof`, portal `Response` URI parsing) and test.
- Fake notifier records summary/actions; Backend opens folder on `open`.

### Real integration test (must exist)

Skip with `QSKIP` if `gocryptfs` or `/dev/fuse` is unavailable; otherwise:

1. Create temp cipher/mount dirs.
2. `Backend` with real `ConfigStore`, `GocryptfsRunner`, `MountTable`.
3. Create vault with a known password.
4. Unlock; wait for `unlocked`.
5. Write a plaintext file through the mount; read it back.
6. Lock; verify unmounted.
7. Verify the cipher dir does not contain the plaintext filename/content.
8. Unlock again; read the file.
9. Wrong password leaves `locked`.
10. (Phase 4) Change password; old fails, new works.

This is the test that catches extpass/socket/lifecycle mistakes. Run it before
calling the implementation done.

### QML tests / screenshots

- `tests/ui_preview.cpp` loads `qrc:/Main.qml` with real Backend + fakes,
  offscreen, and grabs `window->grabWindow()` for:
  no vault, locked, unlocking, unlocked, broken, error, help, settings,
  create form.
- Set `QT_FORCE_STDERR_LOGGING=1`; fail the test on QML warnings.
- Use the default accent `#FFD60A` and radius 0 for README screenshots so they
  do not depend on the current theme.
- Screenshot content must be fake/generic: no real user paths or names.

### Manual QA on Omarchy

- Fresh config, no gocryptfs → setup banner, install-in-terminal, retry.
- Legacy config import; default `~/.vault_cipher` detection.
- Create → lock → unlock → write file → lock → unlock.
- Wrong password, empty password, mismatch, overlong password.
- Non-empty mount dir; nested paths; root/home paths.
- Busy lock (open a file in Nautilus and `cd` into the mount in a terminal):
  holder list, Retry, Force with checkbox.
- Kill gocryptfs while mounted → stale mount banner → Repair.
- External `fusermount3 -u` → app reconciles.
- External mount in a terminal → app adopts.
- Quit while unlocked; lock-and-quit; busy force path.
- `kill -9` the app while unlocked → verify PDEATHSIG stops gocryptfs and the
  mount is gone (or repair works).
- Theme switch live; `hyprctl keyword decoration:rounding 12` → corners.
- `omarchy language da` → live strings, layout; `ar` → RTL.
- Notification action opens Nautilus.
- Portal picker cancel and success.
- Wayland app id/icon in launcher and window.
- HiDPI scaling.
- 15-minute idle lock with `-idle` (set 1 minute for the test).
- Screen lock/sleep (Phase 4).

---

## 17. Phased work plan

Parallel tracks are possible: backend (A), UI against the contract (B),
packaging/docs/i18n (C). Merge at the integration test.

### Phase 0 — Scaffold

- [ ] `git init`; add `.gitignore`, `LICENSE` (MIT + Omacut/Monologue notice).
- [ ] `gocryptfs-gui.pro` with `core gui qml quick quickcontrols2 network dbus`.
- [ ] `bin/build`, `bin/test`, `bin/install` (executable).
- [ ] Empty `Main.qml` window with theme/translator context properties.
- [ ] `src/resources.qrc`; icon placeholder.
- [ ] Definition of done: `bin/build` opens a window; `bin/test` runs.

### Phase 1 — Core backend

- [ ] `ConfigStore` + tests + legacy import.
- [ ] `MountTable` parser/probe + tests.
- [ ] `AskpassServer` + helper + tests.
- [ ] `GocryptfsRunner` args, process lifecycle, exit mapping + tests.
- [ ] `Backend` state machine with fakes + tests.
- [ ] Real integration lifecycle test.
- [ ] `status`/`doctor` CLI.
- [ ] Definition of done: all backend tests pass; real test passes when
  gocryptfs is installed; no password in argv/env/logs.

### Phase 2 — UI flows

- [ ] Main window, header, status pill, views.
- [ ] Create/open form with validation and portal picker.
- [ ] Unlock/lock, error banners, busy overlay.
- [ ] Broken mount repair UI.
- [ ] Quit / lock-blocked dialogs.
- [ ] Settings, help overlay, toast.
- [ ] Offscreen QML harness + screenshots; no warnings.
- [ ] Definition of done: all legacy flows work by keyboard and mouse.

### Phase 3 — Desktop integration

- [ ] D-Bus notifications + Open action.
- [ ] Single instance + activation.
- [ ] External mount reconciliation.
- [ ] Installer action via `xdg-terminal-exec`.
- [ ] File manager open.
- [ ] Definition of done: notifications, launcher activation, and external
  mounts behave.

### Phase 4 — Security and polish

- [ ] PDEATHSIG; verify with `kill -9`.
- [ ] `SessionMonitor` (logind Lock/PrepareForSleep).
- [ ] Idle auto-lock setting (`-idle`).
- [ ] Permission warning/fix.
- [ ] Password change (only with real integration test; see §13 quirk 4).
- [ ] Copy diagnostics (sanitized).
- [ ] Definition of done: security checklist passes; no force unmount without
  confirmation.

### Phase 5 — Packaging, docs, translations

- [ ] PKGBUILD, desktop file, icon; `bin/install` puts app in launcher.
- [ ] README: screenshot, install, shortcuts, security model, troubleshooting.
- [ ] English catalog; then Omarchy’s 50 languages (LLM-assisted, reviewed).
- [ ] Desktop `Name`/`Comment` translations.
- [ ] Optional: multi-vault library, keyring/FIDO2 (explicitly out of v1).

---

## 18. Acceptance criteria

A release is done when all are true:

1. On Omarchy Wayland, create, unlock, lock, open folder, change locations,
   repair, forget, and quit all work.
2. The password never appears in `ps`, `/proc/*/environ`, config, logs, or
   notifications. `grep -R` the config and diagnostics to prove it.
3. A wrong password leaves the app in `locked` with a clear retry, not a
   crash or a silent failure.
4. Busy mounts show holders; force/lazy unmount requires explicit
   confirmation; no force without it.
5. Stale mounts are detected and repairable; repair does not touch data.
6. No normal quit path leaves the vault unlocked; PDEATHSIG covers a crash
   of an app-owned mount. An externally mounted vault is locked by the quit
   flow, and remains if the app is SIGKILLed (documented).
7. Theme accent, palette, radius, and language change live without restart.
8. No `QFileDialog`; portal picker works; manual path entry is always
   available.
9. All unit tests pass; the real gocryptfs lifecycle test passes when
   installed; QML harness has no warnings.
10. `bin/install` installs the binary, icon, and `.desktop`; the app appears
    in the Omarchy launcher and matches its Wayland app id.
11. README has a screenshot, shortcut table, security model, and
    troubleshooting.
12. The app degrades gracefully when gocryptfs/FUSE is missing; it does not
    pretend the vault is locked/unlocked incorrectly.

---

## 19. Pitfalls and gotchas

- **gocryptfs daemonizes by default.** Use `-fg`; otherwise QProcess exits and
  you lose lifecycle/error capture.
- **Extpass splitting.** Use three `-extpass` args; a single one is split on
  spaces.
- **Init only calls extpass once.** Do not wait for a second call.
- **Password change is not fully non-interactive.** The new password uses
  stdin/terminal, not extpass. Test before shipping.
- **Stale FUSE mount `stat` returns `ENOTCONN`.** Treat it as broken, not
  “not mounted”.
- **Never `rmdir`/delete a user directory** just because it is empty. Track
  app-created dirs.
- **Never unmount a non-gocryptfs filesystem** at the configured path.
- **Single-letter shortcuts vs text fields.** Guard every single-key shortcut
  with `!textInputActive`, or typing a password will trigger Settings/Help.
  Also disable app-wide shortcuts while a modal (settings/help/quit) is open,
  except `Esc`.
- **Material `TextField` labels.** Use `placeholderText`; don’t add a separate
  label above.
- **Material attached properties.** Import `QtQuick.Controls.Material` in
  every file that sets `Material.*`.
- **QML type names.** Do not name a component `Dialog.qml`, `Button.qml`,
  etc.
- **RTL + paths.** Mirror the layout, keep paths LTR.
- **Wayland activation.** `requestActivate()` is best effort; no crashes if
  the compositor ignores it.
- **Fonts.** Use the system font; do not bundle a font. Paths in monospace.
- **No shell.** Never build command strings with `system()`; use argv arrays.
- **No secrets in logs.** Even debug logging must not print argv for the
  mount/init commands (the socket path is fine; the password is not there,
  but be strict).
- **Exit code 9** is a password-read failure, not a wrong password (12).
- **`lsof +f`** can be slow on huge filesystems; cap/timeout and only run on
  a busy lock.
- **Portal dialogs** need an event loop; connect the Response signal before
  the call returns, use a unique `handle_token`.
- **No `QFileDialog` and no QML `FileDialog`.** Use the portal; keep manual
  path entry as the fallback.
- **No polkit agent** in this environment; don’t call `pkexec`.

---

## 20. Open questions / decisions to confirm before coding

1. **Name:** keep `gocryptfs-gui`, or use a short Omarchy-style name (`vault`,
   `crypt`)? The plan assumes `gocryptfs-gui`.
2. **Multi-vault:** v1 single vault, or add a vault list now? Plan: later.
3. **Password change:** include in v1 only if the stdin/PTY path is tested;
   otherwise Phase 4.
4. **Session-lock auto-lock:** default on in Phase 4? Plan: yes.
5. **Idle lock:** default off; offer 5/15/30/60 minutes.
6. **Translations:** English-only v1, or all 50 catalogs before release?
   Plan: infrastructure + English, then catalogs.
7. **Quit behavior:** always lock on quit (chosen), or allow a keep-mounted
   mode? A keep-mounted mode conflicts with PDEATHSIG and is not planned.
8. **Installer:** open terminal vs. require the user to run the command.
   Plan: terminal action plus copy.

---

## Appendix A — UI string inventory (English source keys)

Use these exact keys in `qsTr()` so translators can work from one list. Add
`%1`/`%2` placeholders rather than concatenating.

**App/status**
`Vault`, `Locked`, `Unlocked`, `Unlocking…`, `Locking…`, `Creating…`,
`Repairing…`, `No vault`, `Needs repair`, `Unlocked for %1`,
`Locked · files are encrypted`, `Files are decrypted on the fly. Changes are
written back encrypted.`

**Actions**
`Unlock`, `Lock`, `Unlock vault`, `Lock vault`, `Open in Files`, `Open`,
`Create a vault`, `Open an existing vault`, `Change locations`, `Settings`,
`Retry`, `Cancel`, `Back`, `Force lock`, `Lock and quit`, `Quit`, `Copy`,
`Copied`, `Browse…`, `Show password`,
`Hide password`, `Forget vault`, `Repair`, `Use it`, `Dismiss`, `Install`,
`Copy command`, `Open terminal to install`, `Refresh`.

**Fields/labels**
`Password`, `Repeat password`, `Cipher folder`, `Mount folder`, `Vault name`,
`Name`, `Cipher`, `Mount`, `Notifications`, `Lock after inactivity`,
`Lock when the screen locks`, `Lock vault when the app closes`, `Never`,
`%n minutes`, `Version`, `Diagnostics`, `About`.

**Errors**
`Wrong password. Try again.`, `The cipher folder is not empty.`,
`The mount folder is not empty.`, `No gocryptfs.conf found in this folder.`,
`gocryptfs is not installed.`, `FUSE is not available.`,
`The vault folder is missing.`, `The vault is already mounted at %1.`,
`A different vault is mounted at %1.`, `Another filesystem is mounted at %1.`,
`The vault is in use.`, `Close the apps using the vault and try again.`,
`Could not read the password.`, `gocryptfs exited unexpectedly.`,
`The selected folders cannot be used.`, `Permission denied.`,
`The mount is stale.`, `Repair failed.`, `This can take a while for strong
password settings.`

**Warnings**
`Never edit files inside the cipher folder.`, `If you lose this password, your
files cannot be recovered.`, `Back up gocryptfs.conf.`, `A forced unmount can
interrupt apps and lose unsaved data.`, `This folder is readable by other
users.`

**Notifications**
`Vault unlocked`, `Your files are ready at %1.`, `Vault locked`, `Your files
are encrypted again.`, `Vault locked after inactivity.`, `Vault could not be
locked`, `Close the apps using %1 and try again.`

**Validation**
`Choose a folder.`, `Use an absolute path.`, `Folder not found.`, `Not a
folder.`, `Folder is not writable.`, `Folder is not empty.`, `Passwords do not
match.`, `Password cannot be empty.`, `Password is too long.`,
`Password cannot contain a newline.`

**Help**
`Keyboard shortcuts`, `Primary action`, `Quit`, `Close`, `Focus next`,
`Focus previous`.

---

## Appendix B — Command reference

```text
# Dependency check
command -v gocryptfs
command -v fusermount3
test -r /dev/fuse

# Mount state
cat /proc/self/mountinfo        # parse fstype fuse.gocryptfs and mount point
stat <mountpoint>               # ENOTCONN => stale

# Holders
lsof -w -Fpcn +f -- <mountpoint>

# Mount/info/init
gocryptfs -fg -nosyslog -extpass <self> -extpass askpass -extpass <sock> -- <cipher> <mount>
gocryptfs -info -- <cipher>
gocryptfs -init -extpass <self> -extpass askpass -extpass <sock> -- <cipher>
gocryptfs -version

# Unmount
fusermount3 -u <mount>
fusermount3 -uz <mount>

# Install (manual / terminal action)
omarchy pkg add gocryptfs
```

---

## Appendix C — Manual QA script

```text
[ ] Fresh start, no config, gocryptfs missing -> setup banner, no crash
[ ] Install gocryptfs from the banner -> detection refreshes
[ ] Create vault in /tmp/test-cipher + /tmp/test-mount -> locked
[ ] Unlock with wrong password -> inline error, field cleared
[ ] Unlock with right password -> unlocked; notification has Open
[ ] Create a file in the mount; lock; cipher dir has no plaintext name
[ ] Unlock again; file is intact
[ ] Open in Files -> Nautilus opens the mount
[ ] Busy lock: hold a shell cwd in the mount -> holder list shown
[ ] Retry after closing the shell -> locks
[ ] Force lock without the checkbox -> blocked
[ ] Force lock with confirmation -> locks
[ ] Kill gocryptfs -> stale mount banner -> Repair -> locked
[ ] External unmount -> app shows locked
[ ] External mount -> app shows unlocked (external)
[ ] Quit while unlocked -> Lock and quit -> app exits locked
[ ] Cancel quit -> app stays
[ ] Theme switch -> colors update live
[ ] hyprctl keyword decoration:rounding 12 -> corners update
[ ] omarchy language da -> strings/layout update
[ ] omarchy language ar -> RTL mirroring; paths still LTR
[ ] kill -9 app while unlocked -> gocryptfs stops, mount gone
[ ] Legacy config import -> paths and notice
[ ] Forget vault -> config cleared, cipher data untouched
```
