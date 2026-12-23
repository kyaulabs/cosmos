# Changelog

## 0.0.2

COSMOS remembers your settings, servers and groups when you exit. Windows protects the local profile under `%LOCALAPPDATA%\COSMOS` for the signed-in user.

- Reopen the last workspace with group icons, service lists, paused servers, layout and alert preferences intact.
- Resume fresh checks for unpaused servers when starting in Live SSH. Switch to Demo before exiting to keep checks stopped on the next launch.
- Generate public previews from built-in samples. Monitoring results, credentials and unsaved edits stay out of the profile.

Exit the previous build from the tray, verify the download hash and run the new `COSMOS.exe` on x64 Windows. Version 0.0.1 had no saved inventory to migrate. Live SSH still requires MSYS2. This prototype has no Authenticode signature.

## 0.0.1

First Windows x64 prototype. This build keeps inventory and settings in memory until you exit.

- Monitor SSH availability, systemd services, Linux kernel versions and Arch repository updates.
- Group servers, inspect check history and compare two desktop layouts.
- Use the existing MSYS2 login environment with fish or bash.
- Keep monitoring in the tray with offline and attention badges, notifications and a mute control.

Download `COSMOS.exe` and run it on x64 Windows. Demo mode requires no setup. Live SSH requires a configured MSYS2 installation. The build has no Authenticode signature. Verify its SHA-256 against the release notes.
