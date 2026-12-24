# Changelog

## 0.0.3

COSMOS now runs on Arch Linux with KDE Plasma on Wayland. Both desktops share the same dashboard, monitoring logic and embedded typefaces.

- Open a native Wayland window and use the Plasma tray to check status, mute alerts or reopen the dashboard.
- Pick fish or bash and use your existing OpenSSH setup. Linux saves settings, servers and groups in an owner-only local profile.
- Get Selawik for the interface and DM Mono for addresses and versions in each download. No font installation is needed.

On Windows, choose **Exit COSMOS** in the tray and replace the previous executable. Your 0.0.2 profile stays in place. On Linux, start in Demo and add your servers in Live SSH. The Linux profile uses file permissions without encryption. Keep each profile on its original platform.

### 0.0.3 commits

- 🚀 **Desktop** — Share the monitor and embedded fonts across Windows and Plasma ([bde6b4c](https://github.com/kyaulabs/cosmos/commit/bde6b4c1acdb82ed16f5775b1acaef68e4ecd600))

## 0.0.2

COSMOS 0.0.2 remembers your settings, servers and groups between sessions. Windows encrypts the profile in `%LOCALAPPDATA%\COSMOS` for the signed-in user.

- Reopen the last workspace with group icons, service lists, paused servers, layout and alert preferences intact.
- Resume fresh checks for unpaused servers when starting in Live SSH. Switch to Demo before exiting to keep live checks stopped on the next launch.
- Generate public previews from built-in samples. Monitoring results, credentials and unsaved edits stay out of the profile.

Choose **Exit COSMOS** from the tray before replacing the previous executable. Version 0.0.1 kept settings and inventory in memory, so you will need to enter them once in 0.0.2.

### 0.0.2 commits

- 🚀 **Profile** — Remember settings and inventories between sessions ([e767b7e](https://github.com/kyaulabs/cosmos/commit/e767b7eeebcfa0afe032ca2606987c98c6092d80))

## 0.0.1

COSMOS 0.0.1 is the first Windows x64 prototype. Monitor Arch Linux servers from the system tray and open the dashboard to see which hosts need attention.

- Monitor SSH availability, systemd services, Linux kernel versions and Arch repository updates.
- Group servers, inspect check history and compare two desktop layouts.
- Use the existing MSYS2 login environment with fish or bash.
- Keep monitoring in the tray with offline and attention badges, notifications and a mute control.

Start with the sample servers in **Demo data**. Choose **Live SSH** to add your own servers. This version keeps settings and inventory in memory until you choose **Exit COSMOS** from the tray.

### 0.0.1 commits

- 🚀 **Prototype** — Introduce the native COSMOS monitor and prerelease pipeline ([44ab5d7](https://github.com/kyaulabs/cosmos/commit/44ab5d79a884e605a9a11ccbcabd3fbe49c84c7b))
- 🐛 **CI** — Validate new merge tips and enumerate source commits with Git ([762b4d5](https://github.com/kyaulabs/cosmos/commit/762b4d5be069c546bfcce2ffbdc7f344aadb17cd))
