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

Monitor Arch Linux and Debian servers from Windows, KDE Plasma or GNOME. COSMOS uses your existing SSH setup and needs no server agent.

**One C++20 executable per desktop. No UI framework. No managed runtime.**

| Desktop | Graphics | Text | Size |
| --- | --- | --- | ---: |
| Windows x64 | Win32, Direct2D | DirectWrite | **~400 KiB** |
| Linux x86-64 | Wayland, Cairo | Pango, FreeType | **~290 KiB** |

Approximate packed sizes for Windows and Arch Linux include [Neo Sans Pro and Operator Mono](prototypes/native/art/fonts/font-notices.txt), icons and artwork. Linux uses system libraries.

[**Download**](https://github.com/kyaulabs/cosmos/releases) · Windows x64 ZIP · Arch Linux · Ubuntu 26.04 · Fedora 43 / 44 · Source

## Features

| Servers · Plasma | Services · Windows |
| :---: | :---: |
| ![Servers showing status, CPU, RAM and disk capacity](prototypes/native/preview/wayland/hardware.png) | ![Services showing monitored systemd units and their status](prototypes/native/preview/services.png) |
| **Updates · Windows** | **Security · Plasma** |
| ![Updates showing installed and available package versions](prototypes/native/preview/updates.png) | ![Security checks and SSH events by server](prototypes/native/preview/wayland/security.png) |

- Get **desktop alerts** for outages and failed services. Track Arch, AUR and Debian updates.
- Compare **hardware** across servers. Inspect disk usage, Docker containers and libvirt VMs.
- Open a **security report** to review SSH failures, AIDE file changes, kernel settings and hybrid key exchange for SSH, HTTPS and DNS over TLS.
- Use [sync profiles](prototypes/native/README.md#monitor-from-several-desktops) to view reports from several COSMOS servers alongside your local SSH checks.
- Switch **profiles**, set a WireGuard fallback IP and transfer encrypted server lists between desktops.

## Get started

Try the offline demo. In [Settings](prototypes/native/preview/settings.png), choose MSYS2 on Windows or OpenSSH on Linux. Turn off **Demo mode**, select **Add server** and test a trusted SSH alias. COSMOS encrypts profiles and results locally.

[User guide](prototypes/native/README.md) · [Build for Windows](prototypes/native/README.md#build-and-test) · [Linux setup](docs/wayland.md) · [Contributing](CONTRIBUTING.md) · [Report a vulnerability](SECURITY.md) · [AGPLv3](LICENSE)
