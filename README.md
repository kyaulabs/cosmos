<h1>
  <picture>
    <source media="(prefers-color-scheme: light)" srcset=".github/media/COSMOS-light.svg">
    <img src="prototypes/native/art/COSMOS.svg" width="320" alt="COSMOS">
  </picture>
</h1>

[![policy](https://github.com/kyaulabs/cosmos/actions/workflows/repository-policy.yml/badge.svg?branch=develop)](https://github.com/kyaulabs/cosmos/actions/workflows/repository-policy.yml)
[![license](https://img.shields.io/github/license/kyaulabs/cosmos?label=license)](LICENSE)
[![windows](https://github.com/kyaulabs/cosmos/actions/workflows/windows-prototype.yml/badge.svg?branch=develop)](https://github.com/kyaulabs/cosmos/actions/workflows/windows-prototype.yml)
[![linux](https://github.com/kyaulabs/cosmos/actions/workflows/linux-prototype.yml/badge.svg?branch=develop)](https://github.com/kyaulabs/cosmos/actions/workflows/linux-prototype.yml)\
[![discord](https://img.shields.io/discord/88713030895943680?logo=discord&label=discord)](https://discord.gg/DSvUNYm)

COSMOS monitors Arch Linux servers from the Windows or KDE Plasma system tray. It uses your SSH agent to check reachability, services, package updates and [security](prototypes/native/README.md#security).

[**Download v0.0.14 prerelease**](https://github.com/kyaulabs/cosmos/releases/tag/v0.0.14) · Windows x64 ZIP · Arch Linux · Ubuntu 26.04 · Fedora 43 / 44 · Source

![COSMOS overview with eight demo servers](prototypes/native/preview/overview.png)

## Connect a server

1. Open **Settings** in Demo. Choose your MSYS2 folder on Windows or SSH executable on Linux.
2. Turn off **Demo mode** under **Monitoring**. Select **Add server**. Enter a trusted SSH alias, hostname or IP.
3. Select **Test SSH & save**. Open **Security** and choose a server to see its report.

Use the [profile button](prototypes/native/preview/profiles.png) to switch server sets. Only the selected profile runs unless you enable **Background** for another one.

COSMOS checks services and routine security every 5 minutes, extended security hourly and packages every 6 hours. Change these defaults in [Settings](prototypes/native/preview/settings.png). Encrypted results and schedules survive restarts.

| Fleet security · Plasma | Server report · Windows |
| --- | --- |
| ![Security checks across the fleet](prototypes/native/preview/wayland/security.png) | ![Post-quantum exchanges, host checks and 24 hours of SSH activity](prototypes/native/preview/security-report.png) |
| **Package updates · Windows** | **SSH activity · Plasma** |
| ![Repository and AUR updates](prototypes/native/preview/updates.png) | ![Recent SSH authentication failures](prototypes/native/preview/wayland/ssh-activity.png) |

[User guide](prototypes/native/README.md) · [Build for Windows](prototypes/native/README.md#build-and-test) · [Linux setup](docs/wayland.md) · [Contributing](CONTRIBUTING.md) · [Report a vulnerability](SECURITY.md) · [AGPLv3](LICENSE)
