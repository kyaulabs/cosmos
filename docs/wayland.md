# COSMOS on Arch Linux

Download [`cosmos` for x86-64](https://github.com/kyaulabs/cosmos/releases) in a KDE Plasma Wayland session. Run `sha256sum cosmos` in the download folder and compare it with the Linux hash in the release notes. Then run the following commands as your desktop user.

```fish
chmod +x cosmos
./cosmos
```

COSMOS opens in Demo on first launch. It uses the system Wayland client and cursor libraries, libxkbcommon, Cairo, Pango, FreeType, libsystemd and the standard C and C++ libraries. A current Arch Plasma installation provides the desktop libraries. Install any missing dependencies and the tools for live checks with pacman.

```fish
sudo pacman -S --needed wayland libxkbcommon cairo pango freetype2 systemd-libs openssh fish
```

![COSMOS overview on Wayland with example servers](../prototypes/native/preview/wayland/overview.png)

Open **[Settings](../prototypes/native/preview/wayland/settings.png)**, choose fish or bash and select **Check tools**. Save your settings and switch to **Live SSH**. The [server walkthrough](../prototypes/native/README.md#monitor-a-real-machine) applies with `/usr/bin/ssh` and your normal agent. Verify unfamiliar host keys independently. A hardware key may require a touch for each check.

Plasma registers the COSMOS icon through its StatusNotifierWatcher. A red dot means a server is unreachable. Yellow means a check needs attention. Click the icon to reopen the window or right-click for controls, including Exit. Plasma controls banner delivery. A virtual compositor test covers window presentation. Check tray visibility, notifications and fractional scaling on your own desktop.

COSMOS stores both inventories and preferences in `$XDG_CONFIG_HOME/cosmos/profile.cosmos` or `~/.config/cosmos/profile.cosmos`. The directory uses mode `0700` and the file uses `0600`. The profile is unencrypted. Keep it private and use disk encryption if you need protection at rest. Each desktop has its own file format. COSMOS keeps keys, PINs, check responses and history out of the profile.

## Build and test

From the repository root on an up-to-date Arch system, install the build dependencies, then build as a regular user.

```fish
sudo pacman -S --needed base-devel wayland-protocols systemd dbus
cd prototypes/native
make -j2
make test
make preview
./dist/cosmos --smoke
```

Distribute only `dist/cosmos`. The tests use synthetic data and a private D-Bus session. The preview command writes sample PNGs under `build/wayland/preview` without opening a display. Run `--smoke` in Wayland to open a temporary window and wait for the first compositor callback. Both modes skip the user profile and live SSH.

The [Wayland code](../prototypes/native/src/wayland/) handles xdg-shell, shared memory buffers, display scaling, keyboard and pointer input, the tray, local files and child processes. The two builds share the C++ views, icons, state, validation, profile serialization, SSH arguments, service and package parsing, scheduling and alert rules. The Linux application links directly to native libraries and needs no Qt or GTK application framework. Text fields support keyboard editing and paste. Full input method support remains open.
