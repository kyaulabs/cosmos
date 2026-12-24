# COSMOS

[![Windows build](https://github.com/kyaulabs/cosmos/actions/workflows/windows-prototype.yml/badge.svg?branch=develop)](https://github.com/kyaulabs/cosmos/actions/workflows/windows-prototype.yml)
[![Repository policy](https://github.com/kyaulabs/cosmos/actions/workflows/repository-policy.yml/badge.svg?branch=develop)](https://github.com/kyaulabs/cosmos/actions/workflows/repository-policy.yml)
[![License](https://img.shields.io/github/license/kyaulabs/cosmos)](LICENSE)
[![Discord](https://img.shields.io/discord/88713030895943680?logo=discord&label=Discord)](https://discord.gg/DSvUNYm)
[![Arch Linux build](https://github.com/kyaulabs/cosmos/actions/workflows/linux-prototype.yml/badge.svg?branch=develop)](https://github.com/kyaulabs/cosmos/actions/workflows/linux-prototype.yml)

COSMOS monitors Arch Linux servers from the Windows or KDE Plasma system tray. It uses your existing SSH configuration and agent to check reachability, systemd services, the running kernel and pending repository and AUR updates.

**v0.0.9 is a prerelease.** The first launch opens Demo. COSMOS saves settings, servers and groups in a [local profile](prototypes/native/README.md#local-profile) on each desktop. It reopens the last workspace. If you leave Live SSH selected, monitoring resumes for unpaused servers.

Windows protects the profile with Data Protection. On Linux, [systemd credentials](docs/wayland.md#local-profile) encrypt it for your account. The first launch upgrades Linux profiles from v0.0.3 and v0.0.4 in place. Those versions cannot read the upgraded file.

Open [Security](prototypes/native/README.md#security) to compare servers, then select a row to see its protection checks and recent SSH activity. The encrypted local cache keeps results and refresh times between sessions.

![COSMOS monitoring eight example servers](prototypes/native/preview/overview.png)

## Quick start

Choose an x86-64 download from the [GitHub prereleases](https://github.com/kyaulabs/cosmos/releases). Verify it with its matching SHA-256 file before opening it.

| Desktop | Download | Start COSMOS |
| --- | --- | --- |
| Windows | Portable ZIP | Extract and run `COSMOS.exe`. Live SSH uses MSYS2. |
| Arch Linux | `.pkg.tar.zst` | Install with pacman. |
| Ubuntu 26.04 | `.deb` | Install with apt. |
| Fedora 43 or 44 | Matching `.fc43` or `.fc44` RPM | Install with dnf. |

The [Linux packages](docs/wayland.md) add a launcher and icon for Plasma on Wayland. The [source archive](https://github.com/kyaulabs/cosmos/releases) contains both native builds and the packaging recipes.

To build it yourself on x64 Windows, install Visual Studio 2022 Build Tools with the MSVC x64 toolchain and Windows SDK. In PowerShell, run the following commands.

```powershell
git clone --branch develop https://github.com/kyaulabs/cosmos.git
Set-Location cosmos\prototypes\native
.\build.cmd
.\dist\COSMOS.exe
```

The build produces one application file, `dist\COSMOS.exe`. The native C++20 UI uses Win32, Direct2D and DirectWrite. The executable embeds the artwork and links the C++ libraries statically.

## Monitor a server

1. In **Settings**, select the MSYS2 root on Windows or check the system tools on Linux. Choose fish (default) or bash and click **Save settings**.
2. Confirm the host key is already trusted and SSH works with your existing agent. COSMOS never asks for your private key or PIN.
3. Choose **Demo data → Use live SSH**. Select **Add server**, enter a name and SSH alias or address, then choose groups and services.
4. Select **Test SSH & save**. A successful Linux response starts monitoring. Repository checks use `checkupdates` from `pacman-contrib` on the server. COSMOS detects paru or yay and marks AUR packages in [Updates](prototypes/native/preview/updates.png).
5. Open a server’s [SSH activity](prototypes/native/preview/ssh-activity.png) to see recent authentication failures. Choose **Settings → Import / Export** to [move servers between desktops](prototypes/native/README.md#transfer-servers).

If you use WireGuard, enter the server’s tunnel IP in [Edit server](prototypes/native/preview/wireguard-edit.png). COSMOS tries the regular address first. The [WireGuard group](prototypes/native/preview/wireguard.png) shows both addresses in one row. Start the tunnel yourself. COSMOS leaves your network settings unchanged.

In [Services](prototypes/native/preview/services.png) and [Updates](prototypes/native/preview/updates.png), click any column heading to sort. Click again to reverse the order. Choose a 5, 10, 15 or 30 minute SSH check interval in [Settings](prototypes/native/preview/settings.png).

Hover over the [tray icon](prototypes/native/preview/tray.png) to see the [status card](prototypes/native/preview/tray-card.png) with online, issue and update counts. A red dot means an endpoint is unreachable. Yellow indicates a service, access or check problem. You can include pending updates in yellow alerts. Right-click the icon to refresh, mute notifications or exit.

[Try the prototype](prototypes/native/README.md) · [Compare the compact view](prototypes/native/preview/minimal.png) · [Read the plan](docs/plan.md) · [Review the architecture decision](adr/0001-native-windows-prototype.md)

## Tests

From `prototypes/native`, run `.\build.cmd test` on Windows or `make test` on [Arch](docs/wayland.md#build-and-test). The tests use synthetic fixtures. They need no SSH access and send no notifications. The [prototype guide](prototypes/native/README.md#build-and-test) covers preview generation and opt-in integration tests.

## Contributing

Read [CONTRIBUTING.md](CONTRIBUTING.md) and [developer setup](docs/setup.md) before committing. Start from `origin/develop`. Keep personal inventory, keys and logs out of the repository. Report vulnerabilities privately using the [security policy](SECURITY.md).

[KYAU Labs](https://kyaulabs.com/) · [Code of conduct](CODE_OF_CONDUCT.md) · [Releases](docs/releasing.md) · [AGPLv3](LICENSE)
