<h1 align="center">
  <picture>
    <source media="(prefers-color-scheme: light)" srcset="https://raw.githubusercontent.com/kyaulabs/cosmos/{{LIGHT_REF}}/.github/media/COSMOS-light.svg">
    <img src="https://raw.githubusercontent.com/kyaulabs/cosmos/v{{VERSION}}/prototypes/native/art/COSMOS.svg" width="473" alt="COSMOS">
  </picture>
</h1>

## ✨ Highlights

{{HIGHLIGHTS}}

## 🚀 Features

{{FEATURES}}

## 📦 Downloads

**{{CHANNEL}}** · Choose the package for the computer running COSMOS. All desktop builds are x86-64.

{{DOWNLOADS}}

### Verify your download

Download the matching checksum or the [complete checksum list]({{BASE}}/{{SUMS}}). On Linux, run `sha256sum -c <filename>.sha256` with the matching filename. On Windows, compare the result below with the ZIP checksum.

```powershell
Get-FileHash -Algorithm SHA256 .\{{WINDOWS}}
```

## 🛠️ Installation and upgrade

{{UPGRADE}}

**Windows** — Extract the ZIP and run `COSMOS.exe`. There is no installer.

**Linux** — Run the command for your distribution from the download directory. Open COSMOS on KDE Plasma or GNOME Wayland. On GNOME without a tray extension, minimize to keep monitoring. Closing the window quits COSMOS.

| Distribution | Install or upgrade |
| --- | --- |
| Arch Linux | `sudo pacman -U ./{{ARCH}}` |
| Ubuntu 26.04 | `sudo apt install ./{{UBUNTU}}` |
| Fedora 43 | `sudo dnf install ./{{FC43}}` |
| Fedora 44 | `sudo dnf install ./{{FC44}}` |

## 📚 Documentation

- [Setup, controls and tray badges](https://github.com/kyaulabs/cosmos/blob/v{{VERSION}}/prototypes/native/README.md)
- [Monitoring behavior and project plan](https://github.com/kyaulabs/cosmos/blob/v{{VERSION}}/docs/plan.md)

## ⚠️ Compatibility and known limitations

Live SSH uses MSYS2 on Windows and system OpenSSH on Linux. Select **fish** (default) or **bash** in Settings. Arch repository checks require `checkupdates` from `pacman-contrib` on the monitored server. Debian checks use the server’s existing APT indexes. A YubiKey that requires a touch for each login may interrupt unattended checks.

## 🔒 Security and privacy

COSMOS leaves private keys and PINs with your SSH setup. The signed Git tag identifies the source revision. The packages and Windows executable are unsigned.

## ✅ Validation

The [release workflow]({{CHECKS}}) checks the signed tag, tests both desktop builds, installs and removes each Linux package in a fresh container and verifies every draft download before publication.

## 📜 Changelog

### [💾](https://github.com/kyaulabs/cosmos/releases/tag/v{{VERSION}}) [{{VERSION}}]({{CHANGES_URL}})

{{COMMITS}}
