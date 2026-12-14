# Personal Vault (`personal-vault`)

A simple, private desktop app to keep your personal files encrypted in a locked
folder on Linux. Built with Qt Quick and
[gocryptfs](https://nuetzlich.net/gocryptfs/).

![Personal Vault locked view](docs/screenshot.png)

## How it works (in plain English)

Personal Vault uses two folders:

1. **Cipher folder** (for example `~/.vault_cipher`): stores your **encrypted**
   files. Everything here is scrambled and unreadable without your password.
   **Never edit files directly inside this folder.**
2. **Mount folder** (for example `~/Vault`): appears only when you **unlock**
   the vault. You can open, edit, and save files here normally—everything is
   encrypted automatically in the background. When you **lock** the vault, the
   Mount folder becomes empty again.

> **Important:** Do not forget your password and keep a backup of your cipher
> folder (using the **Migration** button). If you lose your password or
> `gocryptfs.conf`, your files cannot be recovered.

---

## Install (Quick Start)

Open a terminal, clone this repository, and run `./bin/install`. It
automatically detects your Linux distribution, installs the required packages,
and installs **Personal Vault** into your app launcher:

```sh
git clone https://github.com/gskumar-lab/personal-vault.git
cd personal-vault
./bin/install
```

You can also pass your distribution explicitly if needed:

- **Arch Linux / Omarchy:** `./bin/install arch`
- **Ubuntu / Debian / Linux Mint:** `./bin/install debian` (or `./bin/install linuxmint`)
- **Fedora:** `./bin/install fedora`
- **openSUSE:** `./bin/install opensuse`
- **Other Linux distros:** `./bin/install generic` (make sure `gocryptfs`,
  `fuse3`, `lsof`, `tar`, `xdg-desktop-portal`, `hicolor-icon-theme`, `gcc`,
  `make`, and Qt 6 dev packages are installed first)

### Build without installing

```sh
./bin/build
./build/personal-vault
```

---

## Using Personal Vault

### 1. Create or open a vault
- **First time?** Click **Create a vault**, choose where to store the encrypted
  files (**Cipher folder**) and where to view them when unlocked (**Mount
  folder**), pick a strong password, and click **Create**.
- **Already have a vault folder?** Click **Open an existing vault** and select
  your existing cipher folder.

### 2. Unlock & use your files
- Enter your password and press **Enter** (or click **Unlock vault**).
- Click **Open in Files** (or press `O`) to open your unlocked folder in your
  file manager.
- If desktop notifications are enabled, you'll get a notification with **Open**
  and **Dismiss** buttons.

### 3. Lock or keep open when closing
- Click **Lock vault** (or press `L`) when you're done.
- When you close the app (`Q` or the window close button) while the vault is
  unlocked, you can choose **Lock and quit** or **Keep open and quit** (to
  leave your files unlocked in the background).
- You can also turn on **Keep vault open when closing** in **Settings** (`S`) so
  it never prompts on close.

### 4. Back up & move to a new computer (**Migration**)
- Click **Migration** in the top bar (or press `M`).
- **Back up cipher:** Lock the vault first, then click **Back up cipher** to
  save a single `.tar.gz` backup of your encrypted cipher folder. Copy that file
  to a USB drive or cloud storage.
- **Restore backup (on a new PC):** Click **Restore backup** (in **Migration**
  or **Restore from backup** on the welcome screen), pick your `.tar.gz` file
  and a destination folder, and Personal Vault will extract it with your new
  user's permissions and open it for you.

---

## Keyboard shortcuts

Single-key shortcuts work whenever you aren't typing in a text box or a dialog
isn't open.

| Action | Shortcut |
|---|---|
| Unlock / Open in Files | `Space` |
| Submit password | `Enter` |
| Lock vault | `L` |
| Open in Files | `O` |
| Create vault | `C` |
| Change locations / Open existing | `E` |
| Migration (Backup & Restore) | `M` |
| Settings | `S` |
| Larger text | `Ctrl+=` / `Ctrl++` |
| Smaller text | `Ctrl+-` |
| Keyboard shortcuts | `?` / `F1` |
| Close dialog / form / error | `Esc` |
| Quit | `Q` |

---

## Troubleshooting

- **“gocryptfs is not installed.”** Install `gocryptfs` (on Omarchy, click
  **Open terminal to install** in the banner) and click **Refresh**.
- **“FUSE is not available.”** Make sure `fuse3` is installed and `/dev/fuse` is
  accessible.
- **“The mount folder is not empty.”** The Mount folder must be empty before
  unlocking. Move any files out of it or pick a new Mount folder.
- **“The mount is stale.”** Click **Repair** to safely clean up a broken FUSE
  mount without touching your encrypted files.
- **“The vault is in use.”** Close any apps or terminals that still have files
  open inside the Mount folder and click **Retry** (or **Force lock** if needed).

---

## CLI & Diagnostics

Read-only status commands work in a terminal without a GUI:

```sh
personal-vault status [--json]
personal-vault doctor [--json]
personal-vault --version
```

- `status` shows whether the vault is locked or unlocked and checks `gocryptfs`
  and `/dev/fuse`.
- `doctor` checks all dependencies (`gocryptfs`, `fusermount3`, `/dev/fuse`,
  `tar`, desktop portal, notifications, and Hyprland).

---

## Security & Development

- Passwords are never stored on disk or passed in command-line arguments; they
  are sent only over a private `0600` Unix socket via `personal-vault askpass`.
- Configuration is saved at `${XDG_CONFIG_HOME:-$HOME/.config}/personal-vault/config.json`.
- Run the test suite: `./bin/test`

### Repository layout

- `src/` — C++ backend and Qt Quick UI (`Main.qml`, `components/`)
- `tests/` — Qt Test suite (`personal_vault_tests.cpp`) and UI preview (`ui_preview.cpp`)
- `pkgbuild/`, `debian/`, `packaging/` — Arch, Debian/Ubuntu, and RPM packaging
- `bin/` — `build`, `test`, and `install` scripts

## License

MIT. See [LICENSE](LICENSE).
