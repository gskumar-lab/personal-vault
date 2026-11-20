# gocryptfs-ui

A native Omarchy desktop app for managing one encrypted gocryptfs vault. It is
the Qt Quick replacement for `legacy/gocryptfs-tui.sh`: create, unlock, lock,
repair, and inspect a vault without exposing the password to the process list,
configuration, logs, or notifications.

![Settings screenshot](docs/screenshot.png)

## Install

Dependencies: `gocryptfs`, `fuse3`, Qt 6, `xdg-desktop-portal`, and `lsof`.

```sh
./bin/install
```

`bin/install` builds the binary, then runs `makepkg -fsi` from `pkgbuild/`.
The package installs:

- `/usr/bin/gocryptfs-ui`
- `/usr/share/applications/gocryptfs-ui.desktop`
- `/usr/share/icons/hicolor/scalable/apps/gocryptfs-ui.svg`

The app appears in the launcher as **Vault** and uses `gocryptfs-ui` as its
Wayland app id / `StartupWMClass`.

If `gocryptfs` is missing, the app shows a setup banner with a copyable
`omarchy pkg add gocryptfs` command and an “Open terminal to install” action.
It never uses `pkexec`.

## Usage

- **Create vault** chooses a cipher folder and a mount folder, then initializes
  gocryptfs with a private askpass channel. Both folders are created with
  `0700` permissions.
- **Unlock** asks for the password and mounts the vault. A D-Bus notification
  offers an **Open** action.
- **Lock** unmounts only a mount verified as belonging to the configured cipher
  directory. If the mount is busy, holder processes are shown and a force/lazy
  unmount requires explicit confirmation.
- **Repair** handles stale FUSE mounts (“Transport endpoint is not connected”)
  without touching encrypted data, and refuses to unmount a path that is not a
  gocryptfs mount.
- **Change locations** validates that the two paths are separate, writable,
  and not system directories.
- **Forget** asks for confirmation, locks the vault first if it is mounted, and
  then removes only this app’s configuration; the vault and the legacy config
  are untouched. A configured vault whose folder has disappeared shows a
  **Vault not found** view with a Forget action.
- **Quit** always locks first, including on `SIGINT`, `SIGTERM`, and `SIGHUP`.
  A failed lock raises a critical notification. A running decryptor is also
  stopped with `PDEATHSIG` if the app dies unexpectedly.

Configuration lives at `${XDG_CONFIG_HOME:-$HOME/.config}/gocryptfs-ui/config.json`.
The legacy config at `~/.config/gsk/gocryptfs-tui/gocryptfs-tui.conf` is
imported once and never modified. A corrupt config is preserved until your next
explicit save.

### CLI

Read-only commands work without a display:

```sh
gocryptfs-ui status [--json]
gocryptfs-ui doctor [--json]
gocryptfs-ui --version
```

`doctor` checks gocryptfs, fusermount3, FUSE, config, paths, the portal, and
notifications. It never accepts or prints a password.

### Keyboard shortcuts

Single-key shortcuts are disabled while typing and while a modal dialog is
open.

| Action | Shortcut |
|---|---|
| Primary action | `Space` |
| Submit | `Enter` |
| Lock vault | `L` |
| Open in Files | `O` |
| Create vault | `C` |
| Change locations | `E` |
| Settings | `S` |
| Larger text | `Ctrl+=` / `Ctrl++` |
| Smaller text | `Ctrl+-` |
| Keyboard shortcuts | `?` / `F1` |
| Close | `Esc` |
| Quit | `Q` |

## Security model

- The password is read in QML and sent to a private Unix socket created with
  mode `0600`. A short-lived `gocryptfs-ui askpass <socket>` helper writes it
  to gocryptfs’s extpass channel.
- Passwords never appear in argv, environment variables, config files, logs,
  notifications, or crash dumps. Core dumps are disabled for the app.
- `-extpass` is passed as three separate arguments; init is expected to read it
  once. No master key is displayed or stored.
- The app refuses to mount over a non-empty folder and refuses to unmount a
  filesystem that is not the configured gocryptfs mount.
- It never deletes user directories. Only an empty directory created by the
  current operation may be removed.
- No `QFileDialog`, no `pkexec`, no shell command strings, and no force/lazy
  unmount without explicit confirmation.

## Troubleshooting

- **“gocryptfs is not installed.”** Install it with the setup banner or
  `omarchy pkg add gocryptfs`, then press Refresh.
- **“FUSE is not available.”** Check `/dev/fuse` and `fusermount3`; the app will
  not guess whether a vault is mounted.
- **“The mount folder is not empty.”** gocryptfs cannot mount over existing
  files. Move them elsewhere, or choose a different mount folder. Unencrypted
  files are never deleted by the app.
- **“The mount is stale.”** Use Repair. This clears only the broken FUSE mount.
- **“The vault is in use.”** Close the programs holding files in the mount and
  retry. Force lock is available only after confirmation.
- **Wrong password** leaves the vault locked with a retry prompt; the app does
  not crash or store the failed password.
- **Language or theme changed?** Both are watched live; no restart is needed.
  v1 ships the translation infrastructure and the English catalog.

## Development

```sh
./bin/build       # qmake6 + make
./bin/test        # unit + fake-backed backend tests + real gocryptfs lifecycle

# Offscreen QML harness:
mkdir -p build/ui_preview && cd build/ui_preview
qmake6 ../../tests/ui_preview.pro && make
QT_QPA_PLATFORM=offscreen ./ui_preview
```

The real lifecycle test skips only when `gocryptfs` or `/dev/fuse` is absent.
It creates a temporary vault, unlocks it, writes a file, locks it, unlocks it
again, verifies the data, and tests a wrong password.

## License

MIT. See [LICENSE](LICENSE) for the Omacut/Monologue attribution notice.
