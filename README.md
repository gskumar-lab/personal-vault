# Personal Vault (`personal-vault`)

A native Qt Quick desktop app for managing a single encrypted
[gocryptfs](https://nuetzlich.net/gocryptfs/) vault on Linux/Omarchy. It replaces
`legacy/gocryptfs-tui.sh` with a desktop UI that creates, opens, unlocks,
locks, repairs, and inspects a vault without exposing your password to process
arguments, configuration files, logs, or notifications.

![Personal Vault locked view](docs/screenshot.png)

## Features

- **Create or open a vault:** Initialize a new cipher/mount pair with `0700`
  permissions, or connect an existing `gocryptfs.conf` folder (detected
  automatically on first launch).
- **Unlock & open:** Unlock over a private Unix askpass socket and optionally
  receive a D-Bus notification with **Open** and **Dismiss** actions.
- **Safe lock & busy handling:** Verifies the mount belongs to your configured
  cipher directory before unmounting. If files are open, lists holder
  processes via `lsof` and requires explicit confirmation before a force/lazy
  unmount.
- **Auto-lock:** Optional inactivity timeout (`Never`, `5`, `15`, `30`, or `60`
  minutes via `gocryptfs -idle`) and automatic locking on screen lock or system
  sleep (`logind`).
- **Repair stale mounts:** Clears broken FUSE mounts (*"Transport endpoint is
  not connected"*) without touching encrypted data, and refuses to unmount paths
  that are not `gocryptfs` mounts.
- **Migration backup & restore:** Dedicated **Migration** dialog (`M`) with
  dependency checks (`tar`, `xdg-desktop-portal`) to archive the encrypted
  cipher folder (`0600` `.tar.gz`) and restore backups onto a new system with
  your current user ownership and permissions.
- **Flexible exit:** Quitting (`Q` or window close) while unlocked prompts to
  **Lock and quit** or **Keep open and quit**, or can be set to **Keep vault
  open when closing** in Settings so the vault stays mounted in the background.
  `SIGINT`, `SIGTERM`, and `SIGHUP` still lock the vault before exiting.
- **Omarchy integration:** Follows Omarchy theme colors and Hyprland corner
  rounding live, supports live text scaling (`Ctrl+=` / `Ctrl+-`), and ships
  translation infrastructure (`src/i18n/`).

## Install

Clone the repository and run the installer script on any supported distribution
(Arch/Omarchy, Ubuntu/Debian/Linux Mint, Fedora, openSUSE, or generic Linux):

```sh
git clone https://github.com/gskumar-lab/personal-vault.git
cd personal-vault
./bin/install
```

`bin/install` detects your distribution from `/etc/os-release` (or accepts an
explicit target: `arch`, `debian`, `ubuntu`, `linuxmint`, `fedora`, `opensuse`,
`generic`), installs dependencies, and builds/installs the app.

### Arch Linux / Omarchy

```sh
./bin/install arch
```

Builds the release binary and runs `makepkg -fsi` from `pkgbuild/` (see
[`pkgbuild/PKGBUILD`](pkgbuild/PKGBUILD)).

### Ubuntu / Debian / Linux Mint

```sh
./bin/install debian   # or: ./bin/install linuxmint
```

Or install manually and build a `.deb` package:

```sh
sudo apt install build-essential debhelper qt6-base-dev qt6-declarative-dev \
  libqt6svg6-dev gocryptfs fuse3 lsof xdg-desktop-portal hicolor-icon-theme \
  qt6-wayland qml6-module-qtquick qml6-module-qtquick-controls \
  qml6-module-qtquick-layouts qml6-module-qtquick-templates \
  qml6-module-qtquick-window

# Build and install .deb package:
dpkg-buildpackage -us -uc -b
sudo apt install ../personal-vault_*.deb
```

### Fedora

```sh
./bin/install fedora
```

Or install manually:

```sh
sudo dnf install gcc-c++ make qt6-qtbase-devel qt6-qtdeclarative-devel \
  qt6-qtsvg-devel qt6-qtwayland gocryptfs fuse3 lsof xdg-desktop-portal \
  hicolor-icon-theme

./bin/build PREFIX=/usr/local
sudo make -C build install
```

An RPM spec is also provided at [`packaging/rpm/personal-vault.spec`](packaging/rpm/personal-vault.spec).

### openSUSE

```sh
./bin/install opensuse
```

Or install manually:

```sh
sudo zypper install gcc-c++ make qt6-base-devel qt6-declarative-devel \
  qt6-svg-devel qt6-wayland gocryptfs fuse3 lsof xdg-desktop-portal \
  hicolor-icon-theme

./bin/build PREFIX=/usr/local
sudo make -C build install
```

### Generic Linux (build without packaging)

Requires `gocryptfs`, `fuse3`, `lsof`, `xdg-desktop-portal`,
`hicolor-icon-theme`, Qt 6 (`Base`, `Quick`, `QuickControls2`, `Svg`, `DBus`,
`Wayland`), `gcc`/`g++`, and `make`:

```sh
./bin/build
./build/personal-vault          # run directly
# or install to /usr/local:
./bin/build PREFIX=/usr/local
sudo make -C build install
```

Installing system-wide provides:

- `/usr/bin/personal-vault` (or `/usr/local/bin/personal-vault`)
- `personal-vault.desktop` in `share/applications/`
- `personal-vault.svg` in `share/icons/hicolor/scalable/apps/`

The app appears in the launcher as **Personal Vault** and uses
`personal-vault` as its binary name and Wayland app ID / `StartupWMClass`.

If `gocryptfs` is missing at runtime, the app displays a setup banner with an
install command (`omarchy pkg add gocryptfs` on Omarchy) and an **Open terminal
to install** action (via `xdg-terminal-exec`). It never uses `pkexec`.

## Usage & configuration

- **Create vault** chooses a cipher folder and a mount folder, creating both
  with `0700` permissions before initializing `gocryptfs`.
- **Open existing vault** / **Change locations** validates that the cipher and
  mount folders are separate, non-nested, writable, and not system directories.
- **Forget** asks for confirmation, locks the vault first if mounted, and removes
  only this app’s configuration; encrypted vault files and any legacy config are
  left untouched. If a configured vault folder disappears, a **Vault not found**
  view offers **Forget**.

Configuration is stored at:

```text
${XDG_CONFIG_HOME:-$HOME/.config}/personal-vault/config.json
```

A legacy config at `~/.config/gsk/gocryptfs-tui/gocryptfs-tui.conf` is imported
once on first launch and never modified. A corrupt config file is preserved until
your next explicit save.

## CLI

Read-only diagnostic commands work without a graphical display:

```sh
personal-vault status [--json]
personal-vault doctor [--json]
personal-vault --version
```

- `status` prints the configured vault state, mount source, `gocryptfs`
  availability/version, and `/dev/fuse` availability (exits `1` if the config is
  unreadable or corrupt).
- `doctor` checks `gocryptfs`, `fusermount3`, `/dev/fuse`, config readability,
  vault paths, `org.freedesktop.portal.Desktop`, `org.freedesktop.Notifications`,
  `tar`, and Hyprland presence (exits `1` if any required check fails). Neither
  command accepts or prints passwords.

## Keyboard shortcuts

Single-key shortcuts are disabled while typing in a text field or when a modal
dialog is open.

| Action | Shortcut |
|---|---|
| Primary action | `Space` |
| Submit password | `Enter` |
| Lock vault | `L` |
| Open in Files | `O` |
| Create vault | `C` |
| Change locations / Open existing | `E` |
| Migration | `M` |
| Settings | `S` |
| Larger text | `Ctrl+=` / `Ctrl++` |
| Smaller text | `Ctrl+-` |
| Keyboard shortcuts | `?` / `F1` |
| Close dialog / form / error | `Esc` |
| Quit | `Q` |

## Security model

- Passwords are read in QML and sent over a private `0600` Unix socket to a
  short-lived `personal-vault askpass <socket>` helper that feeds `gocryptfs`'s
  `-extpass` channel.
- Passwords never appear in `argv`, environment variables, config files, logs,
  notifications, or core dumps (`RLIMIT_CORE` is set to `0` at startup).
- `-extpass` is passed as three separate arguments (`-extpass`, `askpass`,
  `<socket>`); no shell command strings are constructed and no master key is
  displayed or stored.
- The app refuses to mount over a non-empty folder and refuses to unmount a
  filesystem that does not match the configured `gocryptfs` cipher mount.
- User directories are never deleted; only an empty mount directory created by
  the current operation may be cleaned up on failure.
- No `QFileDialog`, no `pkexec`, and no force/lazy unmount without explicit
  confirmation.

## Troubleshooting

- **“gocryptfs is not installed.”** Install it with the setup banner or
  `omarchy pkg add gocryptfs`, then press **Refresh**.
- **“FUSE is not available.”** Check `/dev/fuse` and `fusermount3`; the app will
  not guess whether a vault is mounted.
- **“The mount folder is not empty.”** `gocryptfs` cannot mount over existing
  files. Move them elsewhere or choose a different mount folder; unencrypted
  files are never deleted by the app.
- **“The mount is stale.”** Use **Repair** to clear only the broken FUSE mount.
- **“The vault is in use.”** Close the programs listed as holding files in the
  mount and retry, or confirm a force lock.
- **Wrong password:** Leaves the vault locked with a retry prompt without
  storing the failed password.
- **Language or theme changed?** Both are watched live with no restart
  required. v1 ships the translation infrastructure and the English catalog.

## Development

```sh
./bin/build       # qmake6 + make
./bin/test        # unit + fake-backed backend tests + real gocryptfs lifecycle

# Offscreen QML screenshot harness:
mkdir -p build/ui_preview && cd build/ui_preview
qmake6 ../../tests/ui_preview.pro && make
QT_QPA_PLATFORM=offscreen ./ui_preview
```

`realGocryptfsLifecycle` in `./bin/test` creates a temporary vault, unlocks it,
writes and verifies a file, locks it, and tests a wrong password; it skips only
when `gocryptfs` or `/dev/fuse` is unavailable.

### Repository layout

- `src/` — C++ backend (`Backend`, `ConfigStore`, `GocryptfsRunner`,
  `MountTable`, `AskpassServer`, `Cli`, `Theme`, `Translator`) and Qt Quick UI
  (`Main.qml`, `components/`)
- `tests/` — Qt Test suite (`personal_vault_tests.cpp`), fakes (`tests/fakes/`),
  and offscreen preview harness (`ui_preview.cpp`)
- `pkgbuild/` — Arch `PKGBUILD`, desktop entry, and icon
- `bin/` — `build`, `test`, and `install` helper scripts
- `legacy/` — original `gocryptfs-tui.sh` Bash script

## License

MIT. See [LICENSE](LICENSE) for the Omacut/Monologue attribution notice.
