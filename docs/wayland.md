# COSMOS on Linux

Choose a [prerelease](https://github.com/kyaulabs/cosmos/releases) for your x86-64 desktop running KDE Plasma or GNOME on Wayland and download its matching `.sha256` file. Run **one** pair of commands in the download folder. Replace the version for later releases.

```fish
# Arch Linux
sha256sum -c cosmos-0.0.8-1-x86_64.pkg.tar.zst.sha256
sudo pacman -U ./cosmos-0.0.8-1-x86_64.pkg.tar.zst

# Ubuntu 26.04
sha256sum -c cosmos_0.0.8-1ubuntu26.04_amd64.deb.sha256
sudo apt install ./cosmos_0.0.8-1ubuntu26.04_amd64.deb

# Fedora 43
sha256sum -c cosmos-0.0.8-1.fc43.x86_64.rpm.sha256
sudo dnf install ./cosmos-0.0.8-1.fc43.x86_64.rpm

# Fedora 44
sha256sum -c cosmos-0.0.8-1.fc44.x86_64.rpm.sha256
sudo dnf install ./cosmos-0.0.8-1.fc44.x86_64.rpm
```

Install only after the checksum passes. If you registered a previous portable build, run `./cosmos --remove-desktop` from its folder before switching. Packages install the launcher, icon and executable together, so **Install icon** is hidden. Open COSMOS from the application launcher as your regular user. The same Linux executable monitors Arch Linux and Debian servers.

Drag any edge or corner to resize a restored window. COSMOS remembers its size. In **Settings → Tray & alerts**, enable **Monochrome tray icon** to follow Plasma’s foreground color. On other desktops COSMOS uses the system light or dark preference. The launcher and alert dots stay in color.

![COSMOS overview on Wayland with example servers](../prototypes/native/preview/wayland/overview.png)

For a standalone build only, to show the COSMOS icon on the executable in Dolphin, move the file to its permanent location and choose **[Settings](../prototypes/native/preview/wayland/settings.png) → Install icon**. This also adds COSMOS to the application menu. Refresh Dolphin if it already has the folder open.

The same action is available as `./cosmos --install-desktop`. It uses `update-mime-database` from `shared-mime-info` to register only binaries with the COSMOS ELF marker. The launcher, icon and file type live under `$XDG_DATA_HOME` or `~/.local/share`. Run it again after moving the executable to update the launcher. Use `./cosmos --remove-desktop` to remove the integration and keep your profile.

In **Settings**, set **SSH executable** to the absolute path of an OpenSSH-compatible client. The default is `/bin/ssh`. Choose fish or bash, select **Check tools**, then **Save settings**. Checking verifies the files are executable. Turn off **Demo mode** under **Monitoring**. COSMOS checks authentication when you [add a server](../prototypes/native/README.md#monitor-a-real-machine). Leave the user and port empty to use the SSH alias defaults. Verify unfamiliar host keys independently. A hardware key may require a touch for each check.

COSMOS respects the SSH agent chosen by your login shell and the `IdentityAgent` setting in OpenSSH. When the shell leaves `SSH_AUTH_SOCK` unset, COSMOS asks `gpgconf` for an existing GnuPG SSH socket. This lets a desktop launch use a YubiKey even when only an interactive terminal sets up the agent. COSMOS never starts an agent or saves the socket path.

**GNOME** can run COSMOS without extensions. Minimize to keep monitoring. Closing the window quits COSMOS. For a tray icon and menu, enable [AppIndicator support](https://extensions.gnome.org/extension/615/appindicator-support/). If the tray disappears, COSMOS restores a hidden window. Launching COSMOS again brings back the existing window.

**Plasma** registers the COSMOS icon through its StatusNotifierWatcher. Hover over it for the [status card](../prototypes/native/preview/wayland/tray-card.png). COSMOS renders the image in memory and embeds it in the tooltip for Plasma 6. Plasma controls the frame, padding and placement. Other desktop sessions receive a text summary.

A red dot means a server is unreachable. Yellow means a check needs attention. Click the tray icon to show or hide the window. Right-click for controls, including Exit. The [WireGuard group](../prototypes/native/preview/wayland/wireguard.png) shows servers with a second address. The tray menu supplies a COSMOS icon, a separator under **Open COSMOS** and a disabled state for **Check now** when no check can start. The desktop controls menu styling and banner delivery. CI tests Wayland presentation on Weston, KWin and Mutter. Check tray visibility, notifications and fractional scaling on your own desktop.

## Local profile

COSMOS stores your server profiles, Demo inventory and preferences in `$XDG_CONFIG_HOME/cosmos/profile.cosmos` or `~/.config/cosmos/profile.cosmos`. The directory uses mode `0700` and the file uses `0600`. SSH keys, PINs, check responses and history stay out of the file.

The Linux build uses libsystemd to reach the local [systemd credentials service](https://man.archlinux.org/man/systemd-creds.1.en). User-scoped encryption binds the file to the current account and installation. Keep it private. Processes running as you or with sufficient privileges can still access the data. A copy of the file alone may be unusable after a reinstall.

On first open, COSMOS validates profiles from v0.0.3 and v0.0.4, encrypts them and checks that the encrypted data decrypts correctly before replacing the old file. Those older builds cannot reopen the upgraded file. Existing backups and snapshots may still contain plaintext.

If you see **Profile locked**, check that the original account and system are in use and that `systemd-creds.socket` is available, then restart COSMOS. A failed open leaves the profile untouched and starts a temporary Demo session. If encryption fails during a save, COSMOS keeps the previous file and warns that changes are unsaved. It never writes a plaintext fallback.

## Build and test

From the repository root on an up-to-date Arch system, install the build dependencies, then build as a regular user.

```fish
sudo pacman -S --needed base-devel wayland wayland-protocols libxkbcommon pango cairo freetype2 systemd openssl dbus shared-mime-info desktop-file-utils openssh fish
cd prototypes/native
make -j2
make test
bash tests/desktop.sh
make preview
./dist/cosmos --smoke
```

For an optional live check, run `./build/wayland/checks <trusted-ssh-alias>` in fish, replacing the placeholder with your own trusted alias. The check verifies a Linux response without loading a COSMOS profile or printing server details.

The single executable is `dist/cosmos`. It links the system OpenSSL 3 library for encrypted [server transfers](../prototypes/native/README.md#transfer-servers). The tests use synthetic data and a private D-Bus session. The preview command writes sample PNGs under `build/wayland/preview` without opening a display. Run `--smoke` in Wayland to check frame delivery before and after hiding and restoring a temporary window. Run `--smoke-gnome` in a GNOME session without a tray to test minimize and close. Preview and smoke tests skip the user profile and live SSH.

The [Wayland code](../prototypes/native/src/wayland/) handles xdg-shell, shared memory buffers, display scaling, keyboard and pointer input, the tray, local files and child processes. The two builds share the C++ views, icons, state, validation, profile serialization, SSH arguments, service and package parsing, scheduling and alert rules. The Linux application links directly to native libraries and needs no Qt or GTK application framework. In any text field, **Ctrl+Left** and **Ctrl+Right** move by word. Hold **Shift** with either shortcut to extend or shrink the selection. Punctuation separates components in hostnames and paths. Full input method support remains open.
